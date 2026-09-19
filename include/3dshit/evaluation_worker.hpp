#pragma once

#include "3dshit/interpreter.hpp"

#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>

namespace threedshit {

struct CompletedEvaluation {
    std::uint64_t generation{};
    EvaluationResult result;
    ModelDocument model;
};

// Owns one interpreter thread. New submissions replace work that has not yet
// started, and completed work is returned only while it is still the newest
// requested generation. The caller remains responsible for applying models.
class EvaluationWorker {
public:
    using Evaluate =
        std::function<EvaluationResult(std::string_view, ModelDocument&)>;

    EvaluationWorker();
    explicit EvaluationWorker(Evaluate evaluate);
    ~EvaluationWorker();

    EvaluationWorker(const EvaluationWorker&) = delete;
    EvaluationWorker& operator=(const EvaluationWorker&) = delete;

    [[nodiscard]] std::uint64_t submit(std::string source);
    // Records a newer input generation without scheduling evaluation. This is
    // used for read failures: older pending or completed source must never be
    // applied after the watcher has observed that newer failure.
    [[nodiscard]] std::uint64_t invalidate();
    [[nodiscard]] bool has_completed() const;
    [[nodiscard]] std::optional<CompletedEvaluation> poll();

private:
    struct Request {
        std::uint64_t generation{};
        std::string source;
    };

    void run();
    [[nodiscard]] std::uint64_t advance_generation_locked();

    Evaluate evaluate_;
    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::optional<Request> pending_;
    std::optional<CompletedEvaluation> completed_;
    std::uint64_t newest_generation_{0};
    bool stopping_{false};
    std::thread thread_;
};

} // namespace threedshit
