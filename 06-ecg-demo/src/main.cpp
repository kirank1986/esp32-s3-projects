#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <math.h>
#include "wifi_credentials.h"
#include "page_html.h"

// -----------------------------------------------------------------------------
// ESP32-S3 DEMO ECG / VITAL SIGNS WEB SERVER
// All numbers are SYNTHETIC (simulated) for UI demonstration only.
// NOT A MEDICAL DEVICE - no real ECG sensor is connected.
// -----------------------------------------------------------------------------

static const unsigned long WIFI_TIMEOUT_MS = 15000;
static const unsigned long WIFI_RETRY_MS = 10000;
static const float SAMPLE_RATE_HZ = 125.0f;
static const unsigned long SAMPLE_PERIOD_MS = 8;  // 125 Hz
static const size_t ECG_RING_SIZE = 1024;
static const uint32_t MAX_ECG_BATCH = 200;

static int16_t ecgRing[ECG_RING_SIZE];
static uint32_t ecgSeq = 0;
static unsigned long lastSampleMs = 0;
static float targetHr = 74.0f;
static uint8_t ledFlash = 0;

WebServer server(80);
unsigned long wifiAttemptStart = 0;
bool wifiConnecting = true;
bool wifiConnected = false;

float currentHr() {
  float t = millis() / 1000.0f;
  return targetHr + 1.8f * sinf(t * 0.13f);
}

void updateVitals(float &hr, float &spo2, float &rr, float &temp, float &sys, float &dia) {
  float t = millis() / 1000.0f;
  hr = currentHr();
  spo2 = constrain(98.0f + 1.0f * sinf(t * 0.05f), 95.0f, 100.0f);
  rr = 16.0f + 1.4f * sinf(t * 0.08f);
  temp = 36.8f + 0.1f * sinf(t * 0.03f);
  sys = 120.0f + 3.0f * sinf(t * 0.04f);
  dia = 80.0f + 2.0f * sinf(t * 0.04f + 0.6f);
}

static float gaussian(float x, float mu, float sigma) {
  float z = (x - mu) / sigma;
  return expf(-0.5f * z * z);
}

// One synthetic Lead-II ECG sample, in microvolts (uV).
int16_t nextEcgSample(float t, float hr, bool &isRWave) {
  float period = 60.0f / hr;
  float phase = fmodf(t, period) / period;
  isRWave = (phase >= 0.295f && phase < 0.295f + SAMPLE_PERIOD_MS / 1000.0f / period);

  float mv = 0.12f  * gaussian(phase, 0.160f, 0.025f)   // P wave
           - 0.12f  * gaussian(phase, 0.275f, 0.008f)   // Q wave
           + 1.00f  * gaussian(phase, 0.300f, 0.009f)   // R wave
           - 0.25f  * gaussian(phase, 0.325f, 0.010f)   // S wave
           + 0.28f  * gaussian(phase, 0.520f, 0.045f);  // T wave
  mv += 0.025f * sinf(2.0f * PI * 0.22f * t);           // baseline wander
  mv += (random(-10, 11) / 1000.0f);                    // small noise
  return (int16_t)constrain((int)lroundf(mv * 1000.0f), -500, 1200);
}

void generateEcg() {
  unsigned long now = millis();
  // Cap catch-up work if the loop stalled.
  int steps = 0;
  while (now - lastSampleMs >= SAMPLE_PERIOD_MS && steps < 16) {
    lastSampleMs += SAMPLE_PERIOD_MS;
    float t = ecgSeq / SAMPLE_RATE_HZ;
    bool rWave = false;
    int16_t uv = nextEcgSample(t, currentHr(), rWave);
    ecgRing[ecgSeq % ECG_RING_SIZE] = uv;
    if (rWave) ledFlash = 255;  // blink LED on each simulated heartbeat
    ecgSeq++;
    steps++;
  }
  if (steps == 16) lastSampleMs = now;

  if (ledFlash > 0) {
    ledFlash = (ledFlash > 12) ? (uint8_t)(ledFlash - 12) : 0;
    uint8_t v = (uint8_t)((uint16_t)ledFlash * RGB_BRIGHTNESS / 255);
    rgbLedWrite(RGB_BUILTIN, 0, v, (uint8_t)(v / 4));  // green heartbeat pulse
  }
}

void handleRoot() {
  server.send_P(200, "text/html", PAGE_HTML);
}

void handleVitals() {
  float hr, spo2, rr, temp, sys, dia;
  updateVitals(hr, spo2, rr, temp, sys, dia);
  String json;
  json.reserve(320);
  json += "{\"demo\":true,\"simulated\":true,\"lead\":\"II\",";
  json += "\"sample_rate\":" + String((int)SAMPLE_RATE_HZ) + ",";
  json += "\"hr\":" + String(hr, 1) + ",\"spo2\":" + String(spo2, 1);
  json += ",\"rr\":" + String(rr, 1) + ",\"temp\":" + String(temp, 2);
  json += ",\"bp_sys\":" + String(sys, 1) + ",\"bp_dia\":" + String(dia, 1);
  json += ",\"hr_target\":" + String(targetHr, 0);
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
  json.reserve(1500);
  json += "{\"rate\":" + String((int)SAMPLE_RATE_HZ) + ",\"seq\":" + String(ecgSeq) + ",\"samples\":[";
  for (uint32_t i = after; i < ecgSeq; ++i) {
    if (i > after) json += ',';
    json += String(ecgRing[i % ECG_RING_SIZE]);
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
  Serial.println("ESP32-S3 DEMO ECG / Vital Signs Web Server starting (synthetic data)");
  lastSampleMs = millis();
  startWifi();

  server.on("/", handleRoot);
  server.on("/api/vitals", handleVitals);
  server.on("/api/ecg", handleEcg);
  server.on("/api/hr", handleHr);
  server.onNotFound([]() { server.send(404, "text/plain", "Not found"); });
  server.begin();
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
