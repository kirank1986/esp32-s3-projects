# Flash XiaoZhi AI v2.6.1 (bread-compact-wifi) merged image to ESP32-S3
$ErrorActionPreference = 'Stop'
$Proj = Split-Path -Parent $PSScriptRoot
$Bin  = Join-Path $Proj 'release\extracted\merged-binary.bin'
$Port = if ($env:ESP_PORT) { $env:ESP_PORT } else { 'COM5' }

if (-not (Test-Path $Bin)) { throw "Missing $Bin" }
python -m esptool --port $Port --baud 460800 write-flash 0x0 $Bin
if ($LASTEXITCODE -ne 0) {
  Write-Warning @'
Could not enter download mode. Hold the BOOT (GPIO0) button while pressing RESET (EN),
then release RESET first and BOOT second, and re-run this script.
'@
  exit $LASTEXITCODE
}
