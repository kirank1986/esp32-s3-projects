# ESP32-S3 Demo ECG & Vital Signs Web Server

A **simulated** vital-signs monitor dashboard served by the ESP32-S3 DevKit over Wi-Fi.
No ECG sensor is connected — the firmware synthesizes a physiologically-shaped Lead-II
P-QRS-T-U waveform at **250 Hz** and passes it through a real-time DSP filter chain.

**For UI demonstration only — not a medical device.**

## Signal chain (firmware)
Synthetic clean ECG + injected noise → **Median-3** (impulse rejection) →
**High-pass 0.4 Hz** (baseline wander removal) → **Notch 50 Hz** (mains hum) →
**Low-pass 38 Hz Butterworth** (EMG/noise suppression)

Injected noise sources (before filtering): baseline wander (0.07/0.22 Hz),
50 Hz mains hum, white EMG noise, and rare impulse spikes.
Noise level is selectable in the dashboard: None / Low / High / Extreme.
Toggle **"Show raw (unfiltered)"** to compare raw vs filtered — the page also
shows live "Noise rejected: ~230 µV RMS".

Morphology: asymmetric P/Q/R/S/T/U waves, ±4% beat-to-beat R amplitude variation,
respiratory sinus arrhythmia + jitter (no phase jumps when HR changes).

## Open
`http://192.168.1.152/` (or the IP printed on COM4 serial at 115200 baud)

## What it shows
- Scrolling live ECG canvas (4 s window, 25 mm/s, 10 mm/mV, 1mm/5mm ECG grid, 1 mV calibration pulse)
- Filter chips (Median-3 / HPF 0.4 Hz / Notch 50 Hz / LPF 38 Hz) and raw-vs-filtered toggle
- Vital cards: Heart Rate (bpm), SpO2 (%), Respiration (rpm), Temperature (°C), Blood Pressure (sys/dia mmHg)
- Demo HR target slider (45–160 bpm) and injected-noise selector
- Onboard RGB LED flashes green on every simulated beat

## API endpoints
- `/` — dashboard HTML (`include/page_html.h`, served from PROGMEM)
- `/api/vitals` — JSON: `hr`, `spo2`, `rr`, `temp`, `bp_sys`, `bp_dia`, `hr_target`, `noise_level`, `filters`, `seq`, `uptime_ms`
- `/api/ecg?after=<seq>` — JSON: incremental samples in microvolts at 250 Hz (`rate`, `seq`, `samples[]` filtered, `raw[]` unfiltered)
- `/api/hr?bpm=45..160` — set the simulated heart rate (303 redirect to `/`)
- `/api/noise?level=0..3` — set injected noise level (303 redirect to `/`)

## Build & upload
```
pio run -t upload --upload-port COM4
pio device monitor -p COM4 -b 115200
```

Credentials live in `include/wifi_credentials.h` (shared with the other saved projects).
