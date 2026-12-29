# XiaoZhi AI Voice — ESP32-S3 (`bread-compact-wifi`)

Prebuilt official **XiaoZhi AI (小智 AI)** real-time voice assistant firmware v2.6.1 for **ESP32-S3-DevKitC-1 (N16R8: 16 MB Flash, 8 MB PSRAM)** with the standard breadboard audio + OLED wiring.

Upstream: [78/xiaozhi-esp32](https://github.com/78/xiaozhi-esp32) → release **v2.6.1** (2026-12-24), built with **ESP-IDF 6.1.0** (source `275a70764fb24fb7c9bd0e2aee5112d51a313902`).

## Contents
- `release/v2.6.1_bread-compact-wifi.zip` — official release package
- `release/extracted/merged-binary.bin` — complete flash image (8,949,709 B), flash at `0x0`
- `scripts/flash.ps1` — one-command reflash to COM5

## Hardware wiring (from upstream `main/boards/bread-compact-wifi/config.h`)
| Module | Pin | ESP32-S3 GPIO |
|---|---|---|
| **INMP441** I2S mic | WS / SCK / SD | **4 / 5 / 6** |
| INMP441 | L/R | GND (left channel) |
| INMP441 | VDD / GND | 3V3 / GND |
| **MAX98357A** I2S amp | DIN / BCLK / LRC | **7 / 15 / 16** |
| MAX98357A | VIN / GND | 5V / GND |
| Speaker | SPK+ / SPK− | 8Ω 3W passive speaker (not GND) |
| **SSD1306 OLED 128×32** | SDA / SCL | **41 / 42** (I2C, 3V3) |
| Boot / talk button | BOOT | **GPIO0** |
| Touch button / volume | — | GPIO47 / GPIO40, GPIO39 |
| Onboard RGB LED | — | GPIO48 |
| Optional MCP lamp test | — | GPIO18 |

> Audio config: Simplex I2S, mic input **16 kHz**, speaker output **24 kHz**, Opus 60 ms frames, AFE wake word + VAD/AEC (PSRAM required).

## Flash
```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/flash.ps1
```
Equivalent CLI:
```powershell
python -m esptool --port COM5 --baud 460800 write_flash 0x0 release\extracted\merged-binary.bin
```

## First-run provisioning
1. Power on; the OLED shows the XiaoZhi splash / QR code and a startup chime confirms the amp is wired correctly.
2. Connect to the `XiaoZhi` Wi-Fi AP (or use the Bluetooth provisioning flow in the XiaoZhi app) and enter your 2.4 GHz Wi-Fi credentials.
3. Bind the device in the XiaoZhi app / console to obtain an MQTT endpoint; hold **BOOT** to start a conversation (or use the configured wake word).
4. If LED color alone seems wrong, check the OLED and boot log — RGB LED pin/order varies between DevKitC revisions.

## Restore previous firmware
The filtered ECG demo is preserved in `../Saved Projects/06-ecg-demo` and `../ECG Demo`. Re-flash it with PlatformIO if you want to switch back:
```powershell
pio run -d "..\ECG Demo" -t upload --upload-port COM5
```

## Notes
- If your OLED is **128×64**, download `v2.6.1_bread-compact-wifi-128x64.zip` instead (same wiring, different display height).
- If your audio uses an ES8311/ES8388 codec board instead of INMP441 + MAX98357A, pick the matching board variant from the v2.6.1 release assets.
- This replaces whatever firmware was previously on the board (ECG demo). The ECG source and saved project are untouched.
