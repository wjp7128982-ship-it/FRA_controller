基础版固件（firmware_basic）

说明
- 位置：`firmware/basic/firmware_basic`（可被 `arduino-cli` 作为 sketch 编译上传）
- 支持板型：Arduino UNO / Arduino MEGA2560 / ESP32 Dev (ESP32) / ESP32-S3 Dev（使用通用 Arduino API）
- 串口波特率：115200

MEGA2560 定时器注意事项
- 为避免电机速度脚 44/45/46（Timer5 PWM）与 Servo 库冲突，本固件在 MEGA2560 上不使用 Servo 库。
- MEGA2560 舵机由 Timer4 生成 50Hz 脉冲，因此 Timer4 对应的 PWM 引脚 6/7/8 可能无法再正常使用 `analogWrite()`。

协议（文本行，以换行结束 `\n`）：
- `PING` -> `PONG`
- `GET_VER` -> `VER:2.0.0`
- `WRITE:<PIN>:<0/1>` -> `OK` 或 `ERR`
- `READ:<PIN>` -> `<PIN>:<value>`（支持 `D13` / `A0` / `13` 形式）
- `PWM:<PIN>:<0..255>` -> `OK` 或 `ERR`
- `S<id>:<PIN>:<0..180>` -> `OK` 或 `ERR`（id 1..6）
- 电机（MEGA2560 固定映射，SIMPLE 组）：`M1:CW:123` / `M1:CCW:123`（M1..M4）
- 电机（引脚配置模式）：`M1:PIN:<speedPin>:<dirPin>:<val>`（M1..M4；val 支持负数表示反转）

外接电机驱动模块使用（引脚配置模式）

适用场景
- 你用的是常见 L298N 双 H 桥模块（带 IN1/IN2/ENA，IN3/IN4/ENB），想让上位机通过“两个可配置引脚号”来控制电机方向与速度。

本固件对 `M*:PIN:<speedPin>:<dirPin>:<val>` 的语义（非常重要）
- `speedPin`：速度 PWM 引脚（使用 `analogWrite(speedPin, abs(val))`）
- `dirPin`：方向 IO 引脚（使用 `digitalWrite(dirPin, val<0 ? HIGH : LOW)`）
- `val`：范围 `-255..255`（负数表示反转）

执行规则（按当前固件实现）
- 停止：`digitalWrite(dirPin, LOW)`；`analogWrite(speedPin, 0)`
- 正转（val>=0 且 >0）：`digitalWrite(dirPin, LOW)`；`analogWrite(speedPin, val)`
- 反转（val<0）：`digitalWrite(dirPin, HIGH)`；`analogWrite(speedPin, abs(val))`

推荐接线方式（两种典型外设）

1) DIR+PWM 输入型驱动（最匹配本模式）
- Arduino `speedPin` -> 驱动的 `PWM/EN`
- Arduino `dirPin` -> 驱动的 `DIR`

2) L298N / 双 IN 型驱动（IN1/IN2）
- L298N 想做到“标准无级调速 + 正反转”，通常需要 3 根线：`ENA(PWM)` + `IN1/IN2(方向)`。
- 本模式只有两根线（speedPin + dirPin），更适合 DIR+PWM 驱动。
- 若你仍坚持用 L298N：建议把 `speedPin` 接到 `ENA`（取下 ENA 跳帽），`dirPin` 用来控制其中一个方向脚；另一方向脚需要由硬件反相/额外 IO 来保证正反转（否则只能单方向）。

引脚选择建议（否则会出现“只能 0/255”）
- 由于速度是通过 `analogWrite(speedPin, ...)` 实现，`speedPin` 必须选 PWM 引脚。
- `dirPin` 不需要 PWM（普通数字 IO 即可）。
	- UNO 常用 PWM：D3/D5/D6/D9/D10/D11
	- MEGA2560 常用 PWM：D2~D13、D44~D46
	- 若你在 MEGA2560 上启用了本固件的舵机功能：避免使用 D6/D7/D8（Timer4 已被舵机占用，`analogWrite()` 可能异常）。

供电/地线注意事项（避免重启/串口掉线）
- L298N 的电机电源（`+12V`/`VMS`）请用独立电源给，不要用 Arduino 5V 直接带电机。
- Arduino GND 必须与 L298N GND 共地（否则方向/速度会乱跳或完全不动）。

使用示例
- 正转：`M1:PIN:D5:D4:180`（D5=速度 PWM，D4=方向 LOW）
- 反转：`M1:PIN:D5:D4:-180`（val 为负，方向 HIGH；速度 PWM=180）
- 停止：`M1:PIN:D5:D4:0`

目标板 `fqbn` 映射（用于 `arduino-cli`）：

- Arduino UNO: `arduino:avr:uno`
- Arduino MEGA2560: `arduino:avr:mega`
- ESP32 DevKit: `esp32:esp32:esp32`
- ESP32-S3 DevKit: `esp32:esp32:esp32s3`

推荐工具
- `arduino-cli`（推荐）：跨平台，支持编译与上传，可在 Electron 主进程通过 `child_process` 调用。
- 备用：`avrdude`（用于直接写入 AVR HEX），`esptool.py`（ESP 平台的低级写入工具）。

安装/初始化（Windows PowerShell 示例）：

```powershell
# 安装 arduino-cli（建议使用包管理器）
# choco install arduino-cli
# 或者手动下载并加入 PATH

arduino-cli version
arduino-cli core update-index
# 安装 cores（如 ESP32）
arduino-cli core install esp32:esp32
```

使用 `arduino-cli` 构建与上传（示例，假设当前目录为仓库根目录）：

```powershell
# 进入 sketch 目录（包含 firmware_basic.ino）
cd .\firmware\basic\firmware_basic

# 编译（输出到默认 build 目录）
arduino-cli compile --fqbn arduino:avr:uno .

# 或者为指定板型编译并上传（直接上传到 COM3）
arduino-cli upload -p COM3 --fqbn arduino:avr:uno .

# 若希望控制输出目录（可用于生成可复用 HEX 文件）
arduino-cli compile --fqbn arduino:avr:uno --output-dir ..\build\uno .
```

生成的二进制/HEX 位置说明：
- `arduino-cli` 将在 `build` 或默认构建目录下生成针对 `fqbn` 的子目录，内含 `.hex` 或 `.bin`。

备用直接写入命令（当不使用 `arduino-cli` 时）：

- AVR（使用 `avrdude`，Windows 示例）：
```powershell
avrdude -c arduino -p m328p -P COM3 -b 115200 -U flash:w:C:\path\to\firmware_basic.hex:i
```

- ESP32（使用 `esptool.py`）：
```powershell
python -m pip install esptool
esptool.py --chip esp32 --port COM3 write_flash -z 0x1000 C:\path\to\firmware_basic.bin
```

如何在本项目中使用预编译固件（基础版自动上传逻辑）：

- 本项目主进程使用 `firmware/basic` 作为默认 sketch 路径（`sketchPath`），调用 `arduino-cli compile` + `arduino-cli upload`。
- 若你希望直接使用已经编译好的 `.hex` / `.bin`，也可以在 `src/main/firmwareUploader.ts` 中修改为使用 `avrdude`/`esptool.py` 的直接写入命令（示例见上）。

自动上传注意事项
- 上传前必须关闭占用该串口的所有句柄（本 app 已在主进程中关闭串口）。
- 上传后设备通常会重启并短暂断开串口，上传完成后应等待 1–3 秒再尝试重连并做握手（本 app 已实现等待与握手逻辑）。
- 频繁刷写会消耗闪存，请在文档中提示用户避免短时间内重复上传。

自动构建脚本
- 已在 `firmware/basic/build-all.ps1` 提供一个 PowerShell 脚本，用于批量为目标板编译并输出到 `firmware/basic/build/` 目录（请先安装 `arduino-cli` 并安装所需 cores）。

如需我为你生成预编译文件（将 `.hex/.bin` 放入仓库以便自动上传），请告诉我是否需要我为每个目标板创建编译脚本或把编译结果加入仓库（注意：我无法在当前环境执行 `arduino-cli` 编译，需要你在本机运行脚本）。
