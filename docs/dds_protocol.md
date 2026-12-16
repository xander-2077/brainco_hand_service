# Revo2 Touch DDS 协议 v1

Domain 0，每只手使用前缀 `rt/brainco/left` 或 `rt/brainco/right`。

| 后缀 | 类型 | 方向 | 目标频率 |
| --- | --- | --- | --- |
| `/cmd` | unitree_go MotorCmds_ | PC → Jetson | 接收频率由控制器决定，串口写入 50 Hz |
| `/state` | unitree_go MotorStates_ | Jetson → PC | 100 Hz |
| `/touch` | std_msgs String_ | Jetson → PC | 默认 50 Hz |

## 指令与调度

每手独占一条串口，使用单调时钟按 10 ms 划分时隙。每个时隙读取一次电机，偶数时隙先写入最新指令，
默认在奇数时隙读触觉。超时后跳过已错过的时隙，避免连续补发旧指令。频率是调度目标，单次 SDK 调用可能阻塞。
与官方 [Linux 采集示例](https://github.com/BrainCoTech/brainco-hand-sdk/blob/main/python/revo2/revo2_touch_collector.py)
采用相同的 50/100/50 Hz 目标，本服务仍由自己的串口线程执行。

`/cmd` 使用 `unitree_go::msg::dds_::MotorCmds_`。每帧必须有 6 个元素且各轴 `q`、`dq` 为有限数。
按原协议把位置与指令速度限制在 [0, 1] 后乘以 1000。SDK 的组合写入接口建议速度为 1–1000，
外部控制器建议发送 `dq=1.0`，避免依赖零速行为。回调在锁内替换完整指令，串口工作线程只复制快照。
同一写入周期内仅最新有效帧生效。异常帧或停止发送后沿用最近有效指令，尚无指令超时停机逻辑。
启动后未收到指令时沿用原有默认张开位置和最大速度。50 Hz 写入可能引入接近一个 20 ms 周期的等待。

## 电机反馈

`/state` 使用 `unitree_go::msg::dds_::MotorStates_`。六个电机依次为拇指弯曲、拇指旋转、食指、中指、无名指、小指。
每次成功读取后，同一帧的四项数据填入 `states[i]`。读取失败或上一帧仍在发布时跳过本帧。

| Python 字段 | 含义 |
| --- | --- |
| `q` | 归一化位置，0 张开，1 闭合 |
| `dq` | 归一化反馈速度，范围 [-1, 1]，正值为闭合方向 |
| `tau_est` | 归一化电流，范围 [-1, 1]，不能直接换算为力矩或接触力 |
| `reserve[0]` | SDK 原始电机状态码，0 空闲、1 运行、2 堵转或到达限位、3 持续施力、255 未知 |

C++ 使用 `msg.states()[i].reserve()[0]`，Python 使用 `msg.states[i].reserve[0]`。
状态码 2 不能单独证明抓取成功。旧版发布器未填充此字段，默认零无法证明电机处于空闲状态。

## 五指触觉

`/touch` 只为 SDK 识别为 `STARK_HARDWARE_TYPE_REVO2_TOUCH` 的电容式设备创建。
触觉启用请求得到通信确认后，预热约 1 秒开始轮询五指。启用失败时记录错误，仅保留电机服务。
触觉读取失败跳过该帧。启动参数 `--touch-hz` 可选 20、25、50，默认 50。触觉发布率和传感器实际更新率需分别检查。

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

## 与上游触觉分支的兼容性

[上游实验分支](https://github.com/unitreerobotics/brainco_hand_service/blob/b261e09/brainco_service.cpp#L117-L138)
给同名 `/touch` 选择了 `unitree_hg::msg::dds_::PressSensorState_`，但触觉读取后调用的是电机发布器。
使用该类型的订阅端无法直接接收本分支的 `String_`。上游代码的数组约定如下，其中 i = 0…4，顺序同五指。

| 上游字段 | 写入值 | 与当前协议的区别 |
| --- | --- | --- |
| `pressure[i]` | 法向力 / 100 | 对应 Fz |
| `pressure[i+5]` | 切向力 / 100 | 对应切向力大小 |
| `temperature[i]` | self_proximity1 | 只传第一路，float32 可能损失 uint32 精度 |
| `temperature[i+5]` | 切向方向角 | 单位为度，0xffff 表示无效 |

[Unitree C++ 定义](https://github.com/unitreerobotics/unitree_sdk2/blob/main/include/unitree/idl/hg/PressSensorState_.hpp)
与 [Python 定义](https://github.com/unitreerobotics/unitree_sdk2_python/blob/master/unitree_sdk2py/idl/unitree_hg/msg/dds_/_PressSensorState_.py)
均为两组 float32[12] 以及两个 uint32 标量 `lost`、`reserve`。上游没有填充两数组末两项和两个标量，
也没有传逐指状态字和有效性。上述映射是该实验分支的约定，不能从 Unitree 类型本身推断出接近值或方向角。

在本机用 Cyclone DDS Python 的 `serialize()` 测量，`PressSensorState_` 固定为 108 字节，
本仓库 `touch_fixture` 输出去掉换行后用 `String_` 序列化为 356 字节，均包含 4 字节封装头，未计 RTPS 和网络开销。
JSON 大小随样本变化。将接近值 3000000001 写入 float32 再读回得到 3000000000。
当前保留 `/touch` 的完整字段。若需要支持上游订阅端，建议在独立话题提供适配，并明确无效值处理。
