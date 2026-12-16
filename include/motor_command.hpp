#pragma once

#include <unitree/idl/go2/MotorCmds_.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <mutex>

struct MotorCommand {
    std::array<uint16_t, 6> positions{};
    std::array<uint16_t, 6> speeds{1000, 1000, 1000, 1000, 1000, 1000};
};

// Accept a whole DDS frame or retain the previous valid command. The serial
// worker only holds the mutex while copying twelve integers.
class MotorCommands {
    std::mutex mutex_;
    MotorCommand latest_;
public:
    bool update(const unitree_go::msg::dds_::MotorCmds_& msg) {
        MotorCommand next;
        if (msg.cmds().size() != next.positions.size()) return false;
        for (std::size_t i = 0; i < next.positions.size(); ++i) {
            const auto& cmd = msg.cmds()[i];
            if (!std::isfinite(cmd.q()) || !std::isfinite(cmd.dq())) return false;
            next.positions[i] = static_cast<uint16_t>(std::clamp(cmd.q(), 0.f, 1.f) * 1000.f);
            next.speeds[i] = static_cast<uint16_t>(std::clamp(cmd.dq(), 0.f, 1.f) * 1000.f);
        }
        std::lock_guard<std::mutex> lock(mutex_);
        latest_ = next;
        return true;
    }

    MotorCommand snapshot() {
        std::lock_guard<std::mutex> lock(mutex_);
        return latest_;
    }
};
