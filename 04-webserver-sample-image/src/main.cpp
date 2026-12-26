#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include "wifi_credentials.h"
#include "sample_image.h"

// ESP32-S3 DevKit onboard addressable RGB LED (GPIO48 on v1.0 / most N16R8 clones;
// GPIO38 on v1.1 -> add -DPIN_RGB_LED=38 to build_flags in platformio.ini).
static const unsigned long WIFI_TIMEOUT_MS = 15000;
static const unsigned long WIFI_RETRY_MS = 10000;
static const uint8_t MAX_BRIGHTNESS = 128;

struct Color {
  const char *name;
  uint8_t r, g, b;
};

static const Color COLORS[] = {
  {"white",   255, 255, 255},
  {"red",     255,   0,   0},
  {"green",      0, 255,   0},
  {"blue",       0,   0, 255},
  {"yellow",  255, 255,   0},
  {"cyan",       0, 255, 255},
  {"magenta", 255,   0, 255},
  {"orange",  255, 128,   0},
};
static const size_t COLOR_COUNT = sizeof(COLORS) / sizeof(COLORS[0]);

WebServer server(80);
unsigned long wifiAttemptStart = 0;
bool wifiConnecting = true;
bool wifiConnected = false;
Color currentColor = {"off", 0, 0, 0};

void setColor(const char *name, uint8_t r, uint8_t g, uint8_t b) {
  // Scale 0..255 requested values to the LED's brightness limit.
  uint8_t rr = (uint8_t)((uint16_t)r * MAX_BRIGHTNESS / 255);
  uint8_t gg = (uint8_t)((uint16_t)g * MAX_BRIGHTNESS / 255);
  uint8_t bb = (uint8_t)((uint16_t)b * MAX_BRIGHTNESS / 255);
  rgbLedWrite(RGB_BUILTIN, rr, gg, bb);
  currentColor.name = name;
  currentColor.r = r;
  currentColor.g = g;
  currentColor.b = b;
}

void setColorByName(const String &name) {
  for (size_t i = 0; i < COLOR_COUNT; ++i) {
    if (name.equalsIgnoreCase(COLORS[i].name)) {
      setColor(COLORS[i].name, COLORS[i].r, COLORS[i].g, COLORS[i].b);
      return;
    }
  }
  if (name.equalsIgnoreCase("off")) {
    setColor("off", 0, 0, 0);
  }
}

void redirectToRoot() {
  server.sendHeader("Location", "/");
  server.send(303);
}

void handleRoot() {
  String html = F(
    "<!doctype html><html lang='en'><head><meta charset='utf-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>ESP32-S3 RGB LED</title>"
    "<style>body{font-family:system-ui,sans-serif;max-width:460px;margin:2.5rem auto;"
    "padding:0 1rem;text-align:center;background:#12151c;color:#eef2f8}"
    ".grid{display:grid;grid-template-columns:repeat(3,1fr);gap:.7rem;margin:1.4rem 0}"
    "a.btn{display:block;padding:.8rem 0;border-radius:8px;text-decoration:none;"
    "color:#fff;font-weight:600;background:#252b38;border:1px solid #394354}"
    "a.btn:hover{filter:brightness(1.3)}"
    ".state{color:#9fb3cc;margin:.6rem 0}.sw{display:inline-block;width:12px;height:12px;"
    "border-radius:50%;margin-right:.4rem;vertical-align:middle}"
    "</style></head><body>"
    "<h1>ESP32-S3 RGB LED</h1>"
    "<img src='/image.png' alt='ESP32-S3 badge' "
    "style='width:100%;max-width:240px;border-radius:10px;margin:.6rem auto 1rem;display:block'>"
    "<p class='state'>Current: <b>");
  html += currentColor.name;
  html += F("</b></p><div class='grid'>");
  for (size_t i = 0; i < COLOR_COUNT; ++i) {
    html += "<a class='btn' href='/color?c=";
    html += COLORS[i].name;
    html += "'><span class='sw' style='background:rgb(";
    html += String(COLORS[i].r) + "," + String(COLORS[i].g) + "," + String(COLORS[i].b);
    html += ")'></span>";
    html += COLORS[i].name;
    html += "</a>";
  }
  html += F("<a class='btn' href='/color?c=off'>&#9679; off</a></div>"
    "<p class='state'><a href='/status' style='color:#9fb3cc'>/status (JSON)</a></p>"
    "</body></html>");
  server.send(200, "text/html", html);
}

void handleColor() {
  if (server.hasArg("c")) {
    setColorByName(server.arg("c"));
  } else if (server.hasArg("r") && server.hasArg("g") && server.hasArg("b")) {
    int r = constrain(server.arg("r").toInt(), 0, 255);
    int g = constrain(server.arg("g").toInt(), 0, 255);
    int b = constrain(server.arg("b").toInt(), 0, 255);
    setColor("custom", (uint8_t)r, (uint8_t)g, (uint8_t)b);
  } else {
    server.send(400, "text/plain", "Use /color?c=red or /color?r=255&g=0&b=0");
    return;
  }
  redirectToRoot();
}

void handleToggle() {
  if (strcmp(currentColor.name, "off") == 0) {
    setColorByName("white");
  } else {
    setColor("off", 0, 0, 0);
  }
  redirectToRoot();
}

void handleStatus() {
  String json = "{";
  json += "\"color\":\"" + String(currentColor.name) + "\",";
  json += "\"rgb\":[" + String(currentColor.r) + "," + String(currentColor.g) +
          "," + String(currentColor.b) + "],";
  json += "\"ip\":\"" + WiFi.localIP().toString() + "\",";
  json += "\"rssi\":" + String(WiFi.RSSI()) + ",";
  json += "\"uptime_ms\":" + String(millis());
  json += "}";
  server.send(200, "application/json", json);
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
  setColor("off", 0, 0, 0);
  Serial.begin(115200);
  unsigned long start = millis();
  while (!Serial && millis() - start < 3000) {
    delay(10);
  }
  Serial.println("ESP32-S3 RGB Web Server starting");
  startWifi();

  server.on("/", handleRoot);
  server.on("/image.png", []() {
    server.sendHeader("Cache-Control", "no-cache");
    server.send_P(200, "image/png", (PGM_P)SAMPLE_PNG, SAMPLE_PNG_LEN);
  });
  server.on("/color", handleColor);
  server.on("/led/toggle", handleToggle);
  server.on("/status", handleStatus);
  server.onNotFound([]() { server.send(404, "text/plain", "Not found"); });
  server.begin();
}

void loop() {
  server.handleClient();

  if (wifiConnecting) {
    if (WiFi.status() == WL_CONNECTED) {
      wifiConnecting = false;
      wifiConnected = true;
      setColorByName("white");  // white means server is ready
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
