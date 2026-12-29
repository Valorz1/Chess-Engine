// BackgroundTask.h - runs one job on another thread so that the window stays
// responsive while the computer thinks.
#pragma once

#include <atomic>
#include <chrono>
#include <future>
#include <optional>
#include <utility>

namespace chess {

template <typename Result>
class BackgroundTask {
public:
    BackgroundTask() = default;
    ~BackgroundTask() { cancel(); }
    BackgroundTask(const BackgroundTask&) = delete;
    BackgroundTask& operator=(const BackgroundTask&) = delete;

    bool running() const { return future_.valid(); }

    // `job` takes a stop flag and should return soon after it becomes true.
    template <typename Job>
    void start(Job job) {
        cancel();
        stop_ = false;
        future_ = std::async(std::launch::async,
                             [this, job = std::move(job)]() mutable { return job(stop_); });
    }

    // returns the result once, when it is ready, and nothing before that.
    std::optional<Result> poll() {
        if (!running() || future_.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            return std::nullopt;
        return future_.get();
    }

    // abandons the job and waits for its thread to finish.
    void cancel() {
        if (!running()) return;
        stop_ = true;
        future_.wait();
        future_ = {};
    }

private:
    std::atomic<bool> stop_{false};
    std::future<Result> future_;
};

}  // namespace chess
