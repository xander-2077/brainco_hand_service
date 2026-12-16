#pragma once

#include "stark-sdk.h"
#include <unitree/idl/go2/MotorStates_.hpp>
#include <cstddef>

inline void fill_motor_states(const CMotorStatusData& status, unitree_go::msg::dds_::MotorStates_& msg) {
    auto& states = msg.states();
    states.resize(6);
    for (std::size_t i = 0; i < states.size(); ++i) {
        states[i].q() = status.positions[i] / 1000.f;
        states[i].dq() = status.speeds[i] / 1000.f;
        states[i].tau_est() = status.currents[i] / 1000.f;
        states[i].reserve()[0] = status.states[i];
    }
}
