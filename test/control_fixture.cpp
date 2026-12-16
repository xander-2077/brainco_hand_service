#include "hand_schedule.hpp"
#include "motor_command.hpp"
#include <atomic>
#include <limits>
#include <thread>

using namespace std::chrono_literals;

bool schedule_test() {
    const HandSchedule::Clock::time_point start{};
    for (unsigned hz : {20, 25, 50}) {
        HandSchedule schedule(start, hz);
        unsigned writes = 0, touches = 0;
        for (int i = 0; i < 1100; ++i) {
            const auto slot = schedule.at(start + i * 10ms + (i % 5) * 100us);
            if (slot.next != start + (i + 1) * 10ms) return false;
            if (i < 100 && slot.touch) return false;
            if (hz == 50 && slot.write && slot.touch) return false;
            writes += slot.write;
            touches += slot.touch;
        }
        if (writes != 550 || touches != 10 * hz) return false;
        if (schedule.at(start + 12005ms).next != start + 12010ms) return false;
    }
    return !HandSchedule::valid_rate(0) && !HandSchedule::valid_rate(60);
}

bool commands_test() {
    MotorCommands buffer;
    unitree_go::msg::dds_::MotorCmds_ msg;
    if (buffer.update(msg) || buffer.snapshot().speeds[0] != 1000) return false;
    msg.cmds().resize(7);
    if (buffer.update(msg)) return false;
    msg.cmds().resize(6);
    for (auto& c : msg.cmds()) { c.q() = 1.5f; c.dq() = .5f; }
    if (!buffer.update(msg) || buffer.snapshot().positions[5] != 1000) return false;
    msg.cmds()[0].q() = 0;
    msg.cmds()[5].dq() = std::numeric_limits<float>::quiet_NaN();
    if (buffer.update(msg) || buffer.snapshot().positions[0] != 1000) return false;

    std::atomic<bool> go{false};
    std::thread writer([&] {
        while (!go.load()) std::this_thread::yield();
        for (int i = 0; i < 50000; ++i) {
            for (auto& c : msg.cmds()) {
                c.q() = i % 2 ? .25f : 1.f;
                c.dq() = i % 2 ? .75f : .5f;
            }
            buffer.update(msg);
        }
    });
    go = true;
    bool ok = true;
    for (int i = 0; i < 50000; ++i) {
        const auto cmd = buffer.snapshot();
        const bool first = cmd.positions[0] == 1000;
        for (int j = 0; j < 6; ++j)
            if (cmd.positions[j] != (first ? 1000 : 250) || cmd.speeds[j] != (first ? 500 : 750))
                ok = false;
    }
    writer.join();
    return ok;
}

int main() {
    if (!schedule_test()) return 1;
    if (!commands_test()) return 2;
}
