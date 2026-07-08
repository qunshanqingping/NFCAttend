# NFCAttend - 基于 STM32 的 NFC 考勤系统

基于 STM32F407VET6 + FreeRTOS 的 NFC 刷卡考勤终端，支持普通卡和图像卡两种模式，配备 OLED 显示、按键交互和 LED 状态指示。

## 硬件平台

| 组件 | 型号 |
|------|------|
| 主控 | STM32F407VET6 (Cortex-M4, 168MHz) |
| NFC 读卡 | RC522 (软件 SPI) |
| 显示屏 | SSD1306 / SH1106 OLED 128×64 (I2C) |
| 温度传感器 | DS18B20 (OneWire) |
| 按键 | 6 键矩阵 (K1-K6) |
| 状态指示灯 | 7 路 LED (L1-L7) |
| 蜂鸣器 | 无源蜂鸣器 (TIM PWM) |
| 麦克风 | MAX9814 (ADC 采集) |
| 存储 | W25Qxx Flash (SPI) |
| WiFi 模组 | ESP-01S (预留) |

## 软件架构

- **RTOS**: FreeRTOS V10.3.1 (CMSIS-RTOS2)
- **HAL**: STM32F4xx HAL Driver
- **GUI**: GUISlim 轻量图形库
- **Tick Rate**: 1000Hz

### 任务分配

| 任务 | 功能 |
|------|------|
| `guiTask` | UI 状态机、OLED 刷新 (优先级: AboveNormal) |
| `nfcTask` | RC522 寻卡/读卡/校验 (优先级: Normal) |
| `tempTask` | DS18B20 温度采集 (优先级: Low) |
| `keyTask` | 按键扫描与事件队列 (优先级: BelowNormal) |
| `ledTask` | LED 闪烁控制 (优先级: Low) |

### UI 状态机

```
BOOT → CLOCK → RESULT → CLOCK (循环)
              ↕
             ADMIN
             TIMESET
```

| 状态 | 说明 |
|------|------|
| **BOOT** | 开机动画 (LOGO + NFC考勤系统 + 功能设计1 + 开发者信息) |
| **CLOCK** | 待机时钟界面 (时间/日期/温度/星期 四角布局, 中心进度条) |
| **RESULT** | 刷卡结果显示 (冻结展示 3 秒) |
| **ADMIN** | 管理员设置 |
| **TIMESET** | 时间设置 |

### LED 状态指示

| LED | 含义 |
|-----|------|
| L1 | 检测到 NFC 卡 |
| L2 | 普通卡识别 |
| L3 | 图像卡识别 |

## NFC 卡数据结构

| 字段 | 大小 | 说明 |
|------|------|------|
| CID | 4 字节 | 卡号 (=UID) |
| SID | 4 字节 | 工号/学号 |
| PTS | 4 字节 | 积分 (预留) |
| CardType | 1 字节 | 0=普通卡, 1=图像卡, 2=管理卡 |
| CardStatus | 1 字节 | 状态标志 (预留) |
| Checksum | 2 字节 | 前 14 字节累加和 |
| Avatar | 384 字节 | 头像位图 48×64 (仅图像卡) |
| NameImg | 160 字节 | 姓名位图 80×16 |
| DeptImg | 160 字节 | 部门位图 80×16 |

### 卡类型

| 类型 | OLED 显示 | 说明 |
|------|-----------|------|
| **普通卡 (0)** | 姓名+部门居中 + 工号/时间/状态 | 无头像 |
| **图像卡 (1)** | 左侧头像 48×64 + 右侧信息 | 含头像 |
| **管理卡 (2)** | 同普通卡布局 | Status 显示 Admin |

## 考勤模式

通过系统配置切换：

| 模式 | 值 | 行为 |
|------|-----|------|
| `TERM_MODE_IN` | 0 | 仅入场 |
| `TERM_MODE_OUT` | 1 | 仅离场 |
| `TERM_MODE_BOTH` | 2 | 出入场 (自动判断在场状态) |

重复刷卡窗口: 10 秒内同一卡号不重复记录。

## 配置宏

| 宏 | 默认值 | 说明 |
|----|--------|------|
| `NFC_CHECKSUM_VERIFY` | `0U` | 1=启用校验和检查, 0=跳过 |

## 构建

### 工具链

- ARM GCC (`arm-none-eabi-gcc`)
- CMake 3.16+
- STM32CubeMX (项目生成)

### 编译

```bash
mkdir build && cd build
cmake .. -DCMAKE_TOOLCHAIN_FILE=cmake/gcc-arm-none-eabi.cmake
make -j$(nproc)
```

### 烧录

```bash
# ST-Link / J-Link 等调试器
openocd -f interface/stlink.cfg -f target/stm32f4x.cfg -c "program build/NFCAttend.elf verify reset exit"
```

## 目录结构

```
NFCAttend/
├── Core/
│   ├── Inc/            # 头文件
│   │   └── ui_state_machine.h
│   └── Src/            # 源码
│       ├── freertos.c  # FreeRTOS 任务定义 + NFC 读卡逻辑
│       ├── main.c      # 入口
│       └── ui_state_machine.c  # UI 状态机实现
├── Drivers/            # HAL 驱动 / CMSIS
├── Middlewares/        # FreeRTOS
├── User/Bsp/           # 外设驱动
│   ├── NFC/            # RC522 NFC 读卡
│   ├── OLED/           # SSD1306/SH1106 OLED
│   ├── Key/            # 按键矩阵
│   ├── LED/            # LED 控制
│   ├── RTC/            # 实时时钟
│   ├── ds18b20/        # 温度传感器
│   ├── w25qxx/         # Flash 存储
│   ├── ESP01/          # WiFi 模组 (预留)
│   └── delay/          # 微秒延时
├── lib/NFCAttend/      # 参考实现 (独立 Makefile 项目)
└── cmake/              # CMake 工具链配置
```

## License

MIT License
