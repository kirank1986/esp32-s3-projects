# ESP32-S3 Demo ECG & Vital Signs Web Server

A **simulated** vital-signs monitor dashboard served by the ESP32-S3 DevKit over Wi-Fi.
No ECG sensor is connected — the firmware synthesizes a Lead-II P-QRS-T waveform at 125 Hz
and generates demo values for heart rate, SpO2, respiration, temperature, and blood pressure.
**For UI demonstration only — not a medical device.**

## Open
`http://192.168.1.152/` (or the IP printed on COM4 serial at 115200 baud)

## What it shows
- Scrolling live ECG canvas (4-second window, ECG-style grid, green glow trace)
- Vital cards: Heart Rate (bpm), SpO2 (%), Respiration (rpm), Temperature (°C), Blood Pressure (sys/dia mmHg)
- Demo HR target slider (45–160 bpm) that changes the synthesized beat rate
- Onboard RGB LED flashes green on every simulated R-wave

## API endpoints
- `/` — dashboard HTML (`include/page_html.h`, served from PROGMEM)
- `/api/vitals` — JSON: `hr`, `spo2`, `rr`, `temp`, `bp_sys`, `bp_dia`, `hr_target`, `seq`, `uptime_ms`
- `/api/ecg?after=<seq>` — JSON: incremental ECG samples in microvolts (`rate`, `seq`, `samples[]`)
- `/api/hr?bpm=45..160` — set the simulated heart rate (303 redirect to `/`)

## Build & upload
```
pio run -t upload --upload-port COM4
pio device monitor -p COM4 -b 115200
```

Credentials live in `include/wifi_credentials.h` (shared with the other saved projects).
