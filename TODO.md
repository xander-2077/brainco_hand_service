# Revo2 Touch 开发计划

`dev_revo2_touch` 默认使用 Stark SDK 2.1.0。触觉继续通过 [JSON 协议 v1](docs/dds_protocol.md) 发布。
参见 [SDK 迁移与延时测试](docs/sdk_2_1_0.md) 和 [Jetson 部署与回滚](docs/deployment.md)。

## 已完成

- [x] 将六路电机状态写入 `/state` 的 `states[i].reserve[0]`，修复发布锁及示例程序的并发访问。
- [x] 启动时探测波特率和 Modbus ID，按 `hand_type` 绑定左右手。支持 `--port` 白名单、快速扫描和自定义 ID 补扫。
- [x] 同步升级两架构动态库、头文件、许可和校验值。启用触觉时检查 Modbus 通信结果。回滚备份核对原进程加载的库。
- [x] 控制回调校验六轴长度与有限值，串口线程读取加锁快照。测试覆盖高频并发写读、异常帧和触觉状态字高字节。
- [x] 电机写入 50 Hz、反馈 100 Hz、触觉默认 50 Hz。添加 `--touch-hz`、`--timing` 及双手本机 DDS 基准测试。
- [x] 更新 x86_64 CI 构建分支、SDK 来源、CTest 和发布目录。在本机隔离快照验证打包和首次安装准备。
- [x] 完成 [G1 双手静态验收](docs/sdk_2_1_0.md#g1-双手静态验收)。核对 ARM64 动态链接、双手识别及串口别名。
  60 秒内每手触觉实收 50 Hz，逐指序号变化约 47–48 Hz。只读检查脚本已支持复测重复率和最长更新间隔。

## P0 · 上机和回滚验收

- [ ] 在实机测试单手接入和自定义 ID。对照日志、设备铭牌和实际运动确认手侧、六轴顺序和电机状态码。
- [ ] 对比空载与正常接触时两手的首帧时间、五指逐指序号和状态标志。检查 50 Hz 下触觉新样本率及电机循环 P95/P99。
  将串口读写、DDS 入队与 PC 实收频率分开记录。若 50 Hz 持续影响电机时序，复测 25、20 Hz。
- [ ] 在测试机演练旧版本迁移、启动超时、单手缺失、DDS 验收失败与回滚。确认旧程序配套旧库。
  回滚后分别检查进程、动态链接与 DDS 数据新鲜度。
- [ ] 明确外部控制器掉线后的动作策略。现有逻辑重复最后一帧有效目标，尚未实现命令超时策略。

## P1 · 串口与时序

- [ ] SDK 的 Revo2 完整扫描是阻塞调用。评估可中断方案，保留自定义从站 ID，测试无响应端口的退出时间。
  通用 `stark_auto_detect` 只查部分地址，不能直接取代 `auto_detect_modbus_revo2` 的 1–247 补扫。
- [ ] 对需要 115200 或 5000000 的设备验证显式通信参数方案。2.1.0 的 Revo2 自动扫描不再尝试这两档。
- [ ] 采集真实网络下从传感器到控制器的延时分布。先校准 PC 和 Jetson 的时钟偏移，再区分采样、传输和处理延时。
- [ ] 补充 ARM64 持续集成，覆盖受支持的 Unitree SDK2 及 Cyclone DDS 组合。

## P2 · 专用二进制触觉 IDL 草案

仅作设计，当前服务不发布二进制触觉。新增话题 `rt/brainco/{left,right}/touch_v2`，DDS 类型为
`brainco::msg::dds_::TouchState_`。保留旧 `/touch` 的 `std_msgs::msg::dds_::String_`，避免同名异型。

```idl
module brainco {
  module msg {
    module dds_ {
      @final struct Fingertip_ {
        float force_n[3];
        unsigned long proximity[3];
        unsigned short status;
        octet valid_mask;
        octet reserved;
      };

      @final struct TouchState_ {
        unsigned long long read_start_ns;
        unsigned long long read_end_ns;
        unsigned long frame_id;
        octet hand_side;
        octet reserved[3];
        Fingertip_ fingers[5];
      };
    };
  };
};
```

- `fingers` 顺序为拇指、食指、中指、无名指、小指。指腹局部 `force_n` 为 [Fx, Fy, Fz]，单位 N。
  `proximity` 保留三路 uint32 原值。与 v1 使用相同的角度、单位、异常判断与帧来源。
- `status` 原样保存 16 位状态字，高字节为传感器序号，低字节为错误标志。
  `valid_mask` 的 bit 0 表示力向量有效，bit 1 表示接近值三元组有效。无效时相应位清零，
  负载写零，接收端必须先看有效位，转换回 JSON 时恢复为 `null`。所有保留位和保留字段写零。
- `hand_side` 固定 0 左、1 右，与话题交叉校验。`frame_id` 每手每次读请求递增，按 uint32 回绕，
  进程重启从零开始。读失败不发帧。序号缺口可能来自读失败或传输丢帧，不能代替逐指传感器序号。
- 时间戳取发布机 `CLOCK_MONOTONIC`，单位 ns，分别在 SDK 读调用前后采集，不代表传感器内部采样时刻。
  同一 Jetson 的双手可按读取时间窗对齐，不允许直接减去另一台机器的单调时间。
- QoS 候选为 volatile、best effort、keep last 1。记录任务单独评估可靠性与队列深度，验证慢订阅端不会拖慢串口。
- [ ] 用同一 IDL 生成 C++ 和 Python 类型，校验类型名、CDR 布局和跨语言往返。用已有离线样本验证
  大于 2²⁴ 的接近值、无效方向、状态位、序号回绕、读失败和手侧。
- [ ] 在一次串口读取后并行编码 v1/v2，确保没有额外硬件请求。比较同一批样本的字节数、CPU、P99 延时及丢帧率。
  仅在确定有收益且订阅端完成迁移后调整默认发布方式。
- [ ] 如需兼容上游 `PressSensorState_`，单独提供 `/touch_press` 适配器，明确方向角无效值及 float32 精度限制。
  该映射无法无损容纳完整 v1 数据，详见 [字段对比](docs/dds_protocol.md#与上游触觉分支的兼容性)。
