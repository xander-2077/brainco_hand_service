**Revo2 Touch 分支** · [Jetson 构建、部署与回滚](docs/deployment.md) · [DDS 协议](docs/dds_protocol.md) · [开发计划](TODO.md)

部署请使用上述指南。下文手动测试示例仅限服务停止且双手可安全运动时使用。

<div align="center">
  <h1 align="center">
    <a href="https://www.unitree.com" target="_blank">Brainco Hand Service</a>
  </h1>
  <a href="https://www.unitree.com/" target="_blank">
    <img src="https://www.unitree.com/images/0079f8938336436e955ea3a98c4e1e59.svg" alt="Unitree LOGO" width="15%">
  </a>
  <p align="center">
    <a href="README.md"> English </a> | <a>中文</a> </a>
  </p>
</div>


# 0. 📖 介绍

G1 可以搭载[强脑科技](https://www.brainco.cn)的 [第二代仿生灵巧手 Revo2](https://www.brainco.cn/#/product/revo2)，它具有 6 个自由度。

<p align="center">
  <a href="https://brainco-common-public.oss-cn-hangzhou.aliyuncs.com/web-config/docs-sdk/WbXwhniecMNLxKDj.webp">
    <img src="https://brainco-common-public.oss-cn-hangzhou.aliyuncs.com/web-config/docs-sdk/WbXwhniecMNLxKDj.webp" alt="dex1-1 gripper" style="width: 25%;">
  </a>
</p>


灵巧手通过串口进行控制，厂商提供了 C 和 Python 的 [SDK](https://www.brainco-hz.com/docs/revolimb-hand/revo2/parameters.html)。

在本仓库中，我们将串口消息转换成 DDS 消息，以便可以与 [unitree_sdk2](https://github.com/unitreerobotics/unitree_sdk2) 或 [unitree_sdk2_python](https://github.com/unitreerobotics/unitree_sdk2_python) 配合使用。

* 每只手独占一个 USB 串口。启动时自动探测波特率和 Modbus 从站 ID，按 SDK 2.1.0 的 `hand_type` 判断左右手。
* 每只手使用 `rt/brainco/{left,right}/cmd` 和 `/state`。电机运行状态见 `states[i].reserve[0]`。Revo2 Touch 另发 `/touch`。
* 每手默认 50 Hz 写指令、100 Hz 读电机、50 Hz 读触觉。触觉沿用 JSON，详见 [SDK 迁移与延时实测](docs/sdk_2_1_0.md)。
* [G1 双手静态验收](docs/sdk_2_1_0.md#g1-双手静态验收) 中，60 秒内每手触觉实收 50 Hz，逐指序号每秒变化约 47–48 次。
* 位置和指令速度范围为 [0, 1]，反馈速度和电流范围为 [-1, 1]。
* 推荐将所有手指速度都设置为 1.0。
* 手指索引映射如下：[拇指、拇指副指、食指、中指、无名指、小指]。

> 你还可以参考一个类似项目 [unitree-g1-brainco-hand](https://github.com/BrainCoTech/unitree-g1-brainco-hand)，该项目由 BrainCoTech 适配。

# 1. 📦 安装

```bash
# 在用户开发计算单元 PC2（NVIDIA Jetson Orin NX 板）上
sudo apt install libspdlog-dev libfmt-dev
cd ~
git clone -b dev_revo2_touch https://github.com/xander-2077/brainco_hand_service
cd brainco_hand_service
mkdir build && cd build
cmake ..
make -j6
```

# 2. 🚀 启动

```bash
cd ~/brainco_hand_service/build/bin
# 运行 `sudo ./brainco_hand_server -h` 获取更多信息。输出如下：
# Unitree Brainco Hand Service:
#  -h [ --help ]                  显示帮助信息
#  -v [ --version ]               显示版本
#  --port arg                     指定候选串口，可重复传入
#  --touch-hz arg (=50)           触觉频率，可选 20、25、50 Hz
#  --timing                       输出各项频率和循环工作耗时
#  --quick-scan                   只探测 SDK 默认 ID，跳过完整扫描
#  -n [ --network_interface ] arg 指定 DDS 网络接口

# 启动服务
sudo ./brainco_hand_server --network_interface eth0
# 简化（使用默认配置）
sudo ./brainco_hand_server

# 另一个终端，运行测试示例
# 用法: ./test_brainco_hand_server [left|right]
# 若未指定，默认为 left。
# 正常情况下，你会看到灵巧手反复做握拳和张开动作。

# 测试左手
cd ~/brainco_hand_service/build/bin
sudo ./test_brainco_hand_server
# 或测试右手
sudo ./test_brainco_hand_server right
```

# 3. [部署与回滚](docs/deployment.md)

# ❓ 常见问题

1. `make -j6` 出错：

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

   该错误说明 unitree_sdk2 头文件未找到。先编译并安装 unitree_sdk2：

   ```bash
   cd ~
   git clone https://github.com/unitreerobotics/unitree_sdk2
   cd unitree_sdk2
   mkdir -p build && cd build
   cmake ..
   sudo make install
   ```
