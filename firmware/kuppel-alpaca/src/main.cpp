#include <Arduino.h>
#include <ArduinoJson.h>
#include <WebServer.h>
#include <WiFi.h>

#if __has_include("Secrets.h")
#include "Secrets.h"
#endif

#include "HardwareConfig.h"
#include "web_ui.h"

namespace {
constexpr char kHostname[] = "kuppel-alpaca";
constexpr unsigned long kWifiConnectTimeoutMs = 20000;
constexpr unsigned long kWifiRetryIntervalMs = 30000;

WebServer server(80);
bool wifiConfigured = false;
bool wifiWasConnected = false;
unsigned long lastWifiAttemptMs = 0;

bool motionAllowed() {
  return HardwareConfig::kMotorHardwareVerified && HardwareConfig::kEncoderAvailable;
}

void handleStatus() {
  JsonDocument status;
  status["azimuth"] = nullptr;
  status["direction"] = "Unbekannt";
  status["target"] = nullptr;
  status["lastRfid"] = nullptr;
  status["rfidAvailable"] = HardwareConfig::kRfidAvailable;
  status["motionAllowed"] = motionAllowed();
  String response;
  serializeJson(status, response);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/x-ndjson; charset=utf-8", response + "\n");
}

void handleMove() {
  if (!server.hasArg("azimuth")) {
    server.send(400, "application/json", R"({"message":"Zielwinkel fehlt."})");
    return;
  }

  const String rawAzimuth = server.arg("azimuth");
  char* end = nullptr;
  const float azimuth = strtof(rawAzimuth.c_str(), &end);
  if (end == rawAzimuth.c_str() || *end != '\0' || !isfinite(azimuth) || azimuth < 0.0f || azimuth >= 360.0f) {
    server.send(400, "application/json", R"({"message":"Winkel muss zwischen 0 und unter 360 Grad liegen."})");
    return;
  }

  if (!motionAllowed()) {
    server.send(503, "application/json", R"({"message":"Bewegung gesperrt: Motorverdrahtung und Encoder sind noch nicht verifiziert."})");
    return;
  }

  server.send(501, "application/json", R"({"message":"Bewegungsregelung ist noch nicht implementiert."})");
}

void logWifiConnected() {
  Serial.printf("[wifi] connected ip=%s rssi=%d\n", WiFi.localIP().toString().c_str(), WiFi.RSSI());
  Serial.printf("[http] web interface http://%s/\n", WiFi.localIP().toString().c_str());
}

void startWifi() {
  wifiConfigured = strlen(DOME_WIFI_SSID) > 0;
  if (!wifiConfigured) {
    Serial.println("[wifi] credentials not configured; web interface unavailable");
    return;
  }
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(kHostname);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  WiFi.begin(DOME_WIFI_SSID, DOME_WIFI_PASSWORD);
  lastWifiAttemptMs = millis();
  Serial.printf("[wifi] connecting ssid=%s\n", DOME_WIFI_SSID);
  while (WiFi.status() != WL_CONNECTED && millis() - lastWifiAttemptMs < kWifiConnectTimeoutMs) {
    delay(250);
  }
  if (WiFi.status() == WL_CONNECTED) {
    wifiWasConnected = true;
    logWifiConnected();
  } else {
    Serial.printf("[wifi] connect timeout status=%d; retry every %lu ms\n", static_cast<int>(WiFi.status()), kWifiRetryIntervalMs);
  }
}

// Bounded, non-blocking supervision: the controller keeps running without
// network, and a lost connection must never block the main loop.
void superviseWifi() {
  if (!wifiConfigured) {
    return;
  }
  const bool connected = WiFi.status() == WL_CONNECTED;
  if (connected != wifiWasConnected) {
    wifiWasConnected = connected;
    if (connected) {
      logWifiConnected();
    } else {
      Serial.println("[wifi] connection lost");
      lastWifiAttemptMs = millis();
    }
  }
  if (!connected && millis() - lastWifiAttemptMs >= kWifiRetryIntervalMs) {
    lastWifiAttemptMs = millis();
    Serial.println("[wifi] reconnect attempt");
    WiFi.reconnect();
  }
}
}

void setup() {
  Serial.begin(115200);
  Serial.printf("[boot] kuppel-alpaca motion=%s encoder=%s rfid=%s\n",
                motionAllowed() ? "allowed" : "locked",
                HardwareConfig::kEncoderAvailable ? "available" : "unavailable",
                HardwareConfig::kRfidAvailable ? "available" : "unavailable");
  startWifi();
  if (!wifiConfigured) {
    return;
  }
  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html; charset=utf-8", WEB_UI); });
  server.on("/api/status.ndjson", HTTP_GET, handleStatus);
  server.on("/api/move", HTTP_POST, handleMove);
  server.onNotFound([]() { server.send(404, "text/plain", "Not found"); });
  server.begin();
  Serial.println("[http] server started port=80");
}

void loop() {
  superviseWifi();
  if (wifiConfigured) {
    server.handleClient();
  }
}