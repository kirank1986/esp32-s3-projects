# ESP32-S3 DevKit — RGB LED Web Server

PlatformIO (Arduino framework) project for an ESP32-S3 DevKit (ESP32-S3 QFN56 rev v0.2,
16 MB quad flash, 8 MB OPI PSRAM, native USB Serial/JTAG).

## Behavior
- Connects to the configured 2.4 GHz Wi-Fi network and prints the server URL over USB serial.
- Serves a dark-themed HTML page at `http://<IP>/` displaying `Photo.jpg`
  (`include/photo_image.h`, 487x513 JPEG embedded in flash) and 9 color buttons:
  white, red, green, blue, yellow, cyan, magenta, orange, off.
- Onboard addressable RGB LED (WS2812/SK6812) lights white when the server is ready.
- Endpoints:
  - `/` — HTML control page with photo
  - `/photo.jpg` — embedded JPEG served from PROGMEM
  - To use a different photo: regenerate `include/photo_image.h` from the JPEG bytes and
    rebuild/upload.
  - `/color?c=red` — named preset (or `off`)
  - `/color?r=20&g=180&b=255` — custom RGB (0–255 per channel)
  - `/led/toggle` — toggle last color / off (303 redirect to `/`)
  - `/status` — JSON with color, RGB, IP, RSSI, uptime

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
