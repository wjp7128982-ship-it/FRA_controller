# build-uno.ps1
# 在包含 firmware_uno_test.ino 的目录中运行此脚本以使用 arduino-cli 为 UNO 编译并输出 HEX
# 要求：已安装 arduino-cli 并在 PATH 中

$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
Push-Location $scriptDir

$fqbn = "arduino:avr:uno"
$outdir = Join-Path $scriptDir "build\uno"
if (-not (Test-Path $outdir)) { New-Item -ItemType Directory -Path $outdir | Out-Null }

Write-Host "Compiling sketch for UNO..."
arduino-cli compile --fqbn $fqbn --output-dir $outdir .
if ($LASTEXITCODE -ne 0) {
    Write-Host "Compile failed (exit $LASTEXITCODE)" -ForegroundColor Red
    Pop-Location
    exit $LASTEXITCODE
}

Write-Host "Compile succeeded. Output: $outdir" -ForegroundColor Green
Write-Host "Look for .hex in the build output subfolders. Example:" -ForegroundColor Cyan
Get-ChildItem -Path $outdir -Recurse -Filter *.hex | ForEach-Object { Write-Host $_.FullName }

Pop-Location
