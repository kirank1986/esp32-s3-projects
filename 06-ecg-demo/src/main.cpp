#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <math.h>
#include "wifi_credentials.h"
#include "page_html.h"

// -----------------------------------------------------------------------------
// ESP32-S3 DEMO ECG / VITAL SIGNS WEB SERVER
// Physiologically-shaped synthetic Lead-II ECG with a real DSP filter chain:
//   median-3 -> high-pass 0.4 Hz -> notch 50 Hz -> low-pass 38 Hz ( Butterworth )
// All numbers are SYNTHETIC (simulated) for UI demonstration only.
// NOT A MEDICAL DEVICE - no real ECG sensor is connected.
// -----------------------------------------------------------------------------

static const unsigned long WIFI_TIMEOUT_MS = 15000;
static const unsigned long WIFI_RETRY_MS = 10000;
static const float SAMPLE_RATE_HZ = 250.0f;          // 250 Hz: clean 50 Hz notch + crisp QRS
static const unsigned long SAMPLE_PERIOD_MS = 4;     // 250 Hz
static const size_t ECG_RING_SIZE = 2048;            // ~8.2 s history
static const uint32_t MAX_ECG_BATCH = 400;           // ~1.6 s per response
static const float R_AT = 0.200f;                    // R peak 200 ms after beat onset

static int16_t ecgRing[ECG_RING_SIZE];               // filtered output (uV)
static int16_t rawRing[ECG_RING_SIZE];               // unfiltered input (uV), for A/B comparison
static uint32_t ecgSeq = 0;
static unsigned long lastSampleMs = 0;
static float targetHr = 74.0f;
static uint8_t ledFlash = 0;
static uint8_t noiseLevel = 1;                       // 0 = off, 1 = low, 2 = high, 3 = extreme

// Beat scheduler (no phase jumps when HR changes)
static uint32_t beatStartSample = 0;
static uint32_t nextBeatSample = 0;
static float beatAmp = 1.0f;
static float beatRr = 0.81f;

WebServer server(80);
unsigned long wifiAttemptStart = 0;
bool wifiConnecting = true;
bool wifiConnected = false;

// -----------------------------------------------------------------------------
// DSP building blocks
// -----------------------------------------------------------------------------
class Biquad {
 public:
  float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
  float x1 = 0, x2 = 0, y1 = 0, y2 = 0;

  void lowpass(float fs, float fc, float q) {
    float w0 = 2.0f * PI * fc / fs;
    float alpha = sinf(w0) / (2.0f * q);
    float cw = cosf(w0);
    float a0 = 1.0f + alpha;
    b0 = ((1.0f - cw) * 0.5f) / a0;
    b1 = (1.0f - cw) / a0;
    b2 = b0;
    a1 = (-2.0f * cw) / a0;
    a2 = (1.0f - alpha) / a0;
  }

  void notch(float fs, float fc, float q) {
    float w0 = 2.0f * PI * fc / fs;
    float alpha = sinf(w0) / (2.0f * q);
    float cw = cosf(w0);
    float a0 = 1.0f + alpha;
    b0 = 1.0f / a0;
    b1 = (-2.0f * cw) / a0;
    b2 = 1.0f / a0;
    a1 = b1;
    a2 = (1.0f - alpha) / a0;
  }

  float process(float x) {
    float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
    x2 = x1; x1 = x;
    y2 = y1; y1 = y;
    return y;
  }
};

// 1st-order IIR high-pass: removes DC and slow baseline wander
class HighPass {
 public:
  float alpha, x1 = 0, y1 = 0;
  explicit HighPass(float fs, float fc) {
    alpha = 1.0f / (1.0f + 2.0f * PI * fc / fs);
  }
  float process(float x) {
    float y = alpha * (y1 + x - x1);
    x1 = x; y1 = y;
    return y;
  }
};

static HighPass hpFilter(SAMPLE_RATE_HZ, 0.40f);
static Biquad notch50;
static Biquad lp38;
static float medianBuf[3] = {0, 0, 0};

static void initFilters() {
  notch50.notch(SAMPLE_RATE_HZ, 50.0f, 25.0f);       // mains hum
  lp38.lowpass(SAMPLE_RATE_HZ, 38.0f, 0.7071f);      // 2nd-order Butterworth
}

static float median3(float x) {
  medianBuf[0] = medianBuf[1];
  medianBuf[1] = medianBuf[2];
  medianBuf[2] = x;
  float a = medianBuf[0], b = medianBuf[1], c = medianBuf[2];
  if (a > b) { float t = a; a = b; b = t; }
  if (b > c) { float t = b; b = c; c = t; }
  if (a > b) { float t = a; a = b; b = t; }
  return b;
}

// -----------------------------------------------------------------------------
// Synthetic Lead-II morphology + realistic noise sources
// -----------------------------------------------------------------------------
static inline float gaussian(float x, float mu, float sigma) {
  float z = (x - mu) / sigma;
  return expf(-0.5f * z * z);
}

static inline float asymmetricGauss(float x, float mu, float sigL, float sigR) {
  return gaussian(x, mu, (x < mu) ? sigL : sigR);
}

static inline float noiseGain() {
  switch (noiseLevel) {
    case 0: return 0.0f;
    case 1: return 1.0f;
    case 2: return 2.2f;
    default: return 4.5f;
  }
}

static float currentHr() {
  float t = millis() / 1000.0f;
  return targetHr + 1.2f * sinf(t * 0.11f);
}

void updateVitals(float &hr, float &spo2, float &rr, float &temp, float &sys, float &dia) {
  float t = millis() / 1000.0f;
  hr = currentHr();
  spo2 = constrain(98.0f + 0.7f * sinf(t * 0.05f), 95.0f, 100.0f);
  rr = 16.0f + 1.2f * sinf(t * 0.08f);
  temp = 36.8f + 0.1f * sinf(t * 0.03f);
  sys = 120.0f + 3.0f * sinf(t * 0.04f);
  dia = 80.0f + 2.0f * sinf(t * 0.04f + 0.6f);
}

// Produces one filtered + one raw sample (in microvolts); sets isRWave on QRS onset.
void nextEcgSample(uint32_t idx, bool &isRWave, int16_t &filteredUv, int16_t &rawUv) {
  float t = idx / SAMPLE_RATE_HZ;
  isRWave = false;

  // Start a new beat when its onset sample is reached (HR slider changes smoothly).
  if (idx >= nextBeatSample) {
    beatStartSample = idx;
    float baseRr = 60.0f / currentHr();
    float rsa = 0.022f * sinf(2.0f * PI * 0.25f * t);  // respiratory sinus arrhythmia
    float jitter = ((int32_t)(esp_random() & 0xFFFF) / 65535.0f - 0.5f) * 0.045f;
    beatRr = baseRr * (1.0f + rsa + jitter);
    nextBeatSample = idx + (uint32_t)lroundf(beatRr * SAMPLE_RATE_HZ);
    beatAmp = 0.96f + (float)(esp_random() & 0xFF) / 255.0f * 0.08f;
    isRWave = true;  // LED pulse at beat onset (R follows 200 ms later)
  }

  float dt = (float)(idx - beatStartSample) / SAMPLE_RATE_HZ;
  float resp = 1.0f + 0.025f * sinf(2.0f * PI * 0.25f * t);  // respiratory amplitude modulation
  float r = R_AT;

  // Lead II P-QRS-T-U complex (mV), asymmetric waves for natural morphology
  float clean = 0.0f;
  clean += 0.13f  * asymmetricGauss(dt, r - 0.170f, 0.030f, 0.026f);  // P wave
  clean -= 0.085f * gaussian(dt, r - 0.023f, 0.008f);                 // Q wave
  clean += 1.15f  * beatAmp * resp * asymmetricGauss(dt, r, 0.009f, 0.011f);  // R wave
  clean -= 0.23f  * gaussian(dt, r + 0.027f, 0.011f);                 // S wave
  clean += 0.020f * gaussian(dt, r + 0.085f, 0.040f);                 // ST segment
  clean += 0.30f  * asymmetricGauss(dt, r + 0.255f, 0.062f, 0.046f);  // T wave
  clean += 0.022f * gaussian(dt, r + 0.430f, 0.032f);                 // U wave

  // Realistic noise sources added BEFORE filtering (mV)
  float g = noiseGain();
  float wander = g * (0.090f * sinf(2.0f * PI * 0.22f * t)
                    + 0.055f * sinf(2.0f * PI * 0.07f * t + 1.2f));
  float mains  = g * 0.040f * sinf(2.0f * PI * 50.0f * t);
  float emg    = g * 0.032f * (((int32_t)(esp_random() & 0xFFFF) / 65535.0f) - 0.5f) * 2.0f;
  float spike  = ((esp_random() % 550) == 0)
                     ? g * (((esp_random() & 1) ? 1.0f : -1.0f) * 0.35f) : 0.0f;
  float rawMv = clean + wander + mains + emg + spike;

  // Filter chain: impulse rejection -> baseline removal -> mains notch -> anti-EMG LPF
  float x = median3(rawMv);
  x = hpFilter.process(x);
  x = notch50.process(x);
  x = lp38.process(x);

  filteredUv = (int16_t)constrain((int)lroundf(x * 1000.0f), -1500, 2000);
  rawUv      = (int16_t)constrain((int)lroundf(rawMv * 1000.0f), -1500, 2000);
  (void)isRWave;
}

void generateEcg() {
  unsigned long now = millis();
  int steps = 0;
  while (now - lastSampleMs >= SAMPLE_PERIOD_MS && steps < 32) {
    lastSampleMs += SAMPLE_PERIOD_MS;
    bool rWave = false;
    int16_t uv, rawUv;
    nextEcgSample(ecgSeq, rWave, uv, rawUv);
    ecgRing[ecgSeq % ECG_RING_SIZE] = uv;
    rawRing[ecgSeq % ECG_RING_SIZE] = rawUv;
    if (rWave) ledFlash = 255;  // green heartbeat pulse
    ecgSeq++;
    steps++;
  }
  if (steps == 32) lastSampleMs = now;

  if (ledFlash > 0) {
    ledFlash = (ledFlash > 14) ? (uint8_t)(ledFlash - 14) : 0;
    uint8_t v = (uint8_t)((uint16_t)ledFlash * RGB_BRIGHTNESS / 255);
    rgbLedWrite(RGB_BUILTIN, 0, v, (uint8_t)(v / 4));
  }
}

void handleRoot() {
  server.send_P(200, "text/html", PAGE_HTML);
}

void handleVitals() {
  float hr, spo2, rr, temp, sys, dia;
  updateVitals(hr, spo2, rr, temp, sys, dia);
  String json;
  json.reserve(360);
  json += "{\"demo\":true,\"simulated\":true,\"lead\":\"II\",";
  json += "\"sample_rate\":" + String((int)SAMPLE_RATE_HZ) + ",";
  json += "\"hr\":" + String(hr, 1) + ",\"spo2\":" + String(spo2, 1);
  json += ",\"rr\":" + String(rr, 1) + ",\"temp\":" + String(temp, 2);
  json += ",\"bp_sys\":" + String(sys, 1) + ",\"bp_dia\":" + String(dia, 1);
  json += ",\"hr_target\":" + String(targetHr, 0);
  json += ",\"noise_level\":" + String(noiseLevel);
  json += ",\"filters\":\"median3|hp0.4|notch50|lp38\"";
  json += ",\"seq\":" + String(ecgSeq) + ",\"uptime_ms\":" + String(millis());
  json += "}";
  server.send(200, "application/json", json);
}

void handleEcg() {
  uint32_t oldest = (ecgSeq > ECG_RING_SIZE) ? (ecgSeq - ECG_RING_SIZE) : 0;
  uint32_t after = oldest;
  if (server.hasArg("after")) {
    long a = server.arg("after").toInt();
    if (a > 0) after = (uint32_t)a;
  }
  if (after >= ecgSeq) after = (ecgSeq > MAX_ECG_BATCH) ? (ecgSeq - MAX_ECG_BATCH) : 0;
  if (ecgSeq - after > MAX_ECG_BATCH) after = ecgSeq - MAX_ECG_BATCH;
  if (after < oldest) after = oldest;

  String json;
  json.reserve(2600);
  json += "{\"rate\":" + String((int)SAMPLE_RATE_HZ) + ",\"seq\":" + String(ecgSeq);
  json += ",\"samples\":[";
  for (uint32_t i = after; i < ecgSeq; ++i) {
    if (i > after) json += ',';
    json += String(ecgRing[i % ECG_RING_SIZE]);
  }
  json += "],\"raw\":[";
  for (uint32_t i = after; i < ecgSeq; ++i) {
    if (i > after) json += ',';
    json += String(rawRing[i % ECG_RING_SIZE]);
  }
  json += "]}";
  server.send(200, "application/json", json);
}

void handleHr() {
  if (!server.hasArg("bpm")) {
    server.send(400, "text/plain", "Use /api/hr?bpm=45..160");
    return;
  }
  long bpm = server.arg("bpm").toInt();
  if (bpm < 45 || bpm > 160) {
    server.send(400, "text/plain", "bpm must be 45..160");
    return;
  }
  targetHr = (float)bpm;
  server.sendHeader("Location", "/");
  server.send(303);
}

void handleNoise() {
  if (!server.hasArg("level")) {
    server.send(400, "text/plain", "Use /api/noise?level=0..3");
    return;
  }
  long lvl = server.arg("level").toInt();
  if (lvl < 0 || lvl > 3) {
    server.send(400, "text/plain", "level must be 0..3");
    return;
  }
  noiseLevel = (uint8_t)lvl;
  server.sendHeader("Location", "/");
  server.send(303);
}

void startWifi() {
  Serial.printf("Connecting to Wi-Fi '%s'...\n", WIFI_SSID);
  WiFi.disconnect();
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  wifiAttemptStart = millis();
  wifiConnecting = true;
  wifiConnected = false;
}

void setup() {
  rgbLedWrite(RGB_BUILTIN, 0, 0, 0);
  Serial.begin(115200);
  unsigned long start = millis();
  while (!Serial && millis() - start < 3000) delay(10);
  Serial.println("ESP32-S3 DEMO ECG / Vital Signs Web Server (250 Hz + DSP filters)");

  initFilters();
  // Warm up the filters so DC / high-pass transients are gone before the first sample.
  bool dummyR = false;
  int16_t dummyF, dummyRaw;
  for (uint32_t i = 0; i < 1024; ++i) nextEcgSample(i, dummyR, dummyF, dummyRaw);
  ecgSeq = 1024;
  lastSampleMs = millis();
  startWifi();

  server.on("/", handleRoot);
  server.on("/api/vitals", handleVitals);
  server.on("/api/ecg", handleEcg);
  server.on("/api/hr", handleHr);
  server.on("/api/noise", handleNoise);
  server.onNotFound([]() { server.send(404, "text/plain", "Not found"); });
  server.begin();
  Serial.println("Filters: median-3 -> HPF 0.4 Hz -> Notch 50 Hz -> LPF 38 Hz");
}

void loop() {
  generateEcg();
  server.handleClient();

  if (wifiConnecting) {
    if (WiFi.status() == WL_CONNECTED) {
      wifiConnecting = false;
      wifiConnected = true;
      ledFlash = 200;
      Serial.println("Wi-Fi connected!");
      Serial.printf("  IP:      %s\n", WiFi.localIP().toString().c_str());
      Serial.printf("  RSSI:    %d dBm\n", WiFi.RSSI());
      Serial.printf("  Open:    http://%s/\n", WiFi.localIP().toString().c_str());
    } else if (millis() - wifiAttemptStart >= WIFI_TIMEOUT_MS) {
      wifiConnecting = false;
      wifiConnected = false;
      Serial.printf("Wi-Fi connection timed out (status %d); retrying in %lus\n",
                    WiFi.status(), WIFI_RETRY_MS / 1000);
      wifiAttemptStart = millis();
    }
  } else if (!wifiConnected && millis() - wifiAttemptStart >= WIFI_RETRY_MS) {
    startWifi();
  }
}
