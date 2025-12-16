# FRA Controller (Electron)

凡恩机器人控制中心(FRA Controller) 是一个用于 Arduino/ESP32 控制与调试的桌面应用（Electron + React），提供串口监视、IO 读写、舵机/电机控制，以及 智能助手FRA-AI-BOT 辅助（接口模式 + 网页模式）。

它面向“边接线边调试”的高频工作流：把固件上传、串口握手、IO 读写与执行器控制及AI问答整合到一个统一界面里，让你不用在多个工具/脚本之间来回切换。

设计语言与外观特点

- 现代化无边框窗口 + 玻璃拟态（Glass）布局风格，信息密度高但层级清晰
- 模块化侧边栏导航（IO / 电机 / 舵机 / 串口 / AI），专注单任务时不被干扰
- 对关键状态做“可视化反馈”（连接流程、启用状态、错误提示），降低误操作

功能实现亮点

- 连接闭环做成自动流程：连接前自动上传固件，完成 READY/PING 握手后才进入 CONNECTED
- 电机/舵机/IO 的指令与回包协议对齐，尽量做到“所见即所得”的闭环显示
- FRA-AI助手支持两条路径：OpenAI-compatible 接口（可替换不同服务API接口）与网页内嵌（便于快速切换，目前仅支持deepseek，豆包）

价值体现

- 降低上手成本：把常见控制与诊断能力集中在一个 App 里
- 提升稳定性：统一的连接/握手与断开处理，减少“串口已开但设备未就绪”的灰区
- 更安全的 Key 管理：API Key 使用系统安全存储加密落盘，不依赖 LocalStorage 明文

对机器人普及与编程学习的帮助与影响

- 教学更标准化：把“上传固件、串口监视、IO/舵机/电机控制”固化成统一操作路径，减少不同老师/不同电脑环境带来的差异
- 提升课堂效率：连接闭环与可视化状态反馈降低排障时间，让课堂更聚焦在概念与编程思路，而不是工具配置
- 降低运维成本：统一协议与工具后，助教/老师更容易复现问题、形成可复用的排错 SOP（例如：先看 READY/PING、再看回包）
- 强化项目化教学：学生能在同一界面完成“感知→决策→执行→反馈”的闭环实验，更适合做分层任务与作品展示



## 功能概览

- 串口连接闭环：连接前自动上传固件 → 等待重启 → 打开串口 → 等待 `READY` → `PING` 握手 → `CONNECTED`
- IO Control：真实读取回包（如 `Dxx:` / `Axx:`）并更新显示与曲线
- Motor Driver：
  - MEGA2560 固定映射 M1..M4
  - 引脚配置模式：`速度引脚(PWM) + 方向引脚(IO)`，支持负数表示反转
  - 每电机“启用”门禁、断开自动全停、滑条节流下发
  - 选择 UNO 时上方主驱动区禁用（灰化+拦截）
- Servo Driver：MEGA2560 采用 Timer4 50Hz 输出，避开 Timer5 与 PWM 冲突
- AI：
  - `接口`：OpenAI-compatible（Base URL + 模型ID + API Key）
  - `网页`：内嵌 DeepSeek / 豆包网页

## 开发与运行

1) 安装依赖（npm 不稳定时推荐 cnpm）

```powershell
cnpm install --registry=https://registry.npmmirror.com
```

2) 启动

```powershell
cnpm start
```

3) 类型检查

```powershell
cnpm run -s typecheck
```

## AI 设置说明

在 AI 模块右上角点击“AI 设置”，仅需 3 个参数：

- Base URL：服务根地址（应用会自动拼接 `/chat/completions`）
  - DeepSeek：`https://api.deepseek.com`
  - OpenAI：`https://api.openai.com/v1`
- 模型ID：例如 `deepseek-chat` / `gpt-4o-mini` 等,详情见推荐的API聚合。
- API聚合网站：智谱AI：https://bigmodel.cn/，魔搭：https://modelscope.cn/
- API Key：经过慎重选择，仅保存在本机系统安全存储中（加密落盘），不会上传，此方法不以任何人意志转移和更改。

## 固件

基础固件位于：`firmware/basic/firmware_basic`。

协议与说明参考：`firmware/basic/README.md`。

## 已知限制

- MEGA2560：舵机采用 Timer4 输出以避免与 Timer5 PWM 冲突；Timer4 相关 PWM（如 6/7/8）可能受影响（取决于接线与使用方式）。
- 第三方网页：目标站点可能会登录/验证码或限制被嵌入（CSP/X-Frame-Options），网页模式是否可用取决于站点策略，受限则舍弃。

## 打包发布

```powershell
cnpm run make
```

生成的安装包/产物通常位于 `out/`。

## 版本记录

- 参见 [CHANGELOG.md](CHANGELOG.md)
