#include "3dshit/evaluation_worker.hpp"
#include "3dshit/file_watcher.hpp"

#include <atomic>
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
    // The cancellation-aware callback must not make the formerly valid null
    // callback spelling ambiguous.
    {
        EvaluationWorker worker(nullptr);
    }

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

    // The default worker uses the cancellable Interpreter path. A genuinely
    // long bounded evaluation is cancelled after it starts; its private
    // candidate never becomes visible, and the previously displayed model is
    // unchanged while the newer generation wins the handoff.
    {
        std::string long_source = "4096 times ";
        for (int index = 0; index < 8; ++index) long_source += "words ";
        long_source += "end";

        EvaluationWorker worker;
        ModelDocument displayed;
        assert(evaluate("cube add", displayed));
        const auto long_generation = worker.submit(std::move(long_source));
        assert(eventually([&] { return worker.has_active(); }));
        const auto newest = worker.submit("sphere add");
        assert(newest > long_generation);
        const auto completed = wait_for_completion(worker);
        assert(completed->generation == newest);
        assert(completed->result.ok());
        assert(completed->model.size() == 1);
        assert(completed->model.parts().front().primitive == Primitive::Sphere);
        assert(displayed.size() == 1);
        assert(displayed.parts().front().primitive == Primitive::Cube);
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

    // A newer submission requests cancellation from the active evaluator.
    // The cancelled completion is never exposed; only the newest generation
    // can be committed by the caller.
    {
        std::atomic<bool> started = false;
        std::atomic<bool> cancelled = false;
        EvaluationWorker worker(EvaluationWorker::EvaluateWithCancellation{
            [&](std::string_view source, ModelDocument& model,
                const CancellationToken& cancellation) {
                if (source == "cancel-me") {
                    started.store(true, std::memory_order_release);
                    while (!cancellation.is_cancelled()) std::this_thread::yield();
                    cancelled.store(true, std::memory_order_release);
                    return evaluate("cube add", model);
                }
                return evaluate(source, model);
            }});
        (void)worker.submit("cancel-me");
        assert(eventually([&] { return started.load(std::memory_order_acquire); }));
        const auto newest = worker.submit("sphere add");
        assert(eventually([&] { return cancelled.load(std::memory_order_acquire); }));
        const auto completed = wait_for_completion(worker);
        assert(completed->generation == newest);
        assert(completed->result.ok());
        assert(completed->model.size() == 1);
        assert(completed->model.parts().front().primitive == Primitive::Sphere);
    }

    // Invalidation also cancels active work, and leaves no stale result to
    // poll after the watcher has observed a read failure.
    {
        std::atomic<bool> started = false;
        std::atomic<bool> cancelled = false;
        EvaluationWorker worker(EvaluationWorker::EvaluateWithCancellation{
            [&](std::string_view, ModelDocument& model,
                const CancellationToken& cancellation) {
                started.store(true, std::memory_order_release);
                while (!cancellation.is_cancelled()) std::this_thread::yield();
                cancelled.store(true, std::memory_order_release);
                return evaluate("cube add", model);
            }});
        const auto submitted = worker.submit("active");
        assert(eventually([&] { return started.load(std::memory_order_acquire); }));
        const auto invalidated = worker.invalidate();
        assert(invalidated > submitted);
        assert(eventually([&] { return cancelled.load(std::memory_order_acquire); }));
        assert(!worker.poll());
    }

    // Shutdown requests cancellation from the one evaluation already in
    // flight before joining the worker thread.
    {
        std::atomic<bool> started = false;
        std::atomic<bool> cancelled = false;
        auto worker = std::make_unique<EvaluationWorker>(
            EvaluationWorker::EvaluateWithCancellation{
                [&](std::string_view, ModelDocument& model,
                    const CancellationToken& cancellation) {
                    started.store(true, std::memory_order_release);
                    while (!cancellation.is_cancelled()) std::this_thread::yield();
                    cancelled.store(true, std::memory_order_release);
                    return evaluate("cube add", model);
                }});
        (void)worker->submit("active");
        assert(eventually([&] { return started.load(std::memory_order_acquire); }));
        worker.reset();
        assert(cancelled.load(std::memory_order_acquire));
    }
}
