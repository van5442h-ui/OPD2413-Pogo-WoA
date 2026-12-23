param(
    [string]$Zig = "zig.exe",
    [string]$Kit = "${env:ProgramFiles(x86)}\Windows Kits\10",
    [string]$StageDir = $PSScriptRoot
)
$ErrorActionPreference = 'Stop'
$zig = (Get-Command $Zig -CommandType Application | Select-Object -First 1).Source
$kit = (Resolve-Path -LiteralPath $Kit).Path
$include=Join-Path (Split-Path -Parent $zig) 'lib\include'
$i="$kit\Include\10.0.28000.0"
$kl="$kit\Lib\10.0.28000.0\km\ARM64"
$wl="$kit\Lib\wdf\kmdf\ARM64\1.33"
$build=Join-Path $StageDir 'build'
if(-not (Test-Path -LiteralPath $build)){New-Item -ItemType Directory -Path $build | Out-Null}
$src=Join-Path $StageDir 'source\device.c'
$obj=Join-Path $build 'opdR8Keys.obj'
$out=Join-Path $build 'opdR8Keys.sys'
$map=Join-Path $build 'opdR8Keys.map'
foreach($p in $obj,$out,$map){if(Test-Path -LiteralPath $p){throw "output already exists: $p"}}
$cflags=@('-target','aarch64-windows-msvc','-std=c11','-O2','-ffreestanding','-fno-builtin','-fms-extensions','-fms-compatibility','-fms-compatibility-version=19.40','-fno-strict-aliasing','-D_ARM64_','-DARM64','-D_KERNEL_MODE','-D_WIN64','-DWINVER=0x0A00','-D_WIN32_WINNT=0x0A00','-DNTDDI_VERSION=0x0A00000C','-DKMDF_VERSION_MAJOR=1','-DKMDF_VERSION_MINOR=33','-DKMDF_MINIMUM_VERSION_REQUIRED=33','-isystem',"$i\km",'-isystem',"$i\shared",'-isystem',"$kit\Include\wdf\kmdf\1.33",'-isystem',"$i\km\crt",'-ferror-limit=5','-nostdinc','-nostdlib','-isystem',$include,'-Wall','-Wextra','-Werror')
& $zig cc @cflags -c $src -o $obj
if($LASTEXITCODE -ne 0){throw 'compile failed'}
$lf=@('/nologo','/driver','/kernel','/machine:arm64','/subsystem:native,10.00','/entry:FxDriverEntry','/nodefaultlib','/dynamicbase','/nxcompat','/integritycheck','/opt:ref','/opt:icf','/release','/Brepro','/tsaware:no',"/libpath:$wl","/libpath:$kl",'WdfDriverEntry.lib','WdfLdr.lib','ntoskrnl.lib','hal.lib','wmilib.lib','bufferoverflowfastfailk.lib','vhfkm.lib','libcntpr.lib')
& $zig lld-link @lf $obj "/out:$out" "/map:$map"
if($LASTEXITCODE -ne 0){throw 'link failed'}
Get-FileHash -Algorithm SHA256 -LiteralPath $obj,$out | Format-Table Hash,Path -AutoSize
Get-Item -LiteralPath $out | Select-Object Length,FullName

