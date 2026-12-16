**Revo2 Touch fork** · [Jetson build, deployment and rollback](docs/deployment.md) · [DDS protocol](docs/dds_protocol.md) · [Development plan](TODO.md)

Use the linked guide for deployment. The following upstream examples cover manual testing with the service stopped.

<div align="center">
  <h1 align="center">
    <a href="https://www.unitree.com" target="_blank">Brainco Hand Service</a>
  </h1>
  <a href="https://www.unitree.com/" target="_blank">
    <img src="https://www.unitree.com/images/0079f8938336436e955ea3a98c4e1e59.svg" alt="Unitree LOGO" width="15%">
  </a>
  <p align="center">
    <a> English </a> | <a href="README_zh-CN.md">中文</a> </a>
  </p>
</div>

# 0. 📖 Introduction

The G1 can be equipped with [BrainCoTech](https://www.brainco.cn)'s [Revo2 Dexterous Hand](https://www.brainco.cn/#/product/revo2), which features 6 degrees of freedom.

<p align="center">
  <a href="https://brainco-common-public.oss-cn-hangzhou.aliyuncs.com/web-config/docs-sdk/WbXwhniecMNLxKDj.webp">
    <img src="https://brainco-common-public.oss-cn-hangzhou.aliyuncs.com/web-config/docs-sdk/WbXwhniecMNLxKDj.webp" alt="dex1-1 gripper" style="width: 25%;">
  </a>
</p>

The dexterous hand is controlled via serial communication, and the manufacturer provides C and Python [SDKs](https://www.brainco-hz.com/docs/revolimb-hand/revo2/parameters.html).

In this repository, we convert serial messages into DDS messages so they can be used with [unitree_sdk2](https://github.com/unitreerobotics/unitree_sdk2) or [unitree_sdk2_python](https://github.com/unitreerobotics/unitree_sdk2_python).

- Each hand uses its own USB serial port. The service detects the baud rate and Modbus slave ID at startup and identifies the side via SDK 2.1.0 `hand_type`.
- Each hand uses `rt/brainco/{left,right}/cmd` and `/state`. Read the motor status code from `states[i].reserve[0]`. Revo2 Touch also publishes `/touch`.
- Per hand, the service targets 50 Hz command writes, 100 Hz motor feedback and 50 Hz JSON touch feedback. See [SDK migration and latency results](docs/sdk_2_1_0.md).
- In a [60-second test on a stationary G1](docs/sdk_2_1_0.md#g1-双手静态验收), both hands delivered 50 Hz touch messages. Individual fingertip sequence numbers changed about 47–48 times per second.
- Position and commanded speed range from 0 to 1. Feedback speed and current range from -1 to 1.
- It is recommended to set the speed of all fingers to 1.0.
- The finger indices are mapped as follows: [Thumb, Thumb_aux, Index, Middle, Ring, Pinky].

> Here is a similar project [unitree-g1-brainco-hand](https://github.com/BrainCoTech/unitree-g1-brainco-hand) you can refer to, which is adapted by BrainCoTech.

# 1. 📦 Installation

```bash
# at user development computing unit PC2 (NVIDIA Jetson Orin NX board)
sudo apt install libspdlog-dev libfmt-dev
cd ~
git clone -b dev_revo2_touch https://github.com/xander-2077/brainco_hand_service
cd brainco_hand_service
mkdir build && cd build
cmake ..
make -j6
```

# 2. 🚀 Launch

```bash
cd ~/brainco_hand_service/build/bin
# Run `sudo ./brainco_hand_server -h` for details. The output will be:
# Unitree Brainco Hand Service:
#  -h [ --help ]                  produce help message
#  -v [ --version ]               show version
#  --port arg                     restrict scanning to this serial port (repeatable)
#  --touch-hz arg (=50)           touch rate in Hz (20, 25 or 50)
#  --timing                       log rates and loop work time
#  --quick-scan                   only probe default IDs and skip the full scan
#  -n [ --network_interface ] arg dds network interface

# start server
sudo ./brainco_hand_server --network_interface eth0
# Simplified (defaults apply)
sudo ./brainco_hand_server

# at another terminal, run test examples
# Usage: ./test_brainco_hand_server [left|right]
# Default is 'left' if not specified.
# Normally, you should see the dexterous hand repeatedly perform the actions of making a fist and opening.

# test left side
cd ~/brainco_hand_service/build/bin
sudo ./test_brainco_hand_server
# or test right side
sudo ./test_brainco_hand_server right
```

# 3. [Deployment](docs/deployment.md)

# ❓ FAQ

1. Error when `make -j6`:

   ```bash
   unitree@ubuntu:~/brainco_hand_service/build$ make -j6
   Scanning dependencies of target brainco_hand_server
   Scanning dependencies of target test_brainco_hand_server
   [ 50%] Building CXX object CMakeFiles/test_brainco_hand_server.dir/test/test_brainco_hand_server.cpp.o
   [ 50%] Building CXX object CMakeFiles/brainco_hand_server.dir/main.cpp.o
   /home/unitree/brainco_hand_service/test/test_brainco_hand_server.cpp:1:10: fatal error: unitree/idl/go2/MotorCmds_.hpp: No such file or directory
       1 | #include <unitree/idl/go2/MotorCmds_.hpp>
         |          ^~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
   /home/unitree/brainco_hand_service/main.cpp:1:10: fatal error: unitree/idl/go2/MotorCmds_.hpp: No such file or directory
       1 | #include <unitree/idl/go2/MotorCmds_.hpp>
         |          ^~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
   compilation terminated.
   compilation terminated.
   ```

   This error mentions that the unitree_sdk2 headfile could not be found. First compile and install unitree_sdk2:

   ```bash
   cd ~
   git clone https://github.com/unitreerobotics/unitree_sdk2
   cd unitree_sdk2
   mkdir -p build && cd build
   cmake ..
   sudo make install
   ```

   

