#pragma once

#include "3dshit/interpreter.hpp"

#include <cstddef>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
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
// started, request cancellation from active work, and completed work is
// returned only while it is still the newest requested generation. The caller
// remains responsible for applying models. The worker joins cooperatively;
// custom three-argument evaluators must observe their token to stop promptly.
class EvaluationWorker {
public:
    using Evaluate =
        std::function<EvaluationResult(std::string_view, ModelDocument&)>;
    using EvaluateWithCancellation = std::function<EvaluationResult(
        std::string_view, ModelDocument&, const CancellationToken&)>;
    using EvaluateFileWithCancellation = std::function<EvaluationResult(
        const std::filesystem::path&, ModelDocument&, const CancellationToken&)>;

    EvaluationWorker();
    explicit EvaluationWorker(Evaluate evaluate);
    // Preserve the formerly valid EvaluationWorker(nullptr) spelling now
    // that the cancellation-aware callback has its own constructor.
    explicit EvaluationWorker(std::nullptr_t evaluate);
    explicit EvaluationWorker(EvaluateWithCancellation evaluate);
    explicit EvaluationWorker(EvaluateFileWithCancellation evaluate_file);
    ~EvaluationWorker();

    EvaluationWorker(const EvaluationWorker&) = delete;
    EvaluationWorker& operator=(const EvaluationWorker&) = delete;

    [[nodiscard]] std::uint64_t submit(std::string source);
    [[nodiscard]] std::uint64_t submit_file(std::filesystem::path path);
    // Records a newer input generation without scheduling evaluation. This is
    // used for read failures: older pending or completed source must never be
    // applied after the watcher has observed that newer failure.
    [[nodiscard]] std::uint64_t invalidate();
    // Reports whether the worker has taken a request and its evaluator is
    // still running. A pending request is not active yet.
    [[nodiscard]] bool has_active() const;
    [[nodiscard]] bool has_completed() const;
    [[nodiscard]] std::optional<CompletedEvaluation> poll();

private:
    struct Request {
        std::uint64_t generation{};
        std::string source;
        std::optional<std::filesystem::path> source_path;
        CancellationToken cancellation;
    };

    void run();
    [[nodiscard]] std::uint64_t advance_generation_locked();

    EvaluateWithCancellation evaluate_with_cancellation_;
    EvaluateFileWithCancellation evaluate_file_with_cancellation_;
    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::optional<Request> pending_;
    std::optional<CompletedEvaluation> completed_;
    std::optional<CancellationToken> active_cancellation_;
    std::uint64_t newest_generation_{0};
    bool stopping_{false};
    std::thread thread_;
};

} // namespace threedshit
