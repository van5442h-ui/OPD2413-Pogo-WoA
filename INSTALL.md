# 安装、检查与回退

请先读完本文。以下命令供熟悉 WoA 恢复的测试者逐段执行。使用已完整解压的 ARM64 发布包。仓库中的源码包请先解开 dist 中的 ZIP。

## 1. 先确认是否适用

- 仅限一加平板 2 Pro（OPD2413、erhai、SM8750）、原装触点键盘、已知兼容的 WoA UEFI/ACPI、Windows 11 ARM64 Build 26100 或以上。**不能仅凭设备名称或硬件 ID 推断板级资源相同。** 固件或板级资源布局不明请停止。
- 先备份系统和重要资料，备好可启动恢复环境、磁盘恢复密钥和备用输入设备，连接电源。保存工作，吸上键盘并展开。
- 此包使用本地测试证书，内核驱动未获微软认证。测试模式会放宽整个系统的驱动签名要求。安装证书会使本机信任该签名者。本包不会修改启动配置、安全启动或磁盘加密。不了解风险、没有恢复手段或不打算使用测试模式的用户请停止。
- 在解压前，用 `Get-FileHash -Algorithm SHA256 -LiteralPath '下载的文件路径'` 与发布者另行提供的 ZIP 校验值比对。只比对 ZIP 内自带的清单无法证明来源。

## 2. 检查本机，备份旧驱动

打开管理员 Windows PowerShell，进入解压后包含 START-HERE.txt 的文件夹。先审阅脚本。若脚本因安全策略无法执行，请停止，不要关闭系统安全功能。

```powershell
.\check.ps1
bcdedit.exe /enum '{current}'
```

检查脚本报错、没有唯一的 `ACPI\ERKB8750\0`，或当前已启动的系统未启用 `testsigning Yes`，请停止。脚本不判断固件布局、当前启动策略或生产签名资格。若已经运行 0.8.3.1，请先查看第 4 节，通常无需重装。

```powershell
$id = 'ACPI\ERKB8750\0'
$old = (Get-PnpDeviceProperty -InstanceId $id -KeyName DEVPKEY_Device_DriverInfPath -ErrorAction Stop).Data
$old
pnputil.exe /enum-devices /instanceid $id /drivers
```

记下原提供商、版本和 INF 名称。如果有第三方驱动，请先导出。下列示例会建立一个新备份目录。将备份再复制到外部介质。若当前无驱动或使用系统内置驱动，先确认已有完整可恢复的系统备份和原始驱动来源。

```powershell
if ($old -notmatch '^oem[0-9]+\.inf$') { throw 'No third-party INF to export' }
$backup = Join-Path $env:USERPROFILE ('Pogo-backup-' + (Get-Date -Format yyyyMMdd-HHmmss))
New-Item -ItemType Directory -Path $backup -ErrorAction Stop
pnputil.exe /export-driver $old $backup
if ($LASTEXITCODE -ne 0) { throw 'Backup failed' }
$backup
```

## 3. 核验证书，按需信任并安装

CER 是公钥证书，未包含私钥。证书文件 SHA-256 为 `C1E32CC7537A03E65E0C7A561E1BCA8B74BE0B2F055F0D7FE606F1D494707857`。签名未加时间戳，证书有效期以本机解析结果为准。若系统时间正确但证书尚未生效或已经过期，请停止。

```powershell
$cer = '.\driver\R10.1-local.cer'
$fp = '8D0E65BAB6D609BEF3FB3D6C60A7391EBAA206A5'
if ((Get-FileHash $cer -Algorithm SHA256).Hash -ne 'C1E32CC7537A03E65E0C7A561E1BCA8B74BE0B2F055F0D7FE606F1D494707857') { throw 'Bad certificate' }
$cert = Get-PfxCertificate -FilePath $cer
$cert | Format-List Subject,Thumbprint,NotBefore,NotAfter
if ($cert.Thumbprint -ne $fp -or (Get-Date) -lt $cert.NotBefore -or (Get-Date) -gt $cert.NotAfter) { throw 'Check certificate and date' }
foreach ($store in 'Root','TrustedPublisher') {
    "$store already present = $(Test-Path "Cert:\LocalMachine\$store\$fp")"
}
```

记下哪些存储区原本有此证书。**仅在已核对来源并接受整机信任风险时**，在同一窗口执行以下操作。任何一步报错都停止，按第 6 节恢复。

```powershell
foreach ($store in 'Root','TrustedPublisher') {
    if (-not (Test-Path "Cert:\LocalMachine\$store\$fp")) {
        Import-Certificate -FilePath $cer -CertStoreLocation "Cert:\LocalMachine\$store" -ErrorAction Stop
    }
}
foreach ($file in '.\driver\opdR8Keys.sys','.\driver\opdr8keys.cat') {
    $sig = Get-AuthenticodeSignature -FilePath $file
    if ($sig.Status -ne 'Valid' -or $sig.SignerCertificate.Thumbprint -ne $fp) { throw "Signature check failed for $file" }
}
pnputil.exe /add-driver .\driver\opdR8Keys.inf /install
```

记录输出的已发布 INF 名称，格式为 `oem数字.inf`。命令可能只将包加入驱动存储。若系统保留了其他更高排名的驱动，请停止并核对版本，勿强制删除其他包。仅在系统明确要求且已有恢复手段时再手动重启。

## 4. 验收

```powershell
.\check.ps1
.\status.ps1 | Select-Object service,frames,heart,key,pad,vhfErrors
Start-Sleep -Seconds 5
.\status.ps1 | Select-Object service,frames,heart,key,pad,vhfErrors
```

确认设备状态 OK，驱动版本 0.8.3.1，服务 OpdR8Keys。保持吸附，按 Shift 和滑动触控板后观察 frames、heart 以及 key、pad 是否增长。单次非零读数可能来自上一次运行。再在记事本试打字和轻点。触控板无响应可按一次麦克风右边的触控板开关键。若设备报错、心跳持续不动或系统异常，停止测试并回退。

## 5. 可选四指助手

退出管理员窗口。通过资源管理器将 `helper\OPD2413-Desktop.exe` 复制到自己的固定目录，使用普通用户身份运行。它没有主窗口，只有四指桌面手势依赖它。要随登录启动，可以在 Win+R 输入 `shell:startup`，将指向该程序的快捷方式放进去。已有旧助手的用户先退出旧进程并核对原登录项，避免重复启动。若切换时壁纸或任务栏异常，先停用助手，观察系统是否恢复。

## 6. 回退与清理

1. 删除自己创建的助手快捷方式，从任务管理器结束对应路径的 OPD2413-Desktop.exe，再删除该副本。
2. 优先在设备管理器找到这把键盘的 OPD2413 R10.1 设备，在驱动程序页使用「回退驱动程序」。若按钮不可用，用「更新驱动程序 → 浏览我的电脑 → 让我从列表中选取」选择原驱动，必要时从备份的 INF 安装。确认原版本恢复。
3. 若需要清理新增驱动包，在管理员 PowerShell 运行 `pnputil.exe /enum-drivers /class HIDClass`。核对安装时记录的发布名、原文件名 opdR8Keys.inf、提供商 OPD2413 R10.1 local build 和版本 0.8.3.1 全部相符。仅对本次新增且不再使用的包执行 `pnputil.exe /delete-driver oemNN.inf`，将 NN 换为刚核对的编号。不要使用 /force。没有旧驱动且确需移除此设备正在使用的本版驱动时，先接好备用输入设备，再对已核对的包使用 `pnputil.exe /delete-driver oemNN.inf /uninstall`。
4. 确认不再使用此签名的驱动或程序后，仅从本次新增信任的存储区中移除该证书。用 `certlm.msc` 打开本地计算机的「受信任的发布者」及「受信任的根证书颁发机构」，逐一核对指纹 `8D0E65BAB6D609BEF3FB3D6C60A7391EBAA206A5`。原本已有的信任请保留。
5. 无法进入 Windows 时，使用事先准备的恢复介质还原系统。不要盲删系统文件或更改其他 WoA 驱动的启动设置。

参考 [微软测试签名说明](https://learn.microsoft.com/windows-hardware/drivers/install/the-testsigning-boot-configuration-option) · [测试证书信任](https://learn.microsoft.com/windows-hardware/drivers/install/installing-a-test-certificate-on-a-test-computer) · [PnPUtil 参数](https://learn.microsoft.com/windows-hardware/drivers/devtest/pnputil-command-syntax)。
