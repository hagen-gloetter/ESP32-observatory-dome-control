#pragma once

#include <WebServer.h>

// Wi-Fi link supervision with a setup hotspot fallback.
// Credential order: stored on device (NVS, set via setup page), then build
// credentials from the local wifi.ini/environment. If none connects, the
// device opens a password-protected setup hotspot with captive portal.
namespace WifiLink {
void begin(WebServer& server);
void loop();
bool portalActive();
}
