# ESP32-S3 DevKit — White LED Blink + Wi-Fi

PlatformIO (Arduino framework) project for an ESP32-S3 DevKit (ESP32-S3 QFN56 rev v0.2,
16 MB quad flash, 8 MB OPI PSRAM, native USB Serial/JTAG).

## Behavior
- Onboard addressable RGB LED (WS2812/SK6812) blinks **white every 100 ms**.
- Connects to the configured 2.4 GHz Wi-Fi network and prints IP/gateway/RSSI/MAC over USB serial.
- Automatically retries Wi-Fi every 10 s; prints disconnect reason codes and a network scan on failure.

## Files
- `platformio.ini` — board, 16 MB flash / OPI PSRAM, USB CDC on boot, COM4 upload/monitor
- `src/main.cpp` — sketch
- `include/wifi_credentials.h` — local Wi-Fi SSID and password (keep out of version control)

## Commands (run in a fresh terminal)
```
pio run -t upload --upload-port COM4
pio device monitor -p COM4 -b 115200
```

If your DevKit is revision v1.1 (RGB LED on GPIO38 instead of GPIO48), add
`-DPIN_RGB_LED=38` under `build_flags` in `platformio.ini`.
