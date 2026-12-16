#pragma once

#include "hand_schedule.hpp"
#include <vector>
#include <stdint.h>
#include <chrono>
#include <iostream>
#include <boost/program_options.hpp>
#include <yaml-cpp/yaml.h>
#include <filesystem>
#include <spdlog/spdlog.h>
#include <memory>
#include <iomanip>


namespace param
{
    inline std::string VERSION = "1.1.0.0";
    namespace po = boost::program_options;


    po::variables_map helper(int argc, char** argv) 
    {
        po::options_description desc("Unitree Brainco Hand Service");
        desc.add_options()
            ("help,h", "produce help message")
            ("version,v", "show version")
            ("timing", "log per-hand rates and loop work time every 500 cycles")
            ("port", po::value<std::vector<std::string>>()->composing(), "only probe this serial port (repeatable)")
            ("touch-hz", po::value<unsigned>()->default_value(50), "touch polling rate: 20, 25 or 50 Hz")
            ("quick-scan", "only probe the SDK default Revo2 IDs, skip the full Modbus scan")
            ("network_interface,n", po::value<std::string>()->default_value(""), "dds network interface");

        po::variables_map vm;
        try {
            po::store(po::parse_command_line(argc, argv, desc), vm);
            po::notify(vm);
        } catch (const po::error& e) {
            std::cerr << e.what() << std::endl;
            exit(2);
        }
        if (!HandSchedule::valid_rate(vm["touch-hz"].as<unsigned>())) {
            std::cerr << "--touch-hz must be 20, 25 or 50" << std::endl;
            exit(2);
        }


        if (vm.count("help"))
        {
            std::cout << desc << std::endl;
            exit(0);
        }
        if (vm.count("version"))
        {
            std::cout << "Version: " << VERSION << " (Stark SDK 2.1.0)" << std::endl;
            exit(0);
        }


    #ifndef NDEBUG
        spdlog::set_level(spdlog::level::debug);
    #else
        spdlog::set_level(spdlog::level::info);
    #endif

        return vm;
    }


}