#include "3dshit/evaluation_worker.hpp"
#include "3dshit/file_watcher.hpp"

#include <cassert>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

using namespace threedshit;

namespace {

template <typename Predicate>
bool eventually(Predicate predicate) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (std::chrono::steady_clock::now() < deadline) {
        if (predicate()) return true;
        std::this_thread::yield();
    }
    return false;
}

struct Gate {
    std::mutex mutex;
    std::condition_variable changed;
    bool first_started = false;
    bool release_first = false;
    bool first_finished = false;
    std::vector<std::string> evaluated;

    EvaluationResult evaluate_source(std::string_view source, ModelDocument& model) {
        bool is_first = false;
        {
            std::unique_lock lock(mutex);
            evaluated.emplace_back(source);
            if (evaluated.size() == 1) {
                is_first = true;
                first_started = true;
                changed.notify_all();
                changed.wait(lock, [&] { return release_first; });
            }
        }
        EvaluationResult result = evaluate(source, model);
        if (is_first) {
            std::lock_guard lock(mutex);
            first_finished = true;
            changed.notify_all();
        }
        return result;
    }

    void wait_for_first() {
        std::unique_lock lock(mutex);
        assert(changed.wait_for(lock, std::chrono::seconds(2), [&] { return first_started; }));
    }

    void release() {
        std::lock_guard lock(mutex);
        release_first = true;
        changed.notify_all();
    }

    void wait_until_first_finished() {
        std::unique_lock lock(mutex);
        assert(changed.wait_for(lock, std::chrono::seconds(2), [&] { return first_finished; }));
    }
};

std::optional<CompletedEvaluation> wait_for_completion(EvaluationWorker& worker) {
    std::optional<CompletedEvaluation> completed;
    assert(eventually([&] {
        completed = worker.poll();
        return completed.has_value();
    }));
    return completed;
}

} // namespace

void evaluation_worker_tests() {
    {
        EvaluationWorker worker;
        const auto generation = worker.submit("camera-fixed-orthographic sphere add");
        const auto completed = wait_for_completion(worker);
        assert(completed->generation == generation);
        assert(completed->result.ok());
        assert(completed->result.camera_mode == ViewportCameraMode::FixedOrthographic);
        assert(completed->model.size() == 1);
        assert(completed->model.parts().front().primitive == Primitive::Sphere);
        assert(!worker.poll());
    }

    // Multiple pending edits coalesce: after the active request, only the
    // newest pending source is evaluated and made visible.
    {
        Gate gate;
        EvaluationWorker worker([&](std::string_view source, ModelDocument& model) {
            return gate.evaluate_source(source, model);
        });
        const auto old_generation = worker.submit("cube add");
        gate.wait_for_first();
        const auto skipped_a = worker.submit("sphere add");
        const auto skipped_b = worker.submit("cylinder add");
        const auto newest = worker.submit("cone add");
        assert(old_generation < skipped_a && skipped_a < skipped_b && skipped_b < newest);
        gate.release();

        const auto completed = wait_for_completion(worker);
        assert(completed->generation == newest);
        assert(completed->model.parts().front().primitive == Primitive::Cone);
        std::lock_guard lock(gate.mutex);
        assert((gate.evaluated == std::vector<std::string>{"cube add", "cone add"}));
    }

    // A newer submit invalidates an older result at the completion handoff,
    // including when that result has completed but has not been polled.
    {
        Gate gate;
        EvaluationWorker worker([&](std::string_view source, ModelDocument& model) {
            return gate.evaluate_source(source, model);
        });
        (void)worker.submit("cube add");
        gate.wait_for_first();
        gate.release();
        gate.wait_until_first_finished();
        assert(eventually([&] { return worker.has_completed(); }));
        const auto newest = worker.submit("sphere add");
        assert(!worker.has_completed());
        const auto completed = wait_for_completion(worker);
        assert(completed->generation == newest);
        assert(completed->model.parts().front().primitive == Primitive::Sphere);
        assert(!worker.poll());
    }

    // Only the newest failed evaluation is delivered with its structured
    // source location; the caller's last valid document stays untouched.
    {
        EvaluationWorker worker;
        ModelDocument displayed;
        assert(evaluate("cube add", displayed));
        (void)worker.submit("also-unknown");
        const auto newest = worker.submit("unknown-word");
        const auto completed = wait_for_completion(worker);
        assert(completed->generation == newest);
        assert(!completed->result.ok());
        assert(completed->result.diagnostics.size() == 1);
        assert(completed->result.diagnostics[0].line == 1);
        assert(completed->result.diagnostics[0].column == 1);
        assert(completed->result.diagnostics[0].message == "unknown word 'unknown-word'");
        assert(displayed.size() == 1);
        assert(displayed.parts().front().primitive == Primitive::Cube);
    }

    // A watcher read failure is ordered. Invalidating at that event prevents
    // an older in-flight evaluation from becoming pollable afterward.
    {
        const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
        const auto path = std::filesystem::temp_directory_path() /
                          ("3dshit-async-watch-" + std::to_string(nonce) + ".3dshit");
        {
            std::ofstream output(path);
            output << "cube add\n";
        }
        FileWatcher watcher(path);
        const auto snapshot = watcher.poll();
        assert(snapshot);

        Gate gate;
        EvaluationWorker worker([&](std::string_view source, ModelDocument& model) {
            return gate.evaluate_source(source, model);
        });
        const auto submitted = worker.submit(snapshot->contents);
        gate.wait_for_first();
        std::filesystem::remove(path);
        std::string read_error;
        assert(!watcher.poll(&read_error));
        assert(!read_error.empty());
        const auto failed_read = worker.invalidate();
        assert(failed_read > submitted);
        gate.release();
        gate.wait_until_first_finished();
        assert(!worker.poll());
    }

    // Shutdown clears pending work, then joins the one evaluation already in
    // flight. It does not claim to cooperatively cancel that active call.
    {
        Gate gate;
        auto worker = std::make_unique<EvaluationWorker>(
            [&](std::string_view source, ModelDocument& model) {
                return gate.evaluate_source(source, model);
            });
        (void)worker->submit("cube add");
        gate.wait_for_first();
        (void)worker->submit("sphere add");
        std::thread releaser([&] { gate.release(); });
        worker.reset();
        releaser.join();
        std::lock_guard lock(gate.mutex);
        assert((gate.evaluated == std::vector<std::string>{"cube add"}));
    }
}
