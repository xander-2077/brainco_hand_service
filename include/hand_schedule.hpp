#pragma once

#include <chrono>
#include <stdexcept>

// Integer slots on a fixed time grid. A late wake-up skips expired slots
// instead of issuing a burst of old requests or shifting the write phase.
class HandSchedule {
public:
    using Clock = std::chrono::steady_clock;
    static constexpr auto period = std::chrono::milliseconds(10);
    static constexpr bool valid_rate(unsigned hz) { return hz == 20 || hz == 25 || hz == 50; }

    struct Slot {
        bool write;
        bool touch;
        Clock::time_point next;
    };

    HandSchedule(Clock::time_point start, unsigned hz) : start_(start) {
        if (!valid_rate(hz)) throw std::invalid_argument("unsupported touch rate");
        touch_interval_ = 100 / hz;
    }

    Slot at(Clock::time_point now) const {
        const auto tick = (now - start_) / period;
        // One second of warm-up. At 50 Hz, write and touch slots alternate.
        const bool touch = tick >= 101 && (tick - 101) % touch_interval_ == 0;
        return {tick % 2 == 0, touch, start_ + period * (tick + 1)};
    }

private:
    Clock::time_point start_;
    unsigned touch_interval_;
};
