# PowerShell 脚本：为目标板批量编译固件（使用 arduino-cli）
# 运行前请确保已安装 arduino-cli 并已安装所需 cores（例如 esp32:esp32）

$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$sketch = Join-Path $root "firmware_basic.ino"
$outDir = Join-Path $root "build"

$targets = @{
    "UNO" = @{ fqbn = "arduino:avr:uno"; out = "uno" }
    "MEGA2560" = @{ fqbn = "arduino:avr:mega"; out = "mega2560" }
    "ESP32" = @{ fqbn = "esp32:esp32:esp32"; out = "esp32" }
    "ESP32S3" = @{ fqbn = "esp32:esp32:esp32s3"; out = "esp32s3" }
}

foreach ($k in $targets.Keys) {
    $t = $targets[$k]
    $dest = Join-Path $outDir $t.out
    if (-not (Test-Path $dest)) { New-Item -ItemType Directory -Path $dest | Out-Null }
    Write-Host "Compiling for $k (fqbn=$($t.fqbn))..."
    $args = @("compile", "--fqbn", $t.fqbn, "--output-dir", $dest, $root)
    $p = Start-Process -FilePath "arduino-cli" -ArgumentList $args -NoNewWindow -PassThru -Wait -WindowStyle Hidden
n    if ($p.ExitCode -ne 0) {
        Write-Host "Compile failed for $k (exit $($p.ExitCode))" -ForegroundColor Red
    } else {
        Write-Host "Compiled $k -> $dest" -ForegroundColor Green
    }
}

Write-Host "All done. Check $outDir for outputs." -ForegroundColor Cyan
