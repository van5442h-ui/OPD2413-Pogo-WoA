# OnePlus-Pad-2-Pro-Keyboard-Driver
Keyboard driver for OnePlus Pad 2 pro running Windows 11 ARM64

### OnePlus Pad 2 Pro Original Keyboard & Touchpad Driver for Windows 11 ARM64

**Bring the original OnePlus magnetic keyboard and touchpad to Windows on ARM.**

[简体中文](#简体中文) · [English](#english)

---

## 简体中文

### 项目介绍

这是一个面向 **OnePlus Pad 2 Pro（OPD2413）** 的 Windows 11 ARM64 社区驱动项目。

项目旨在让一加平板 2 Pro 的原装磁吸键盘及触控板能够在 Windows on ARM 环境下工作，通过设备底部的 Pogo Pin 金属触点进行通信，无需蓝牙配对。

目前已经实现：

- 原装键盘输入及 Fn 组合键
- 亮度、音量、媒体控制等功能键
- 触控板指针移动与单击
- 双指滚动与右键操作
- 三指侧键及中键操作
- 四指左右滑动切换 Windows 虚拟桌面
- 自动创建并切换虚拟桌面（桌面助手）

<sub>Community-developed project · Experimental release</sub>

### 当前版本

| 组件 | 版本 |
|---|---|
| 内核驱动 | R10.1 |
| 驱动版本号 | 0.8.3.1 |
| 桌面助手 | R10.2 |
| 平台 | Windows 11 ARM64 |
| 最低 INF 系统版本 | Build 26100 |
| 实测系统 | Build 28000.1575 |
| 目标设备 | OnePlus Pad 2 Pro (OPD2413) |

### 下载

**推荐通过 GitHub Releases 下载预编译 ARM64 测试包。**

下载后请先阅读 `START-HERE.txt` 和 `INSTALL.md`，按照说明检查兼容性、备份现有驱动并完成安装。

项目提供以下内容：

- ARM64 内核驱动及 INF
- 本地测试签名证书
- 四指虚拟桌面助手
- PowerShell 检查与状态诊断脚本
- 源代码及模拟测试
- 安装、回退与构建文档

### 键盘与触控板功能

| 输入操作 | Windows 对应功能 |
|---|---|
| 搜索键 + 1~9、0、-、= | F1~F12 |
| 顶排功能键 | Esc、亮度、触控板开关、截图、媒体控制、音量等 |
| 单指滑动 | 移动鼠标指针 |
| 单指轻点 / 按下 | 鼠标左键 |
| 双指滑动 | 滚动页面 |
| 双指轻点 / 按下 | 鼠标右键 |
| 三指轻点 | 鼠标侧键 XButton1 |
| 三指机械按下 | 鼠标中键，支持按住、拖动及释放 |
| 四指向左滑动 | 切换下一个虚拟桌面 |
| 四指向右滑动 | 切换上一个虚拟桌面 |

**四指手势说明：**

四指桌面切换由独立的桌面助手实现，需要额外启动 `OPD2413-Desktop.exe`。

助手可以读取本地 Windows 桌面状态，并通过系统快捷键执行桌面切换及创建操作。其他键盘和触控板功能不依赖该助手。

### 兼容性

目前目标设备及环境：

- OnePlus Pad 2 Pro
- 设备代号：erhai
- SoC：Snapdragon 8 Elite（SM8750）
- Windows 11 ARM64
- 已验证的专用 WoA UEFI / ACPI 环境
- 原装 Pogo Pin 磁吸键盘

目前在一台 OPD2413、Windows 11 ARM64 Build 28000.1575 环境中进行了实机验证。

**注意：硬件 ID 相同并不代表不同固件具有相同的板级资源布局。请勿将本驱动用于其他设备或未经验证的固件。**

### 安全警告

本项目目前属于实验性社区开发项目，并非微软官方认证驱动。

**安装前请务必阅读：**

1. 内核驱动使用本地测试签名，未经微软官方认证。
2. 安装需要 Windows 测试签名模式（Test Signing）。
3. 测试模式会放宽整台系统的驱动签名要求。
4. 安装过程涉及本地证书信任。
5. 驱动直接访问主板时钟、GPIO 和串口资源。
6. 不兼容的固件或硬件可能导致蓝屏、系统卡死或无法启动。

请提前备份系统及重要数据，准备可用的恢复环境、恢复介质和备用输入设备。

如果无法接受上述风险，请不要安装。

### 已知限制

- 尚未完成跨设备兼容性验证。
- 本版本组合尚未完成冷启动及睡眠恢复验证。
- 触控板未适配蓝牙工作模式。
- 不提供 Windows 原生精确式触控板设置。
- 四指手势依赖独立桌面助手。
- 部分快速连续手势可能无法被正确识别。

### 项目结构

```text
OPD2413-Pogo-WoA/
├── source/          # 内核驱动源码
├── helper/          # Windows 桌面助手源码
├── dist/            # 预编译 ARM64 发布包
├── build.ps1        # 内核驱动构建脚本
├── build-helper.ps1 # 桌面助手构建脚本
├── tests.ps1        # 模拟测试
├── check.ps1        # 安装前检查
├── status.ps1       # 驱动状态诊断
├── START-HERE.txt   # 快速入门
├── INSTALL.md       # 安装与回退说明
└── BUILD.md         # 构建说明
```

### 反馈与贡献

欢迎 Windows on ARM、OnePlus Pad 2 Pro 及相关驱动开发者参与测试和交流。

提交问题时，请尽量提供：

- 设备型号及固件版本
- Windows 系统版本
- 驱动版本
- 问题复现步骤
- 必要的诊断信息

请勿公开个人信息、私钥或其他敏感日志。

---

## English

### Overview

OPD2413 Pogo WoA is a community-developed Windows 11 ARM64 driver project for the **OnePlus Pad 2 Pro**.

The project aims to bring native support for the original OnePlus magnetic keyboard and touchpad to Windows on ARM, using the device's physical Pogo Pin interface instead of Bluetooth pairing.

### Features

- Original keyboard input and Fn combinations
- Brightness, volume and media control keys
- Touchpad pointer movement and clicking
- Two-finger scrolling and right-click
- Three-finger mouse side button and middle-click
- Four-finger horizontal gestures for Windows virtual desktops
- Automatic virtual desktop creation and switching through a companion application

### Version Information

| Component | Version |
|---|---|
| Kernel driver | R10.1 |
| Driver version | 0.8.3.1 |
| Desktop helper | R10.2 |
| Architecture | ARM64 |
| Operating system | Windows 11 ARM64 |
| Tested build | 28000.1575 |

### Compatibility

Designed specifically for:

- OnePlus Pad 2 Pro (OPD2413)
- Device codename: erhai
- Qualcomm Snapdragon 8 Elite (SM8750)
- Original magnetic Pogo Pin keyboard
- Compatible Windows on ARM firmware

Testing has been performed on one OPD2413 device running Windows 11 ARM64 Build 28000.1575.

Hardware ID matching alone does not guarantee firmware compatibility.

### Installation

Please read `START-HERE.txt` and `INSTALL.md` before installing.

The release package includes the ARM64 driver, local test certificate, desktop helper and diagnostic scripts.

Follow the documented backup, certificate verification, installation and recovery procedures.

### Disclaimer

This is an experimental community project.

The kernel driver uses a locally generated test signature and is not Microsoft-certified.

Installation requires Windows Test Signing mode, which relaxes driver signature enforcement for the entire system.

The driver directly accesses board-level clock, GPIO and UART resources. Incompatible firmware or hardware may cause system instability, BSODs or boot failures.

Always back up your system and prepare recovery media before installation.

**Use at your own risk.**

### Source Code and Contributions

Source code, build scripts, installation instructions and simulated tests are included in this repository.

Contributions, compatibility reports and technical feedback from the Windows on ARM community are welcome.

---

## Acknowledgements

This project builds upon publicly available research and implementations from the OnePlus and Windows on ARM communities.

Related references:

- [OnePlusOSS – SM8750 Kernel Modules](https://github.com/OnePlusOSS/android_kernel_modules_and_devicetree_oneplus_sm8750)
- [yzddmr6 – Linux SM8750](https://github.com/yzddmr6/linux-sm8750)
- [yzddmr6 – OnePlus Pad 2 Pro macOS / WoA research](https://github.com/yzddmr6/onepluspad-2pro-macos)

Original projects retain their respective licenses and attribution.

**This repository currently does not specify an additional open-source license.**

---

<sub>OPD2413 Pogo WoA · Community Experimental Project · Windows on ARM64</sub>
