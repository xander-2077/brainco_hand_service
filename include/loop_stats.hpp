#pragma once

#include <spdlog/spdlog.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <string>

// Optional diagnostics, collected by the serial owner. Durations exclude sleep.
class LoopStats {
    using Clock = std::chrono::steady_clock;
    Clock::time_point since_ = Clock::now();
    std::array<long long, 500> samples_{};
    unsigned count_ = 0, writes_ = 0, motors_ = 0, touches_ = 0, overruns_ = 0;

public:
    void record(const std::string& side, Clock::time_point start, bool write, bool motor, bool touch) {
        const auto now = Clock::now();
        samples_[count_++] = std::chrono::duration_cast<std::chrono::microseconds>(now - start).count();
        writes_ += write;
        motors_ += motor;
        touches_ += touch;
        overruns_ += now - start > std::chrono::milliseconds(10);
        if (count_ != samples_.size()) return;

        const double seconds = std::chrono::duration<double>(now - since_).count();
        std::sort(samples_.begin(), samples_.end());
        spdlog::info("{} write requests {:.1f} Hz, motor queued {:.1f} Hz, touch sent {:.1f} Hz, "
                     "work p95/p99 {}/{} us, >10 ms {}/500", side, writes_/seconds, motors_/seconds,
                     touches_/seconds, samples_[474], samples_[494], overruns_);
        since_ = now;
        count_ = writes_ = motors_ = touches_ = overruns_ = 0;
    }
};
