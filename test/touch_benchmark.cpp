// Synthetic loopback traffic only. Never initialize the hand or publish commands.
#include "tactile.hpp"
#include <unitree/idl/go2/MotorStates_.hpp>
#include <chrono>
#include <iostream>
#include <thread>
#include <vector>

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

struct Stream {
    unitree::robot::ChannelPublisher<std_msgs::msg::dds_::String_> touch;
    unitree::robot::ChannelPublisher<unitree_go::msg::dds_::MotorStates_> state;

    explicit Stream(const std::string& side)
        : touch("rt/brainco_bench/" + side + "/touch"), state("rt/brainco_bench/" + side + "/state") {
        touch.InitChannel();
        state.InitChannel();
    }
};

int main() {
    unitree::robot::ChannelFactory::Instance()->Init(87, "lo");
    Stream left("left"), right("right");
    unitree_go::msg::dds_::MotorStates_ motors;
    motors.states().resize(6);
    CTouchFingerData sample{};
    std::vector<long long> encode_ns;
    encode_ns.reserve(1000);
    const auto start = Clock::now() + 1500ms;
    for (int tick = 0; tick < 1000; ++tick) {
        std::this_thread::sleep_until(start + tick * 10ms);
        for (auto* stream : {&left, &right}) {
            stream->state.Write(motors);
            if (tick % 2 == 0) continue;
            const auto seq = tick / 2;
            for (int i = 0; i < 5; ++i) {
                auto& f = sample.items[i];
                f.normal_force1 = 120 + i;
                f.tangential_force1 = 31 + i;
                f.tangential_direction1 = (seq + 19 * i) % 360;
                f.status = (seq % 256) << 8;
                f.self_proximity1 = 10000 + i;
            }
            // Encode a CLOCK_MONOTONIC timestamp in two synthetic proximity fields.
            auto& thumb = sample.items[0];
            const auto now = std::chrono::duration_cast<std::chrono::nanoseconds>(
                Clock::now().time_since_epoch()).count();
            thumb.self_proximity2 = now / 1000000000;
            thumb.mutual_proximity = now % 1000000000;
            std_msgs::msg::dds_::String_ msg;
            msg.data(fingertip_json(sample));
            encode_ns.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(
                Clock::now().time_since_epoch()).count() - now);
            if (!stream->touch.Write(msg)) return 1;
        }
    }
    std::this_thread::sleep_for(200ms);
    for (auto ns : encode_ns) std::cout << "encode_ns " << ns << '\n';
}
