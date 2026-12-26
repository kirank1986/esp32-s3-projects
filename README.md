# ESP32-S3 DevKit Projects

Collection of PlatformIO (Arduino framework) projects for the ESP32-S3 DevKit
(QFN56 rev v0.2, 16 MB quad flash, 8 MB OPI PSRAM, native USB Serial/JTAG on COM4).

| # | Project | Description |
|---|---------|-------------|
| 1 | `01-blink-white-wifi` | White RGB blink (100 ms) + Wi-Fi connect/retry/scan |
| 2 | `02-webserver-led-toggle` | First web server: LED on/off toggle, `/status` JSON |
| 3 | `03-webserver-multicolor` | 8 color presets + custom RGB, `/status` JSON |
| 4 | `04-webserver-sample-image` | Multi-color + built-in 240x120 PNG badge at `/image.png` |
| 5 | `05-webserver-photo` | Multi-color + embedded `Photo.jpg` at `/photo.jpg` |
| 6 | `06-ecg-demo` | Simulated ECG waveform + vital signs dashboard |

Each folder is a standalone PlatformIO project. Build and upload any of them with:

```
cd <project-folder>
pio run -t upload --upload-port COM4
pio device monitor -p COM4 -b 115200
```

Note: `include/wifi_credentials.h` in each project contains Wi-Fi credentials
(committed at the owner's request). The ECG demo uses **synthetic** data only and
is not a medical device.
