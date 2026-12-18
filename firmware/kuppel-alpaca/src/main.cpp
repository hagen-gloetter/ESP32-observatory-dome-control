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
WebServer server(80);

void handleStatus() {
  JsonDocument status;
  status["azimuth"] = nullptr;
  status["direction"] = "Unbekannt";
  status["target"] = nullptr;
  status["lastRfid"] = nullptr;
  status["rfidAvailable"] = HardwareConfig::kRfidAvailable;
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

  if (!HardwareConfig::kMotorHardwareVerified || !HardwareConfig::kEncoderAvailable) {
    server.send(503, "application/json", R"({"message":"Bewegung gesperrt: Motorverdrahtung und Encoder sind noch nicht verifiziert."})");
    return;
  }

  server.send(501, "application/json", R"({"message":"Bewegungsregelung ist noch nicht implementiert."})");
}

void connectWifi() {
  if (strlen(DOME_WIFI_SSID) == 0) {
    Serial.println("Wi-Fi credentials not configured; web interface is unavailable.");
    return;
  }
  WiFi.mode(WIFI_STA);
  WiFi.begin(DOME_WIFI_SSID, DOME_WIFI_PASSWORD);
  Serial.print("Connecting to Wi-Fi");
  const unsigned long startedAt = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startedAt < 20000) {
    delay(250);
    Serial.print('.');
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Web interface: http://");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("Wi-Fi connection failed.");
  }
}
}

void setup() {
  Serial.begin(115200);
  connectWifi();
  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html; charset=utf-8", WEB_UI); });
  server.on("/api/status.ndjson", HTTP_GET, handleStatus);
  server.on("/api/move", HTTP_POST, handleMove);
  server.onNotFound([]() { server.send(404, "text/plain", "Not found"); });
  if (WiFi.status() == WL_CONNECTED) {
    server.begin();
    Serial.println("HTTP server started.");
  }
}

void loop() {
  if (WiFi.status() == WL_CONNECTED) {
    server.handleClient();
  }
}