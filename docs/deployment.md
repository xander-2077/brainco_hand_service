# Jetson 部署与回滚

个人 Fork 的 `dev_revo2_touch` 用于 Revo2 Touch。官方基线为 `unitreerobotics/brainco_hand_service@d71996b`。
`origin` 指向个人 Fork，`upstream` 指向宇树。保留 `main` 跟踪上游。合并上游后在开发分支构建，
不要在已部署目录运行上游旧版构建命令，以免覆盖服务入口。建议使用独立工作树做上游合并。
协议见 [DDS 协议](dds_protocol.md)。

## 构建

依赖 Linux、Bash、Git、CMake 3.16+、C++17、Python 3、Unitree SDK2（含 ROS2 String_）和原版服务的构建依赖。
在 Jetson 使用拥有服务的 unitree 账号。已有仓库时进入仓库并执行 `git pull --ff-only`。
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

脚本从 HEAD 导出隔离快照，不含未跟踪的文件。使用 CTest 测试序列化，执行程序的
`--version` 检查动态链接。整个构建不连接串口。产物在 `build/release-<12位提交号>`，
包括程序、BrainCo SDK、完整 REVISION 和 SHA256SUMS。Unitree SDK2 和系统依赖由 Jetson 提供。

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

## 验收及回滚

在 PC 的服务仓库内使用装有 unitree_sdk2py 的 Python 执行只读检查。将 eno2 换成实际有线网卡。

```bash
python scripts/check_touch.py --net eno2 --seconds 6
```

检查两路电机状态、两个五指触觉话题、每指序号及错误标志。
空载时力和接近觉可为零。程序存活不能代替实机验收。
如果数据异常，先确认双手仍然可安全张开，再于 Jetson 执行：

```bash
./scripts/rollback.sh --hands-clear
cat ../releases/current/REVISION
journalctl -b -u brainco_hand.service -n 30 --no-pager
```

回滚切换到 previous 并保留另一版本。回滚后重新做 PC 验收。
首次备份若是未扩展的官方版本，仅提供电机状态，无触觉话题。
