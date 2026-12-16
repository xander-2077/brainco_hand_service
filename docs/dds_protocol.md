# Revo2 Touch DDS 协议 v1

Domain 0，每只手使用前缀 `rt/brainco/left` 或 `rt/brainco/right`。

| 后缀 | 类型 | 方向 | 目标频率 |
| --- | --- | --- | --- |
| `/cmd` | unitree_go MotorCmds_ | PC → Jetson | 按控制器发送 |
| `/state` | unitree_go MotorStates_ | Jetson → PC | 100 Hz |
| `/touch` | std_msgs String_ | Jetson → PC | 20 Hz |

电机协议沿用原版服务。六个电机按拇指两轴、食指、中指、无名指、小指排列。
`/touch` 只为硬件类型 6 的 Revo2 Touch 创建。串口由各手自己的 worker 独占，
电机更新后每隔至少 50 ms 轮询一次五指。读取失败时跳过该帧。

String_ 的 data 是五个 JSON 对象组成的数组，依次为拇指、食指、中指、无名指、小指。
每个对象来自同一轮触觉读取。示例中第三指缺少有效的切向方向，第四指报告超时。

```json
[
  {"status":256,"proximity":[8123,0,0],"force3d":[0.3,-0.4,1.2]},
  {"status":512,"proximity":[0,0,0],"force3d":[0,0,0]},
  {"status":768,"proximity":[1024,0,0],"force3d":null},
  {"status":1028,"proximity":null,"force3d":null},
  {"status":1280,"proximity":[0,0,0],"force3d":[0,0,0]}
]
```

- `force3d` 为指腹局部 [Fx,Fy,Fz]，单位 N。法向和切向原始读数除以 100。
  Fx = Ft cos(θ)，Fy = Ft sin(θ)，Fz = Fn。θ 从度转为弧度。力值为 0xffff 或有切向力却缺方向时为 null。
- `proximity` 为 SDK 原始 uint32 三元组 [self_proximity1,self_proximity2,mutual_proximity]。
  当前硬件每指只有第一路有效，单位为电容变化原始值，未换算成距离。
- `status` 为 SDK uint16 状态字。高字节为逐指采样序号，会回绕。低字节 0x01 表示原始值错误，
  0x02 表示未更新或饱和，0x04 表示持续触发超时。低字节非零时两项测量均为 null。
  接触变化时可能暂时触发标志，不能仅凭一次异常推断硬件损坏。
- 客户端需逐指确认序号发生变化。超过 250 ms 未变化、DDS 中断、缺值都应视为无效。
  固定计数可能伴随正常的 DDS 发布频率。不要用零替代无效力。两手之间没有跨设备时间同步。

参考 [BrainCo 状态字说明](https://github.com/BrainCoTech/brainco-hand-sdk/blob/main/python/revo2/revo2_touch.py)
和[三维力计算](https://github.com/BrainCoTech/brainco-hand-sdk/blob/main/python/gui/capacitive_touch_panel.py)。
