param([string]$Zig = 'zig.exe', [string]$StageDir = $PSScriptRoot)
$ErrorActionPreference = 'Stop'
$dir = Join-Path $StageDir 'build\tests'
New-Item -ItemType Directory -Path $dir -Force | Out-Null
foreach ($name in 'tests','board_test','r8test','r10test') {
    $exe = Join-Path $dir "$name.exe"
    & $Zig cc -O2 -fsanitize-trap=all -fsanitize=undefined "$StageDir\source\$name.c" -o $exe
    if ($LASTEXITCODE) { throw "Compile failed for $name" }
    & $exe
    if ($LASTEXITCODE) { throw "Tests failed for $name" }
}
