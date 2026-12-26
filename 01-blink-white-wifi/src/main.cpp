#include <Arduino.h>
#include <WiFi.h>
#include "wifi_credentials.h"

// ESP32-S3 DevKit onboard LED is an addressable RGB LED (WS2812/SK6812).
// DevKitC-1 v1.0 / most N16R8 clones: GPIO48 (default).
// DevKitC-1 v1.1: GPIO38 -> add -DPIN_RGB_LED=38 to build_flags in platformio.ini.
static const unsigned long BLINK_INTERVAL_MS = 100;
static const unsigned long WIFI_TIMEOUT_MS = 12000;
static const unsigned long WIFI_RETRY_MS = 10000;

unsigned long lastBlink = 0;
unsigned long wifiAttemptStart = 0;
bool ledOn = false;
bool wifiConnecting = true;
bool wifiConnected = false;

void printNetworks() {
  WiFi.disconnect();
  delay(100);
  Serial.println("Scanning nearby 2.4 GHz networks...");
  int count = WiFi.scanNetworks();
  if (count <= 0) {
    Serial.printf("No networks found (scan result %d)\n", count);
    return;
  }
  bool found = false;
  for (int i = 0; i < count; ++i) {
    bool match = strcmp(WiFi.SSID(i).c_str(), WIFI_SSID) == 0;
    if (match) found = true;
    Serial.printf("  %s %s  %ld dBm  ch %ld\n",
                  match ? "[MATCH]" : "        ",
                  WiFi.SSID(i).c_str(), WiFi.RSSI(i), WiFi.channel(i));
  }
  Serial.printf("Total: %d (target '%s' %s)\n",
                count, WIFI_SSID, found ? "visible" : "NOT visible");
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

void onWifiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    Serial.printf("Wi-Fi disconnected, reason %d\n", info.wifi_sta_disconnected.reason);
  }
}

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);
  WiFi.onEvent(onWifiEvent);
  Serial.begin(115200);
  unsigned long start = millis();
  while (!Serial && millis() - start < 3000) {
    delay(10);
  }
  Serial.println("ESP32-S3 DevKit Wi-Fi + RGB LED blink started");
  startWifi();
}

void loop() {
  // Non-blocking Wi-Fi state handling
  if (wifiConnecting) {
    wl_status_t status = WiFi.status();
    if (status == WL_CONNECTED) {
      wifiConnecting = false;
      wifiConnected = true;
      Serial.println("Wi-Fi connected!");
      Serial.printf("  IP:      %s\n", WiFi.localIP().toString().c_str());
      Serial.printf("  Gateway: %s\n", WiFi.gatewayIP().toString().c_str());
      Serial.printf("  RSSI:    %d dBm\n", WiFi.RSSI());
      Serial.printf("  MAC:     %s\n", WiFi.macAddress().c_str());
    } else if (millis() - wifiAttemptStart >= WIFI_TIMEOUT_MS) {
      wifiConnecting = false;
      wifiConnected = false;
      Serial.printf("Wi-Fi connection timed out (status %d)\n", status);
      printNetworks();
    }
  } else if (!wifiConnected && millis() - wifiAttemptStart >= WIFI_RETRY_MS) {
    startWifi();
  }

  // Blink the onboard RGB LED in white
  if (millis() - lastBlink >= BLINK_INTERVAL_MS) {
    lastBlink = millis();
    ledOn = !ledOn;
    uint8_t brightness = ledOn ? RGB_BRIGHTNESS : 0;
    rgbLedWrite(RGB_BUILTIN, brightness, brightness, brightness);
  }
}
