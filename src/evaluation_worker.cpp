#include "3dshit/evaluation_worker.hpp"

#include <limits>
#include <stdexcept>
#include <utility>

namespace threedshit {

EvaluationWorker::EvaluationWorker()
    : EvaluationWorker(EvaluateWithCancellation{
          [](std::string_view source, ModelDocument& model,
             const CancellationToken& cancellation) {
              return Interpreter{}.evaluate(source, model, cancellation);
          }}) {}

EvaluationWorker::EvaluationWorker(Evaluate evaluate)
    : EvaluationWorker(EvaluateWithCancellation{
          [evaluate = std::move(evaluate)](std::string_view source,
                                           ModelDocument& model,
                                           const CancellationToken&) {
              return evaluate(source, model);
          }}) {}

EvaluationWorker::EvaluationWorker(std::nullptr_t)
    : EvaluationWorker(Evaluate{nullptr}) {}

EvaluationWorker::EvaluationWorker(EvaluateWithCancellation evaluate)
    : evaluate_with_cancellation_(std::move(evaluate)),
      thread_(&EvaluationWorker::run, this) {}

EvaluationWorker::EvaluationWorker(EvaluateFileWithCancellation evaluate_file)
    : evaluate_file_with_cancellation_(std::move(evaluate_file)),
      thread_(&EvaluationWorker::run, this) {}

EvaluationWorker::~EvaluationWorker() {
    {
        std::lock_guard lock(mutex_);
        stopping_ = true;
        if (active_cancellation_) active_cancellation_->request_cancel();
        pending_.reset();
    }
    wake_.notify_one();
    thread_.join();
}

std::uint64_t EvaluationWorker::submit(std::string source) {
    std::uint64_t generation;
    {
        std::lock_guard lock(mutex_);
        generation = advance_generation_locked();
        if (active_cancellation_) active_cancellation_->request_cancel();
        pending_ = Request{generation, std::move(source), std::nullopt, CancellationToken{}};
        // A result that was current just before this submission is stale now.
        completed_.reset();
    }
    wake_.notify_one();
    return generation;
}

std::uint64_t EvaluationWorker::submit_file(std::filesystem::path path) {
    std::uint64_t generation;
    {
        std::lock_guard lock(mutex_);
        generation = advance_generation_locked();
        if (active_cancellation_) active_cancellation_->request_cancel();
        pending_ = Request{generation, {}, std::move(path), CancellationToken{}};
        completed_.reset();
    }
    wake_.notify_one();
    return generation;
}

std::uint64_t EvaluationWorker::invalidate() {
    std::lock_guard lock(mutex_);
    const std::uint64_t generation = advance_generation_locked();
    if (active_cancellation_) active_cancellation_->request_cancel();
    pending_.reset();
    completed_.reset();
    return generation;
}

bool EvaluationWorker::has_active() const {
    std::lock_guard lock(mutex_);
    return active_cancellation_.has_value();
}

std::uint64_t EvaluationWorker::advance_generation_locked() {
    // Exhaustion requires 2^64 source events in one live session. Failing
    // explicitly is safer and simpler than allowing ordering to wrap.
    if (newest_generation_ == std::numeric_limits<std::uint64_t>::max()) {
        throw std::overflow_error("evaluation generation exhausted");
    }
    return ++newest_generation_;
}

std::optional<CompletedEvaluation> EvaluationWorker::poll() {
    std::lock_guard lock(mutex_);
    if (!completed_ || completed_->generation != newest_generation_) return std::nullopt;
    std::optional<CompletedEvaluation> result = std::move(completed_);
    completed_.reset();
    return result;
}

bool EvaluationWorker::has_completed() const {
    std::lock_guard lock(mutex_);
    return completed_.has_value() && completed_->generation == newest_generation_;
}

void EvaluationWorker::run() {
    for (;;) {
        Request request;
        {
            std::unique_lock lock(mutex_);
            wake_.wait(lock, [this] { return stopping_ || pending_.has_value(); });
            if (stopping_) return;
            request = std::move(*pending_);
            pending_.reset();
            active_cancellation_ = request.cancellation;
        }

        CompletedEvaluation completion;
        completion.generation = request.generation;
        if (request.source_path && evaluate_file_with_cancellation_) {
            completion.result = evaluate_file_with_cancellation_(*request.source_path,
                                                                  completion.model,
                                                                  request.cancellation);
        } else {
            completion.result = evaluate_with_cancellation_(request.source, completion.model,
                                                            request.cancellation);
        }

        std::lock_guard lock(mutex_);
        active_cancellation_.reset();
        if (!stopping_ && completion.generation == newest_generation_) {
            completed_ = std::move(completion);
        }
    }
}

} // namespace threedshit
