# Flash XiaoZhi AI v2.6.1 (bread-compact-wifi) merged image to ESP32-S3
# Usage:
#   .\scripts\flash.ps1              -> try auto download-mode reset
#   .\scripts\flash.ps1 -ManualBoot  -> hold BOOT, tap RESET, release BOOT first, then run this
param([switch]$ManualBoot)

$ErrorActionPreference = 'Stop'
$Proj = Split-Path -Parent $PSScriptRoot
$Bin  = Join-Path $Proj 'release\extracted\merged-binary.bin'
$Port = if ($env:ESP_PORT) { $env:ESP_PORT } else { 'COM5' }

if (-not (Test-Path $Bin)) { throw "Missing $Bin" }
$env:PATH = "$env:USERPROFILE\.cargo\bin;$env:PATH"

if ($ManualBoot) {
  Write-Host "Flashing $Bin to $Port (board already in ROM bootloader)..."
  espflash write-bin --port $Port --chip esp32s3 --baud 460800 --before no-reset 0x0 $Bin
} else {
  espflash write-bin --port $Port --chip esp32s3 --baud 460800 --before default-reset 0x0 $Bin
  if ($LASTEXITCODE -ne 0) {
    Write-Warning @'
Auto-reset failed (CP210x DTR/RTS not wired to EN/IO0 on this board).
Do this:
  1. Hold BOOT (GPIO0)
  2. Tap RESET (EN) and release it
  3. Release BOOT
  4. Run: powershell -NoProfile -ExecutionPolicy Bypass -File scripts/flash.ps1 -ManualBoot
'@
  }
}
exit $LASTEXITCODE
