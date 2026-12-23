# 构建与验证

在 Windows 中使用 PowerShell，从项目根目录操作。原始构建使用 Zig 0.14.1 的 zig cc 与 lld-link、Windows SDK 和 WDK ARM64。未随项目分发工具链。

1. 安装 [Zig 0.14.1](https://ziglang.org/download/) 并将 zig.exe 所在目录加入 PATH，保留其 lib 子目录。
2. 准备 [Windows SDK C++](https://www.nuget.org/packages/Microsoft.Windows.SDK.CPP/10.0.28000.1839) 与 [WDK ARM64](https://www.nuget.org/packages/Microsoft.Windows.WDK.ARM64/10.0.28000.1839) 10.0.28000.1839。将两个包内的 c 目录合并到同一个 Kits 根目录。也可以使用已有同版本 Kits 安装。检查 Include 和 Lib 下存在 10.0.28000.0、WDF 下有 KMDF 1.33 的 ARM64 库。
3. 审阅脚本后，在允许执行本地脚本的开发环境运行下列命令。请把示例路径改为自己的 Kits 根目录。三个脚本均支持 `-Zig` 指定 zig.exe 的完整路径。

```powershell
.\tests.ps1
.\build.ps1 -Kit 'D:\Kits'
.\build-helper.ps1
```

- `tests.ps1` 在本机编译并运行四组用户态模拟测试，覆盖噪声、CRC、触点、时钟启动/恢复、Fn 与媒体键、轻点、按住、滑动和取消。测试不直接访问板载硬件。
- `build.ps1` 输出 `build\opdR8Keys.sys`、OBJ 和 MAP。脚本拒绝覆盖这三项，重复构建请先移走旧产物。原始未签名 SYS 的 SHA-256 为 `888767724B66A846509326A5F1765AFD8113B5616BDE0D5FDAE364E28B8923D4`。
- `build-helper.ps1` 输出 ARM64 GUI 程序 `build\unsigned-desktop.exe` 并运行 `--test`。自测退出码 0 表示通过。调试目录和时间戳可能造成重编译哈希差异。分发时使用文件名 `OPD2413-Desktop.exe`。
- 这三个脚本均不安装、签名或加载驱动。发布用 SYS 已添加嵌入签名，和未签名 SYS 的哈希不同。修改任何驱动包文件后都应自行生成新目录文件并完成签名。公开的 CER 只能验证签名。请参考 [Microsoft 驱动签名指南](https://learn.microsoft.com/windows-hardware/drivers/install/driver-signing)。

## 实现与参考

驱动由 OPD2413 WoA 适配过程中的多轮本地开发与实机验证形成，DSH 参与早期串口与输入适配。保留服务名 OpdR8Keys 以兼容先前安装。R9 增加开机时钟初始化，R10 引入三指和四指操作，R10.1 区分三指轻点与机械按下，R10.2 更新桌面助手。

- [OnePlusOSS 的 SM8750 键盘实现](https://github.com/OnePlusOSS/android_kernel_modules_and_devicetree_oneplus_sm8750/blob/cc463675855afb8702a263f415330a240f5cd919/vendor/oplus/kernel/device_info/pogo_keyboard/keyboard.c)
- [Linux 上的 OnePlus Pogo 键盘实现](https://github.com/yzddmr6/linux-sm8750/blob/e87020348141086978e542fcd9661fbf4359e82a/drivers/input/keyboard/oneplus-pogo-keyboard.c)
- [erhai 板级串口参考](https://github.com/yzddmr6/onepluspad-2pro-macos/blob/f28ed30f854dd3304d0c65c71bffe3bf76ce8f70/drivers/board/erhai/keyboard/KeyboardUart.cpp)

参考项目各自保留原有许可和署名。此仓库未指定额外的开源许可证。
