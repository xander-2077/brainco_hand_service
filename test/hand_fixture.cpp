// No DDS participants or hand commands. Serial tests use Python's pseudo-terminals.
#include "hand_discovery.hpp"
#include "motor_state.hpp"

int main(int argc, char** argv) {
    if (argc == 1) {
        CMotorStatusData sample{};
        const uint8_t codes[] = {0, 1, 2, 3, 255, 1};
        for (int i = 0; i < 6; ++i) {
            sample.positions[i] = i * 200;
            sample.speeds[i] = (i - 3) * 300;
            sample.currents[i] = (2 - i) * 100;
            sample.states[i] = codes[i];
        }
        unitree_go::msg::dds_::MotorStates_ msg;
        fill_motor_states(sample, msg);
        if (msg.states().size() != 6) return 1;
        for (int i = 0; i < 6; ++i) {
            const auto& state = msg.states()[i];
            if (state.reserve()[0] != codes[i] || state.reserve()[1] != 0 ||
                state.q() != sample.positions[i] / 1000.f ||
                state.dq() != sample.speeds[i] / 1000.f ||
                state.tau_est() != sample.currents[i] / 1000.f) return 1;
        }
        return 0;
    }

    if (argc != 3) return 2;
    const std::vector<std::string> ports{argv[1], argv[2]};
    for (const auto& port : ports)
        if (port.rfind("/dev/pts/", 0) != 0) return 2;
    const std::atomic<bool> running{true};
    {
        auto quick = discover_hands(ports, true, running);
        if (!quick.left.handle || quick.left.slave_id != 127 || quick.right.handle) return 1;
    }
    auto hands = discover_hands(ports, false, running);
    if (!hands.left.handle || hands.left.slave_id != 127 ||
        !hands.right.handle || hands.right.slave_id != 9) return 1;
    return 0;
}
