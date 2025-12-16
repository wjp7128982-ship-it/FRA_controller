# Changelog

## v1.0.0 (2025-12-15)

- 连接闭环：连接前自动上传固件，等待重启后打开串口并完成 `READY`/`PING` 握手，最终进入 `CONNECTED`
- 串口事件：优化断开/重连流程，避免状态重复触发导致 UI 抖动
- IO Control：移除随机值，改为解析固件真实回包（`Dxx:` / `Axx:`）驱动显示与曲线
- Motor Driver：
  - MEGA2560 固定映射 M1..M4
  - 引脚配置模式升级为“速度引脚(PWM) + 方向引脚(IO)”，并支持负数表示反转
  - 加入每电机启用门禁、断开自动全停、滑条节流实时下发
  - 选择 UNO 时主驱动区禁用（灰化+拦截交互）
- Servo Driver：MEGA2560 舵机改用 Timer4 ISR 50Hz 输出，解决与 Timer5 PWM 冲突导致的 0/255 问题
- UI/体验：若干布局压缩与滚动优化；TopBar 标题追加版本标识
- AI：
  - 接口模式改为 OpenAI-compatible（Base URL + 模型ID + API Key），Key 使用系统安全存储（加密落盘）
  - 网页模式内嵌 DeepSeek / 豆包（便于在接口模型不理想时切换）
