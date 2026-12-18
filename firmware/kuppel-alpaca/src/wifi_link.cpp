#include "WifiLink.h"

#include <Arduino.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_random.h>

#if __has_include("WifiBuildConfig.h")
#include "WifiBuildConfig.h"
#endif

#ifndef DOME_WIFI_SSID
#define DOME_WIFI_SSID ""
#endif
#ifndef DOME_WIFI_PASSWORD
#define DOME_WIFI_PASSWORD ""
#endif
#ifndef DOME_AP_PASSWORD
#define DOME_AP_PASSWORD ""
#endif

namespace {
constexpr char kHostname[] = "kuppel-alpaca";
constexpr char kPrefsNamespace[] = "wifi";
constexpr unsigned long kConnectTimeoutMs = 20000;
constexpr unsigned long kReconnectIntervalMs = 30000;
constexpr unsigned long kLostBeforeRescanMs = 180000;
constexpr unsigned long kPortalIdleMs = 300000;
constexpr unsigned long kApplyDelayMs = 1500;
constexpr size_t kMaxCandidates = 2;

enum class State { Connecting, Connected, Portal };

struct Credentials {
  String ssid;
  String password;
  const char* source;
};

WebServer* web = nullptr;
DNSServer dns;
Credentials candidates[kMaxCandidates];
size_t candidateCount = 0;
size_t candidateIndex = 0;
State state = State::Connecting;
unsigned long stateSinceMs = 0;
unsigned long lastReconnectMs = 0;
unsigned long portalIdleSinceMs = 0;
bool linkUp = false;
bool applyPending = false;
unsigned long applyAtMs = 0;
String apSsid;

void loadCandidates() {
  candidateCount = 0;
  Preferences prefs;
  if (prefs.begin(kPrefsNamespace, false)) {
    if (prefs.isKey("ssid")) {
      const String ssid = prefs.getString("ssid", "");
      if (ssid.length() > 0) {
        candidates[candidateCount++] = {ssid, prefs.isKey("pass") ? prefs.getString("pass", "") : String(), "device"};
      }
    }
    prefs.end();
  }
  const String buildSsid = DOME_WIFI_SSID;
  const String buildPassword = DOME_WIFI_PASSWORD;
  const bool duplicate = candidateCount == 1 && candidates[0].ssid == buildSsid && candidates[0].password == buildPassword;
  if (buildSsid.length() > 0 && !duplicate) {
    candidates[candidateCount++] = {buildSsid, buildPassword, "build"};
  }
}

String loadApPassword() {
  const String fromBuild = DOME_AP_PASSWORD;
  if (fromBuild.length() >= 8) {
    return fromBuild;
  }
  Preferences prefs;
  if (!prefs.begin(kPrefsNamespace, false)) {
    return String();
  }
  String stored = prefs.isKey("appass") ? prefs.getString("appass", "") : String();
  if (stored.length() < 8) {
    // Random per-device password; esp_random() is a true RNG while the radio is on.
    static const char kAlphabet[] = "abcdefghjkmnpqrstuvwxyz23456789";
    stored = "";
    for (int i = 0; i < 12; ++i) {
      stored += kAlphabet[esp_random() % (sizeof(kAlphabet) - 1)];
    }
    prefs.putString("appass", stored);
  }
  prefs.end();
  return stored;
}

void stopPortal() {
  if (state != State::Portal) {
    return;
  }
  dns.stop();
  WiFi.softAPdisconnect(false);
}

void startPortal() {
  if (state == State::Portal) {
    return;
  }
  WiFi.disconnect();
  WiFi.mode(WIFI_AP);
  const String apPassword = loadApPassword();
  if (apPassword.length() < 8 || !WiFi.softAP(apSsid.c_str(), apPassword.c_str())) {
    // Never fall back to an open hotspot: anyone could redirect the dome controller.
    Serial.println("[wifi] ERROR setup hotspot could not be started");
  } else {
    dns.start(53, "*", WiFi.softAPIP());
    Serial.printf("[wifi] setup hotspot ssid=%s password=%s url=http://%s/wifi\n",
                  apSsid.c_str(), apPassword.c_str(), WiFi.softAPIP().toString().c_str());
  }
  state = State::Portal;
  portalIdleSinceMs = millis();
  linkUp = false;
}

void startConnecting(size_t index) {
  if (index >= candidateCount) {
    Serial.println("[wifi] no usable credentials; opening setup hotspot");
    startPortal();
    return;
  }
  stopPortal();
  candidateIndex = index;
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.disconnect();
  WiFi.begin(candidates[index].ssid.c_str(), candidates[index].password.c_str());
  state = State::Connecting;
  stateSinceMs = millis();
  linkUp = false;
  Serial.printf("[wifi] connecting ssid=%s source=%s\n", candidates[index].ssid.c_str(), candidates[index].source);
}

void restartConnectionCycle() {
  loadCandidates();
  startConnecting(0);
}

void logConnected() {
  Serial.printf("[wifi] connected ssid=%s ip=%s rssi=%d\n", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str(), WiFi.RSSI());
  Serial.printf("[http] web interface http://%s/\n", WiFi.localIP().toString().c_str());
}

String htmlEscape(const String& value) {
  String out;
  out.reserve(value.length() + 8);
  for (size_t i = 0; i < value.length(); ++i) {
    const char c = value[i];
    switch (c) {
      case '&': out += F("&amp;"); break;
      case '<': out += F("&lt;"); break;
      case '>': out += F("&gt;"); break;
      case '"': out += F("&quot;"); break;
      case '\'': out += F("&#39;"); break;
      default: out += c;
    }
  }
  return out;
}

String currentSsid() {
  if (state == State::Connected && linkUp) {
    return WiFi.SSID();
  }
  return candidateCount > 0 ? candidates[0].ssid : String();
}

void sendSetupPage(int code, const String& message) {
  String page;
  page.reserve(2200);
  page += F("<!doctype html><html lang=\"de\"><head><meta charset=\"utf-8\">"
            "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">"
            "<title>Kuppel | WLAN</title><style>"
            "body{margin:0;font:16px/1.45 \"Bahnschrift\",\"Trebuchet MS\",sans-serif;background:#eef2ed;color:#192820}"
            "main{max-width:460px;margin:auto;padding:28px 18px}"
            "section{border:1px solid #c8d2cb;background:#fbfcf9;border-radius:6px;padding:22px}"
            "h1{font-size:22px;margin:0 0 6px}p{color:#607168;font-size:14px}"
            "label{display:block;color:#607168;font-size:13px;margin:14px 0 6px}"
            "input{width:100%;box-sizing:border-box;height:46px;border:1px solid #c8d2cb;border-radius:4px;padding:0 12px;font:inherit}"
            "button{margin-top:18px;height:46px;width:100%;border:0;border-radius:4px;background:#267254;color:#fff;font:inherit;font-weight:600}"
            ".msg{color:#a45a17;font-weight:600}"
            "</style></head><body><main><section><h1>WLAN-Zugang</h1>");
  page += state == State::Portal ? F("<p>Einrichtungsmodus: Der Controller ist mit keinem WLAN verbunden.</p>")
                                 : F("<p>Verbunden. Neue Daten werden gespeichert und sofort verwendet.</p>");
  if (message.length() > 0) {
    page += F("<p class=\"msg\" role=\"status\">");
    page += htmlEscape(message);
    page += F("</p>");
  }
  page += F("<form method=\"post\" action=\"/wifi\"><label for=\"ssid\">WLAN-Name (SSID)</label>"
            "<input id=\"ssid\" name=\"ssid\" maxlength=\"32\" required value=\"");
  page += htmlEscape(currentSsid());
  page += F("\"><label for=\"password\">Passwort</label>"
            "<input id=\"password\" name=\"password\" type=\"password\" maxlength=\"63\" autocomplete=\"new-password\">"
            "<button type=\"submit\">Speichern und verbinden</button></form>"
            "<p>Die Daten werden nur auf diesem Geraet gespeichert. Gelingt die Verbindung nicht, "
            "oeffnet der Controller wieder den Einrichtungs-Hotspot.</p></section></main></body></html>");
  web->sendHeader("Cache-Control", "no-store");
  web->send(code, "text/html; charset=utf-8", page);
}

void handleSetupPage() {
  sendSetupPage(200, String());
}

void handleSetupSave() {
  const String ssid = web->arg("ssid");
  const String password = web->arg("password");
  if (ssid.length() == 0 || ssid.length() > 32) {
    sendSetupPage(400, "SSID muss 1 bis 32 Zeichen lang sein.");
    return;
  }
  if (password.length() > 0 && (password.length() < 8 || password.length() > 63)) {
    sendSetupPage(400, "Passwort muss leer sein oder 8 bis 63 Zeichen haben.");
    return;
  }
  Preferences prefs;
  bool saved = prefs.begin(kPrefsNamespace, false);
  if (saved) {
    prefs.putString("ssid", ssid);
    prefs.putString("pass", password);
    // putString() returns 0 for empty strings, so verify by reading back.
    saved = prefs.getString("ssid", "") == ssid && prefs.getString("pass", "") == password;
    prefs.end();
  }
  if (!saved) {
    Serial.println("[wifi] ERROR storing credentials failed");
    sendSetupPage(500, "Speichern fehlgeschlagen.");
    return;
  }
  Serial.printf("[wifi] credentials stored ssid=%s; reconnecting\n", ssid.c_str());
  sendSetupPage(200, String("Gespeichert. Der Controller verbindet sich jetzt mit \"") + ssid + "\" und ist danach unter http://" + kHostname + "/ oder seiner neuen IP erreichbar.");
  applyPending = true;
  applyAtMs = millis();
}
}

namespace WifiLink {
void begin(WebServer& server) {
  web = &server;
  const uint64_t mac = ESP.getEfuseMac();
  char suffix[5];
  snprintf(suffix, sizeof(suffix), "%02X%02X", static_cast<unsigned>((mac >> 32) & 0xFF), static_cast<unsigned>((mac >> 40) & 0xFF));
  apSsid = String("Kuppel-Setup-") + suffix;

  WiFi.persistent(false);
  WiFi.setHostname(kHostname);
  WiFi.setAutoReconnect(true);
  server.on("/wifi", HTTP_GET, handleSetupPage);
  server.on("/wifi", HTTP_POST, handleSetupSave);
  restartConnectionCycle();
}

void loop() {
  const unsigned long now = millis();
  if (applyPending && now - applyAtMs >= kApplyDelayMs) {
    applyPending = false;
    restartConnectionCycle();
    return;
  }
  const bool connected = WiFi.status() == WL_CONNECTED;
  switch (state) {
    case State::Connecting:
      if (connected) {
        state = State::Connected;
        linkUp = true;
        logConnected();
      } else if (now - stateSinceMs >= kConnectTimeoutMs) {
        Serial.printf("[wifi] connect timeout ssid=%s status=%d\n", candidates[candidateIndex].ssid.c_str(), static_cast<int>(WiFi.status()));
        startConnecting(candidateIndex + 1);
      }
      break;
    case State::Connected:
      if (connected) {
        if (!linkUp) {
          linkUp = true;
          logConnected();
        }
      } else if (linkUp) {
        linkUp = false;
        stateSinceMs = now;
        lastReconnectMs = now;
        Serial.println("[wifi] connection lost");
      } else if (now - stateSinceMs >= kLostBeforeRescanMs) {
        Serial.println("[wifi] link down too long; retrying all credentials");
        restartConnectionCycle();
      } else if (now - lastReconnectMs >= kReconnectIntervalMs) {
        lastReconnectMs = now;
        Serial.println("[wifi] reconnect attempt");
        WiFi.reconnect();
      }
      break;
    case State::Portal:
      if (WiFi.softAPgetStationNum() > 0) {
        portalIdleSinceMs = now;
      } else if (candidateCount > 0 && now - portalIdleSinceMs >= kPortalIdleMs) {
        Serial.println("[wifi] setup hotspot idle; retrying stored credentials");
        startConnecting(0);
      }
      break;
  }
}

bool portalActive() {
  return state == State::Portal;
}
}
