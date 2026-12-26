#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include "wifi_credentials.h"

// ESP32-S3 DevKit onboard addressable RGB LED (GPIO48 on v1.0 / most N16R8 clones;
// GPIO38 on v1.1 -> add -DPIN_RGB_LED=38 to build_flags in platformio.ini).
static const unsigned long WIFI_TIMEOUT_MS = 15000;
static const unsigned long WIFI_RETRY_MS = 10000;

WebServer server(80);
unsigned long wifiAttemptStart = 0;
bool wifiConnecting = true;
bool wifiConnected = false;
bool ledOn = false;

void setLed(bool on) {
  ledOn = on;
  uint8_t v = on ? RGB_BRIGHTNESS : 0;
  rgbLedWrite(RGB_BUILTIN, v, v, v);  // white
}

void handleRoot() {
  String html = F(
    "<!doctype html><html lang='en'><head><meta charset='utf-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>ESP32-S3 Web Server</title>"
    "<style>body{font-family:system-ui,sans-serif;max-width:480px;margin:3rem auto;"
    "padding:0 1rem;text-align:center;background:#12151c;color:#eef2f8}"
    "button{font-size:1.1rem;padding:.7rem 1.5rem;border:0;border-radius:8px;"
    "background:#4f8cff;color:#fff;cursor:pointer}button:hover{background:#3a76e8}"
    ".state{margin:1.2rem 0;color:#9fb3cc}</style></head><body>"
    "<h1>ESP32-S3 DevKit</h1>"
    "<p class='state'>LED is <b>");
  html += ledOn ? F("ON") : F("OFF");
  html += F("</b></p>"
    "<form action='/led/toggle' method='GET'>"
    "<button type='submit'>Toggle LED</button></form>"
    "<p class='state'><a href='/status' style='color:#9fb3cc'>/status (JSON)</a></p>"
    "</body></html>");
  server.send(200, "text/html", html);
}

void handleToggle() {
  setLed(!ledOn);
  server.sendHeader("Location", "/");
  server.send(303);
}

void handleStatus() {
  String json = "{";
  json += "\"led\":\"" + String(ledOn ? "on" : "off") + "\",";
  json += "\"ip\":\"" + WiFi.localIP().toString() + "\",";
  json += "\"rssi\":" + String(WiFi.RSSI()) + ",";
  json += "\"uptime_ms\":" + String(millis());
  json += "}";
  server.send(200, "application/json", json);
}

void handleNotFound() {
  server.send(404, "text/plain", "Not found");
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
  setLed(false);
  Serial.begin(115200);
  unsigned long start = millis();
  while (!Serial && millis() - start < 3000) {
    delay(10);
  }
  Serial.println("ESP32-S3 Web Server starting");
  startWifi();

  server.on("/", handleRoot);
  server.on("/led/toggle", handleToggle);
  server.on("/status", handleStatus);
  server.onNotFound(handleNotFound);
  server.begin();
}

void loop() {
  server.handleClient();

  if (wifiConnecting) {
    if (WiFi.status() == WL_CONNECTED) {
      wifiConnecting = false;
      wifiConnected = true;
      setLed(true);  // solid white means server is ready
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
