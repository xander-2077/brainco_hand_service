#include "hand_discovery.hpp"
#include "motor_state.hpp"
#include "motor_command.hpp"
#include "hand_schedule.hpp"
#include "loop_stats.hpp"
#include "tactile.hpp"
#include "param.h"

#include "dds/Publisher.h"
#include <unitree/robot/channel/channel_subscriber.hpp>

#include <set>
#include <csignal>
#include <chrono>
#include <thread>
#include <vector>
#include <atomic>
#include <filesystem>

std::atomic<bool> running(true);
void signal_handler(int) { running = false; }

std::vector<std::string> getAvailableSerialPorts(std::vector<std::string> candidates) {
    // ttyHAND and ttyUN may be udev aliases of an existing ttyUSB device.
    std::set<std::string> ports;
    if (candidates.empty()) {
        for (const auto& entry : std::filesystem::directory_iterator("/dev")) {
            const auto path = entry.path().string();
            if (path.rfind("/dev/ttyUSB", 0) == 0 || path.rfind("/dev/ttyHAND", 0) == 0 ||
                path.rfind("/dev/ttyUN", 0) == 0) candidates.push_back(path);
        }
    }
    for (const auto& path : candidates) {
        std::error_code ec;
        const auto target = std::filesystem::canonical(path, ec);
        if (!ec && std::filesystem::is_character_file(target, ec)) ports.insert(target.string());
        else spdlog::warn("Skipping invalid serial path {}", path);
    }
    spdlog::info("Available serial ports: {}", fmt::join(ports, ", "));
    return {ports.begin(), ports.end()};
}

using MotorStates = unitree_go::msg::dds_::MotorStates_;
using MotorCmds = unitree_go::msg::dds_::MotorCmds_;

bool read_motors(DeviceHandler* handle, uint8_t id, unitree::robot::RealTimePublisher<MotorStates>& pub) {
    std::unique_ptr<CMotorStatusData, decltype(&free_motor_status_data)> status(
        stark_get_motor_status(handle, id), free_motor_status_data);
    if (!status || !pub.trylock()) return false;
    fill_motor_states(*status, pub.msg_);
    pub.unlockAndPublish();
    return true;
}

void hand_worker(HandConnection hand, const std::string& ns, unsigned touch_hz, bool timing) {
    auto* handle = hand.handle.get();
    const auto id = hand.slave_id;
    stark_set_finger_unit_mode(handle, id, FINGER_UNIT_MODE_NORMALIZED);

    const std::string prefix = "rt/brainco/" + ns;
    auto commands = std::make_shared<MotorCommands>();
    unitree::robot::ChannelSubscriber<MotorCmds> subscriber(prefix + "/cmd");
    subscriber.InitChannel([commands](const void* data) {
        commands->update(*static_cast<const MotorCmds*>(data));
    });
    unitree::robot::RealTimePublisher<MotorStates> states(prefix + "/state");

    std::unique_ptr<TactilePublisher> tactile;
    if (hand.hardware_type == STARK_HARDWARE_TYPE_REVO2_TOUCH) {
        if (stark_enable_touch_sensor_with_status(handle, id, 0x1f) == 0)
            tactile = std::make_unique<TactilePublisher>(ns);
        else
            spdlog::error("{} touch enable failed, continuing motor feedback without /touch", ns);
    }
    spdlog::info("{} hand targets: write 50 Hz, motor 100 Hz, touch {} Hz", ns, tactile ? touch_hz : 0);

    using Clock = HandSchedule::Clock;
    LoopStats stats;
    const HandSchedule schedule(Clock::now(), touch_hz);
    while (running) {
        const auto now = Clock::now();
        const auto slot = schedule.at(now);
        if (slot.write) {
            const auto command = commands->snapshot();
            stark_set_finger_positions_and_speeds(handle, id, command.positions.data(),
                                                  command.speeds.data(), command.positions.size());
        }
        const bool motor = read_motors(handle, id, states);
        const bool touch = tactile && slot.touch && tactile->poll(handle, id);
        if (timing) stats.record(ns, now, slot.write, motor, touch);
        std::this_thread::sleep_until(slot.next);
    }
    spdlog::info("Worker for {} exiting (closing handle)", ns);
}

int main(int argc, char** argv) {
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    auto vm = param::helper(argc, argv);
    unitree::robot::ChannelFactory::Instance()->Init(0, vm["network_interface"].as<std::string>());

    init_logging_with_options(LogLevel::LOG_LEVEL_ERROR, false);

    std::vector<std::string> ports;
    if (vm.count("port")) ports = vm["port"].as<std::vector<std::string>>();
    auto hands = discover_hands(getAvailableSerialPorts(ports), vm.count("quick-scan") != 0, running);
    const auto touch_hz = vm["touch-hz"].as<unsigned>();
    const bool timing = vm.count("timing") != 0;
    if (!running) return 0;
    if (!hands.left.handle && !hands.right.handle) {
        spdlog::warn("No supported Revo2 hand found.");
        return 0;
    }

    std::thread left_thread, right_thread;
    if (hands.left.handle) left_thread = std::thread(hand_worker, std::move(hands.left), "left", touch_hz, timing);
    if (hands.right.handle) right_thread = std::thread(hand_worker, std::move(hands.right), "right", touch_hz, timing);

    if (left_thread.joinable()) left_thread.join();
    if (right_thread.joinable()) right_thread.join();

    spdlog::info("exit.");
    return 0;
}
