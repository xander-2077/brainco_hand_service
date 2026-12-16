#pragma once

#include "stark-sdk.h"
#include <spdlog/spdlog.h>
#include <atomic>
#include <memory>
#include <string>
#include <vector>

struct HandConnection {
    std::unique_ptr<DeviceHandler, decltype(&modbus_close)> handle{nullptr, modbus_close};
    uint8_t slave_id{};
    StarkHardwareType hardware_type{};
};

struct Hands {
    HandConnection left, right;

    void bind(const std::string& port, const CDeviceConfig& cfg) {
        if (cfg.protocol != STARK_PROTOCOL_TYPE_MODBUS || !cfg.baudrate ||
            cfg.slave_id == 0 || cfg.slave_id > 247) {
            spdlog::warn("Invalid Modbus configuration on {}", port);
            return;
        }

        HandConnection hand;
        hand.handle.reset(modbus_open(port.c_str(), cfg.baudrate));
        if (!hand.handle) {
            spdlog::warn("Failed to open {} at {} baud", port, cfg.baudrate);
            return;
        }
        hand.slave_id = cfg.slave_id;
        std::unique_ptr<CDeviceInfo, decltype(&free_device_info)> info(
            stark_get_device_info(hand.handle.get(), hand.slave_id), free_device_info);
        if (!info) {
            spdlog::warn("No device info on {} for slave {}", port, hand.slave_id);
            return;
        }

        hand.hardware_type = info->hardware_type;
        if (hand.hardware_type != STARK_HARDWARE_TYPE_REVO2_BASIC &&
            hand.hardware_type != STARK_HARDWARE_TYPE_REVO2_TOUCH &&
            hand.hardware_type != STARK_HARDWARE_TYPE_REVO2_TOUCH_PRESSURE) {
            spdlog::warn("Unsupported hardware type {} on {}", int(hand.hardware_type), port);
            return;
        }
        if (info->hand_type != HAND_TYPE_LEFT && info->hand_type != HAND_TYPE_RIGHT) {
            spdlog::warn("Unsupported hand type {} on {}", int(info->hand_type), port);
            return;
        }
        const bool is_left = info->hand_type == HAND_TYPE_LEFT;
        auto& slot = is_left ? left : right;
        const char* side = is_left ? "left" : "right";
        if (slot.handle) {
            spdlog::warn("Ignoring duplicate {} hand on {}", side, port);
            return;
        }

        spdlog::info("{} hand on {} at {} baud, slave {}, hardware {}, SKU {}, firmware {}, serial {}",
                     side, port, cfg.baudrate, hand.slave_id, int(hand.hardware_type), int(info->sku_type),
                     info->firmware_version ? info->firmware_version : "?",
                     info->serial_number ? info->serial_number : "?");
        slot = std::move(hand);
    }
};

// One Revo2 per serial adapter. Try all ports before spending time on custom IDs.
// The generic stark_auto_detect only checks a fixed set of Modbus addresses.
inline Hands discover_hands(const std::vector<std::string>& ports, bool quick_only,
                            const std::atomic<bool>& running) {
    Hands hands;
    std::vector<std::string> unresolved;
    for (bool quick : {true, false}) {
        if (!quick && quick_only) break;
        for (const auto& port : quick ? ports : unresolved) {
            if (!running || (hands.left.handle && hands.right.handle)) return hands;
            if (!quick) spdlog::info("Scanning Modbus IDs 1-247 on {}. This may take a minute.", port);
            std::unique_ptr<CDeviceConfig, decltype(&free_device_config)> cfg(
                auto_detect_modbus_revo2(port.c_str(), quick), free_device_config);
            if (!running) return hands;
            if (cfg) {
                hands.bind(port, *cfg);
            } else if (quick) {
                unresolved.push_back(port);
            } else {
                spdlog::warn("No Revo2 detected on {}", port);
            }
        }
    }
    return hands;
}
