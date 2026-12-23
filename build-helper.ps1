param([string]$Zig = 'zig.exe', [string]$StageDir = $PSScriptRoot)
$ErrorActionPreference = 'Stop'
$dir = Join-Path $StageDir 'build'
New-Item -ItemType Directory -Path $dir -Force | Out-Null
$exe = Join-Path $dir 'unsigned-desktop.exe'
& $Zig cc -target aarch64-windows-gnu -Wall -Wextra -Werror -O2 '-Wl,/subsystem:windows' "$StageDir\helper\Desktop.c" -o $exe -luser32 -ladvapi32
if ($LASTEXITCODE) { throw 'Helper compile failed' }
$t = Start-Process -FilePath $exe -ArgumentList '--test' -PassThru -Wait -WindowStyle Hidden
if ($t.ExitCode) { throw 'Desktop self-test failed' }
Get-FileHash $exe
