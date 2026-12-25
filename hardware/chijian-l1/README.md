# 尺间 L1：电子倾角 + 设备端离线储存（开发参考原型）

**版本状态：** C++ 纯协议与数学测试及 CAD 端 JS 单元测试已通过；ESP32 Arduino 固件未实际编译/烧录，模块尚未接入，未测试传感器、电池、射频或掉电耐久。固件默认只有 USB 串口模拟测距入口，不会自行启动激光。真实 M703A/M88 等测距模块的具体版本和 UART 命令、数据格式、量程仍需厂商书面确认；不向未知设备随机发送命令。

## 硬件

- ESP32-C3 DevKit（Arduino-ESP32 3.x 核心，USB 编程）；板上 Flash 建议 4MB 或以上，分区至少提供 256 KiB LittleFS。
- ST LIS3DH 三轴加速度计 3.3V I²C 模块：VCC→3.3V（核对模块自己的供电要求），GND→GND，SDA→GPIO4，SCL→GPIO5，SA0 选择 0x18（0x19 版本修改常量）。确认板载 I²C 上拉到 3.3V。芯片 X 正轴朝向出光方向，Z 正轴朝上，固定安装后校准；核对实际开发板引出与复用。
- 完整测距模块（Class 1 或 Class 2），优先选厂家提供 UART TTL/CMOS 版本与使用手册。JRT M703A 40m 是候选而非兼容性保证。只有厂家确认的供电/信号电平才可接，不能将 5V 或 RS232 电平直接连接 ESP32-C3。使用稳定供电（按厂家额定电流留余量），确保共地；UART 预留 GPIO6 RX、GPIO7 TX（核对实际板），当前固件不使用或驱动 UART 激光模块。
- 原型先用 USB 供电，成品再选合规带保护电池、支持电源路径管理的充电模组和稳压电路；不得直焊裸电芯/绕过保护。
- 预留 SSD1306 I²C OLED（0x3C）、测量按钮；当前固件通过 USB 串口看结果，OLED/实体按键驱动尚未实现。时间戳需要可选 DS3231 RTC 或后续手机授时；当前记录只有设备 ID、持久编号，没有虚构的实际测量时间。CAD 导出的是手机收到记录的时间。

## 倾角与距离

静止测量，LIS3DH 以 ±2g、50Hz、高分辨率模式读取 12 组 XYZ。检测重力模长及倾角变化，明显运动/读取失败/未校准则保留原始斜距，但标记倾角无效，不提供水平距。倾角是沿光轴相对水平面的仰角，不是水平罗盘方位。

- θ = atan2(ax, √(ay² + az²)) - 零点偏移；
- H = D × cos(θ)；Δz = D × sin(θ)；
- 示例：5,000 mm、+30° → 水平 4,330 mm，高差 +2,500 mm。
- CAL 仅做水平面单点零偏校准；不替代六面校准、机械光轴配准、温漂测试，不能承诺角度测量精度。机械固定后用可靠水平参考和已知角度测试。
- 程序显示角度分辨率 0.01° 属于编码精度，绝非传感器角精度。墙体距离需复测，特别是在较大倾角下。

## 烧录及模拟测试

Arduino IDE 安装 Espressif Arduino-ESP32 3.x，选择 ESP32C3 Dev Module（按实际板），Flash size 及包含 LittleFS 的分区按板卡配置。打开当前目录 chijian-l1.ino，编译并通过 USB 烧录；串口波特率 115200。使用 Windows/Linux 也可编程，无需 Mac。Arduino IDE 的具体版本/板卡包需要实机确认。

1. **首次全新、确认没有任何待保留数据的闪存**：如果提示 mount failed，可输入 INIT FACTORY EMPTY 初始化未挂载的 LittleFS。这个指令会抹除该分区，仅用于确认全新空板。如果原板已有数据，则不要执行，先恢复/备份。
2. 将设备放在水平参考面，输入 CAL；输入 ANGLE 查看按需采样角度。
3. 输入 MM 5000，生成模拟距离记录（不是实测）；COUNT 查询记录数。设备内完成倾角计算、先写盘并回读校验，再发 BLE。
4. 手机打开能访问 BLE 的尺间 CAD（Android Chrome 或适用的 iPhone BLE 浏览器；iOS 原生版待编译），点蓝牙 → L1 设备预设 → 扫描选择 ChiJian-L1-… → 订阅。可在记录列表看到模拟数据；默认不自动画线。对已获取的真实数据经过核验后才勾选允许绘图。
5. 断开手机再录几条，关闭电源、重新启动。重新连接后点击「同步离线记录」，手机补传、按设备 ID + 记录编号去重。历史/模拟记录绝不会自动绘图，可点击手动填入长度；同步失败可重复，设备记录不删除。导出 CSV 可在电脑检查。
6. 真实距离驱动在厂商数据帧校验通过后，调用 recordMeasurement(mm, false)（在 Arduino 主循环内）。目前刻意不实现激光触发或未知厂商指令。

## 离线日志和断电边界

设备 LittleFS 每条记录固定 24 字节（20 字节原始数据 + 4 字节 CRC32），最多 5000 条，约 120 KB 数据，不覆盖旧记录。每条 append、flush、close 并回读确认才报告成功；掉电后恢复完整连续前缀。若尾部损坏、写失败或容量满，停止追加并明确报错、保留可读取前缀，不自动格式化，也不静默丢弃旧记录。没有真实掉电测试，不能保证最后一次写入必然保存。请同步/导出并备份后再维护日志；当前没有清除历史的手机命令。

## BLE 无需输入 UUID（选择 L1 预设）

- Service: 4c310000-3e7d-4f85-9f58-63cb532a1c01
- Record / Notify: 4c310001-3e7d-4f85-9f58-63cb532a1c01
- Control / Write with response: 4c310002-3e7d-4f85-9f58-63cb532a1c01，写入单字节 0x53 请求完整历史，不触发激光。
- 20-byte measurement frame (little endian): [0] 0xC1; [1] flags (1=valid calibrated tilt, 2=history, 4=simulated); [2..5] device ID uint32; [6..9] measurement ID uint32 (1..5000); [10..13] slant mm uint32; [14..15] tilt centidegrees int16 (-32768 invalid); [16..19] horizontal mm uint32 (0 when invalid or vertical). CAD computes signed height difference; no actual timestamp.
- 10-byte sync end: 0xC2, reserved 0, device ID uint32, count uint32. Notifications are paced but best effort; CAD checks missing numbers and can request again; no erase on acknowledgment. Protocol does not guarantee authenticated pairing/encryption at this stage; prototype only. No automatic distance import from unknown devices.
- CAD validates geometry and flags, deduplicates, refuses same-key conflicting content, uses horizontal distance by default, and never auto-draws historical/simulated data. Existing generic BLE parsing remains.

## Tests

    g++ -std=c++17 hardware/chijian-l1/protocol-test.cpp -o /tmp/l1proto && /tmp/l1proto
    node tests/l1-protocol-unit.cjs
    # For an actual browser integration test, install Playwright + Chromium and provide its binary:
    CHROMIUM=/path/to/chromium node tests/l1-test.cjs

Test results scope: mathematical core and packet integrity, JS decoder, dedup, simulation safety, missing-history detection, CSV content; browser executable unavailable in this run; native compile and true hardware tests pending.

Laser safety: buy a complete certified Class 1/2 module, never alter the optical path or drive current; no exposure to eyes or people. Verify the finished enclosure, optical openings, electrical isolation and final safety classification rather than assuming component certification covers the complete product.
