#include <Arduino.h>
#include <ArduinoJson.h>
#include <WebServer.h>
#include <WiFi.h>

#include "HardwareConfig.h"
#include "WifiLink.h"
#include "web_ui.h"

namespace {
WebServer server(80);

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

void redirectToSetup() {
  server.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/wifi");
  server.send(302, "text/plain", "");
}
}

void setup() {
  Serial.begin(115200);
  Serial.printf("[boot] kuppel-alpaca motion=%s encoder=%s rfid=%s\n",
                motionAllowed() ? "allowed" : "locked",
                HardwareConfig::kEncoderAvailable ? "available" : "unavailable",
                HardwareConfig::kRfidAvailable ? "available" : "unavailable");
  server.on("/", HTTP_GET, []() {
    if (WifiLink::portalActive()) {
      redirectToSetup();
      return;
    }
    server.send_P(200, "text/html; charset=utf-8", WEB_UI);
  });
  server.on("/api/status.ndjson", HTTP_GET, handleStatus);
  server.on("/api/move", HTTP_POST, handleMove);
  server.onNotFound([]() {
    // Captive portal: phones probe arbitrary URLs and expect a redirect.
    if (WifiLink::portalActive()) {
      redirectToSetup();
      return;
    }
    server.send(404, "text/plain", "Not found");
  });
  WifiLink::begin(server);
  server.begin();
  Serial.println("[http] server started port=80");
}

void loop() {
  WifiLink::loop();
  server.handleClient();
}
