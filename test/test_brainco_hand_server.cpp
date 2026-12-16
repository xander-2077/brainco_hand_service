#include <unitree/robot/channel/channel_publisher.hpp>
#include <array>
#include <iostream>
#include "dds/Subscription.h"
#include <unitree/idl/go2/MotorCmds_.hpp>
#include <unitree/idl/go2/MotorStates_.hpp>

int main(int argc, char** argv)
{
    std::cout << "Usage: sudo " << argv[0] << " [left|right]" << std::endl;
    std::cout << "Default is 'left' if not specified." << std::endl;
    
    unitree::robot::ChannelFactory::Instance()->Init(0, "");

    std::string ns = argc > 1 ? argv[1] : "left";
    unitree::robot::ChannelPublisher<unitree_go::msg::dds_::MotorCmds_> lowcmd("rt/brainco/"+ns+"/cmd");
    lowcmd.InitChannel();
    unitree_go::msg::dds_::MotorCmds_ command;
    command.cmds().resize(6);
    for(auto & finger : command.cmds())
    {
        finger.dq() = 1.; // max speed
    }
    auto lowstate = std::make_shared<unitree::robot::SubscriptionBase<unitree_go::msg::dds_::MotorStates_>>("rt/brainco/"+ns+"/state");
    lowstate->wait_for_connection();

    std::array<float, 6> positions;

    auto hand_ctrl = [&](std::array<float, 6> & pos)
    {
        for(int i(0); i<6; i++)
        {
            command.cmds()[i].q() = pos[i];
        }
        lowcmd.Write(command);
    };

    while ( true)
    {
        positions = {0, 0, 0, 0, 0, 0};
        hand_ctrl(positions);
        std::this_thread::sleep_for(std::chrono::milliseconds(700));
        positions = {0, 1, 1, 1, 1, 1};
        hand_ctrl(positions);
        std::this_thread::sleep_for(std::chrono::milliseconds(700));
        positions = {1, 1, 1, 1, 1, 1};
        hand_ctrl(positions);
        std::this_thread::sleep_for(std::chrono::milliseconds(700));
    }
    
    return 0;
}