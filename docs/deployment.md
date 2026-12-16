# Jetson 部署与回滚

个人 Fork 的 `dev_revo2_touch` 用于 Revo2 Touch。官方基线为 `unitreerobotics/brainco_hand_service@d71996b`。
`origin` 指向个人 Fork，`upstream` 指向宇树。保留 `main` 跟踪上游。合并上游后在开发分支构建，
不要在已部署目录运行上游旧版构建命令，以免覆盖服务入口。建议使用独立工作树做上游合并。
协议见 [DDS 协议](dds_protocol.md)。

## 构建

依赖 Linux、Bash、Git、CMake 3.16+、C++17、Python 3、Unitree SDK2（含 ROS2 String_）和原版服务的构建依赖。
在 Jetson 使用拥有服务的 unitree 账号。先确认旧服务属于哪种安装方式，再更新仓库。

- 已使用 `releases/current` 的安装保留旧发布目录。程序和 SDK 必须成对回滚。
- 旧版原地安装直接加载仓库内的动态库。**更新工作树前**将原程序及 `lib/$(uname -m)/libbc_stark_sdk.so`
  备份到仓库外。优先在原版本完成独立发布目录迁移。不要让旧程序在拉取新代码后直接加载 2.1.0。
  若原库已被替换且旧进程仍在运行，首次迁移时可设置 `LEGACY_SDK=/绝对路径/原版库` 指向已确认匹配的备份。
  未显式指定时，脚本核对旧进程实际映射的库及其 inode，无法核对就停止切换。

构建和手动运行时使用干净终端。ROS 2 环境中的 `libddsc.so` 可能与 Unitree 自带的 `libddscxx.so` 不匹配。
本机混用曾导致 DDS 初始化崩溃。可用 `ldd build/bin/brainco_hand_server | grep dds` 核对，
本机去掉进程继承的 `LD_LIBRARY_PATH` 后两者均解析到 `/usr/local/lib`。

新建时执行以下命令。

```bash
mkdir -p ~/brainco_related
cd ~/brainco_related
git clone -b dev_revo2_touch https://github.com/xander-2077/brainco_hand_service.git
cd brainco_hand_service
git remote add upstream https://github.com/unitreerobotics/brainco_hand_service.git
```

```bash
./scripts/build.sh
```

脚本从 HEAD 导出隔离快照，不含未跟踪的文件。先校验 `lib/SHA256SUMS`，再用 CTest 覆盖指令并发与调度、电机反馈、双虚拟串口探测、触觉序列化和逐指新鲜度统计，
再用程序的 `--version` 检查动态链接。测试只使用 Linux 伪终端，不连接实物。产物在 `build/release-<12位提交号>`，
包括程序、BrainCo SDK、完整 REVISION 和 SHA256SUMS。Unitree SDK2 和系统依赖由 Jetson 提供。

## 串口发现

每只手使用独立的 USB 串口。启动时收集 `/dev/ttyUSB*`、`/dev/ttyHAND*`、`/dev/ttyUN*`，解析并去重设备别名。
服务先调用 SDK 的 Revo2 快速探测，尝试默认地址和多个波特率。若仍缺一侧，再对没有响应的端口逐个扫描
Modbus 地址 1–247，找到双手即停止。扫描只读取配置，不改变设备波特率或地址。
按 SDK 2.1.0 的 `hand_type` 分配左右手，同侧重复设备只保留第一只。电机和触觉均使用对应端口探测到的 ID。

所有探测结束后才启动控制线程。在本机虚拟串口上，2.1.0 的 Revo2 自动探测尝试 460800、1000000、2000000，单个无响应端口完整扫描约 38 秒。SDK 单次调用期间 SIGINT 也要等扫描返回。
可重复指定 `--port /dev/ttyHAND0 --port /dev/ttyHAND1` 限定候选串口。仅使用默认地址时，手动启动可加 `--quick-scan` 跳过完整扫描。候选端口会收到 Modbus 探测请求，避免混接无关设备。
检查日志中的左右手、端口、波特率、从站 ID 和硬件类型，确认与实物相符。启动服务可能使手指运动。

## 切换

**每次启动服务都可能触发双手默认张开。先停止外部控制，确认双手空载且活动范围清空。**
只允许一个进程占用串口。不要在控制任务期间部署或回滚。

已有原版 `brainco_hand.service` 时，在仓库根目录执行以下命令。

```bash
./scripts/deploy.sh --hands-clear
systemctl status brainco_hand.service --no-pager
cat ../releases/current/REVISION
```

脚本要求 systemd 以当前用户运行、Restart=always，入口为本仓库 bin/brainco_hand_server，
且没有额外启动参数。初次迁移将旧程序、SDK 和 unit 配置备份到相邻的
`releases/legacy-<程序摘要前12位>`。原 systemd 入口安装固定的 launch.sh 副本。
入口解析 releases/current，使用该版本的 SDK 和二进制。切换只原子更新软链接。
脚本核对 PID 和路径，发送 SIGINT 让串口线程正常结束，由 systemd 重启。
启动失败会恢复原链接，仍需查看日志并验证实际进程。脚本不会自动重置或校准触觉。

全新安装且没有服务时，先执行 `./scripts/deploy.sh --prepare` 安装入口和初始版本，
确认安全后才运行 `bash setup_autostart.sh` 安装并启动 systemd 服务。该安装脚本需要 sudo。
已有服务时无需重复安装。

如 Jetson 装有 unitree_sdk2py，可在调用部署脚本时设置 `VERIFY_DDS_NET=eth0`，切换成功后额外运行本机只读检查。
默认检查双手，单手可加 `VERIFY_DDS_SIDE=left` 或 `right`。串口完整扫描可能超过检查窗口，可等扫描结束后再验收。
若仅 DDS 检查失败，脚本返回失败，保留已启动版本供排查，避免再次重启引发动作。未设置该变量时只确认进程状态。

## 验收及回滚

在 PC 的服务仓库内使用装有 unitree_sdk2py 的 Python 执行只读检查。将 eno2 换成实际有线网卡。

```bash
python scripts/check_touch.py --net eno2 --seconds 6
```

检查两路电机状态、两个五指触觉话题、每指序号及错误标志。单手可指定 `--side left` 或 `--side right`。
脚本打印最后一帧的六个电机状态、收包间隔 P99 和最大值，以及逐指序号变化率、重复率和最长变化间隔。
P99 只统计窗口内完整的收包间隔。超时检查也覆盖窗口首尾，无更新超过 250 ms 即失败。
PASS 表示通过格式和数据新鲜度检查，仍需对照 100/50 Hz 目标查看实际速率。
可将采集时间改为 60 秒，与 [G1 双手静态验收](sdk_2_1_0.md#g1-双手静态验收) 对照。
手动运行服务加 `--timing` 可每 500 个工作周期记录写请求、反馈入队、
触觉发送频率、每轮工作耗时 P95/P99 和超过 10 ms 的次数。首个窗口包含约 1 秒预热，预期触觉约 40 Hz。
统计写请求次数不代表设备已执行指令。
空载时力和接近觉可为零。程序存活不能代替实机验收。
如果数据异常，先确认双手仍然可安全张开，再于 Jetson 执行：

```bash
./scripts/rollback.sh --hands-clear
cat ../releases/current/REVISION
journalctl -b -u brainco_hand.service -n 30 --no-pager
```

回滚切换到 previous 并保留另一版本。回滚后重新做 PC 验收。
首次备份若是未扩展的官方版本，仅提供电机状态，无触觉话题。
