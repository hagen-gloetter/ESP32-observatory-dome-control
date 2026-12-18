---
name: Arduino Development Patterns
description: Wiederverwendbare Muster fuer Arduino und ESP32-Entwicklung.
---

# Arduino Common Development Patterns

## Geltungsbereich
Diese Datei ist Arduino-generisch und projektuebergreifend wiederverwendbar.
Keine projektlokalen Pfade, exakten Zielpunkte oder Board-spezifischen Credentials hier speichern.
Board-Properties (GPIO-Nummern, LED-Pins) koennen als Muster dokumentiert sein.

## Knowledge Storage Policy
- Projekt-Memories und projektspezifische Notizen nur unter `.github/` dokumentieren.
- Fuer dieses Projekt die 3-Level-Notes-Struktur nutzen:
  - `.github/notes/partner-profile/`
  - `.github/notes/common-development-arduino/`
  - `.github/notes/arduino-wifi-connect/`
- Externe Memory-Ablagen nicht als primaere Quelle fuer projektrelevantes Wissen verwenden.

## Schnellindex
- Build- und Umgebungs-Muster (Arduino IDE, arduino-cli)
- Header- und Inkludestrategie
- Timing-Muster (millis-sichere Intervall-Logik)
- Fehlerbehandlung und Graceful Exits
- Ressourcen-Freigabe (WiFi, HTTP, Memory)
- Serial-Logging und Debugging
- Power-Management-Muster
- Copy-Paste-sichere Polling und Retries

## Build- und Umgebungs-Muster

### Lokale Referenzpfade (allgemein)
- Arduino-relevante Referenzverzeichnisse liegen lokal unter `~/arduino/`.
- Typische Referenzpfade:
  - `~/arduino/arduino-1.8.19`
  - `~/arduino/Plantcare`
  - `~/arduino/esp-idf`

ESP-IDF-Navigation in VS Code:
- Fuer Source-Navigation/Symbolsuche `~/arduino/esp-idf` ueber `browse.path` indexieren.
- Diese Indexierung nur fuer Navigation nutzen, nicht als globale Compile-Include-Erweiterung fuer Arduino-Sketches.

### Arduino IDE Setup
Konfigurationen minimal und wiederholbar halten:
- Board-Klasse neu verifizieren nach ersten Flash (z.B. ESP32 Dev Module, WEMOS D1)
- Baud-Rate konsistent dokumentieren (z.B. 115200)
- Upload-Speed angepasst an Board, nicht aggressiv erhoeht (erhoeht Fehlerquote)
- Bei ESP32 gilt: `WiFi.h` und `HTTPClient.h` kommen aus "esp32 by Espressif Systems" (Board-Package), nicht aus einer separaten Library-Installation.

### Board-Package als Bibliotheksquelle (ESP32)
Wenn `fatal error: HTTPClient.h: No such file or directory` auftritt:
1. In der Arduino IDE "esp32 by Espressif Systems" im Boards Manager installieren/aktualisieren.
2. Board auf ESP32-Klasse stellen (z.B. ESP32 Dev Module).
3. Danach erneut verifizieren.

Hinweis: `HTTPClient.h` ist Teil des ESP32-Core-Pakets.

### arduino-cli Build
Fuer reproduzierbare Builds ausserhalb der IDE:
```bash
arduino-cli compile --fqbn <board-fqbn> <sketch>.ino
arduino-cli upload -p <port> --fqbn <board-fqbn> <sketch>.ino
```

Wenn `arduino-cli` lokal fehlt (`Exit Code 127`):
- CLI ist nicht installiert oder nicht im PATH.
- Dann IDE-Verify/Upload als primaere Validierung verwenden.

FQBN-Beispiele (immer gegen Referenzdoku validieren):
- `esp32:esp32:esp32` (ESP32 Dev Module)
- `arduino:avr:uno` (Arduino UNO)
- `arduino:samd:mkr1000` (Arduino MKR1000)

Verify vor Upload fuer schnelle Fehleridentifikation.

## Timing-Muster (millis-sichere Intervalle)

### Problem: unbegrenzter Polling oder Delay-Blocken
Falsch:
```cpp
delay(TEST_INTERVAL_MS);  // Blockiert, keine parallelen Tasks moeglich
performWiFiTest();
```

### Loesung: Non-blocking Interval-Check
Richtig:
```cpp
unsigned long lastEventTime_ms = 0;
const unsigned long INTERVAL_MS = 60000;

void loop() {
  unsigned long currentTime = millis();
  unsigned long elapsed = currentTime - lastEventTime_ms;
  
  // Mit Wrap-Around-Schutz (millis rollt nach ~49 Tagen ueber):
  if (elapsed >= INTERVAL_MS || currentTime < lastEventTime_ms) {
    lastEventTime_ms = currentTime;
    performEvent();
  }
  
  delay(100);  // CPU-Ersparnisse, kein Blocking
}
```

### Erklaerung der Wrap-Around-Guard
Nach ~4.2 Wochen laeuft `millis()` von 2^32-1 auf 0 zurueck. Diese Bedingung erkennt:
- Normale Zeit: `elapsed >= INTERVAL_MS` ist wahr
- Nach Wrap: `currentTime < lastEventTime_ms` ist wahr (neue Zeit < alte Zeit)

## Fehlerbehandlung und Graceful Exit

### Ploetzliches Abbrechen vermeiden
Falsch:
```cpp
if (!WiFi.connected()) {
  // ... kein cleanup ...
  return;  // HTTP-Handle bleibt offen
}
```

Richtig:
```cpp
if (!WiFi.connected()) {
  Serial.println("WiFi connection failed, cleaning up...");
  logTestResult(testStart, -1, 0);  // Log Fehler
  cleanupResources();               // Garantiertes Cleanup
  return;                           // Jetzt sicher
}
```

### Cleanup-Funktion-Pattern
```cpp
void cleanupResources() {
  http.end();                    // HTTP-Handle freigeben
  WiFi.disconnect(true);         // Modem ausschalten
  digitalWrite(LED_BUILTIN, LOW); // LED aus
}
```

## Ressourcen-Freigabe

### HTTP-Requests
Immer `http.end()` aufrufen, auch bei Fehler:
```cpp
HTTPClient http;
http.setConnectTimeout(5000);
http.setTimeout(5000);

if (http.begin(URL)) {
  int code = http.GET();
  // ... handle code ...
  http.end();  // <-- IMMER
} else {
  Serial.println("begin() failed");
}
```

### WiFi Modem
Nach WiFi-Nutzung explizit Modem ausschalten:
```cpp
WiFi.disconnect(true);  // true = Modem power-down
```

Stromsparen (typisch):
- WiFi ON, verbunden: 20-80mA
- WiFi disconnected aber ON: 20-50mA
- WiFi OFF (`disconnect(true)`): 3-5mA
- Deep Sleep (RTC only): <0.15mA

### Pin-States
Nach Programmfinish oder Error robuste Zustaende setzen:
```cpp
digitalWrite(LED_BUILTIN, LOW);  // LED aus = sicherer Default
```

## Serial-Logging und Debugging

### Log-Struktur
Strukturiertes, grep-freundliches Format:
```cpp
Serial.println("\n--- Test #1 gestartet ---");
Serial.printf("Startzeit: %lu ms\n", startTime);
Serial.printf("HTTP Code: %d\n", httpCode);
Serial.printf("Response Time: %lu ms\n", responseTime);
Serial.println("Status: SUCCESS\n");
```

Nicht: Stream-artig oder unstrukturiert durcheinander.

### Serial-Baud-Rate konsistent
Dokumentieren und in Code + Monitor abgleichen:
```cpp
Serial.begin(115200);  // <-- immer sichtbar
```

Serial Monitor im IDE: rechts unten Baud-Rate einstellen.

### Debug-Ausgabe im sicheren Kontext
In Callbacks (z.B. `WiFiEvent()`) ist Serial möglich, aber:
- State-Zugriff muss thread-safe sein (volatile Flags)
- Avoid lange Operationen (sperrt ISR)
- Mutex-Patterns fuer komplexere Sync (ähnlich BUG-06 im Plantcare-Projekt)

## Power-Management-Muster

### WiFi-Modem nach Test abschalten
```cpp
void performWiFiTest() {
  // ... WiFi-Verbindung, HTTP GET ...
  
  WiFi.disconnect(true);  // Modem explizit ausschalten
}
```

### Tiefere Power-Sparen-Strategien (Optional)
Für lang laufende Tests (Tage/Wochen):
```cpp
// nach TEST_INTERVAL_MS * 1000 Tests tief schlafen
uint32_t sleepSecounds = 10 * 60;  // 10 Minuten
ESP.deepSleep(sleepSeconds * 1000000);  // in Microseconds
```

Warnung: Nach deepSleep wacht Board auf mit setup() Neustart.

## Polling und Retries (Copy-Paste-sichere Pattern)

### WiFi-Verbindungsversuch mit Maximalschranke
```cpp
int attempts = 0;
const int MAX_ATTEMPTS = 20;  // 20 * 500ms = 10s Timeout

while (WiFi.status() != WL_CONNECTED && attempts < MAX_ATTEMPTS) {
  delay(500);
  Serial.print(".");
  attempts++;
}

if (WiFi.status() != WL_CONNECTED) {
  Serial.println(" [TIMEOUT]");
  // ... error handling ...
  return;
}
Serial.println(" [OK]");
```

Niemals unbegrenzter while-Loop ohne Abbruch!

### HTTP GET mit Timeout-Konfiguration
```cpp
HTTPClient http;
http.setConnectTimeout(5000);    // 5s
http.setTimeout(5000);            // 5s

if (http.begin(URL)) {
  int code = http.GET();
  if (code > 0) {
    Serial.printf("HTTP %d\n", code);
  } else {
    Serial.printf("HTTP Error: %s\n", http.errorToString(code).c_str());
  }
  http.end();
}
```

## Arduino.h vs spezifische Board-Header
Immer `#include <Arduino.h>` zuerst, dann spezifische:
```cpp
#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
```

Nicht `#include <esp32/something>` direkt, ausser fuer Board-spezifische Register.

## IntelliSense Include-Path Hygiene (VS Code)

### Problem
Zu breite Include-Pfade wie `${env:HOME}/.arduino15/packages/**` koennen IntelliSense in interne Toolchain-Header leiten. Das erzeugt falsche rote Wellenlinien (z.B. `../hal.h`).

### Pattern
- Include-Pfade auf den aktiven Core begrenzen:
  - `~/.arduino15/packages/esp32/hardware/esp32/<version>/cores/esp32/**`
  - `~/.arduino15/packages/esp32/hardware/esp32/<version>/variants/**`
  - `~/.arduino15/packages/esp32/hardware/esp32/<version>/libraries/**`
- Fuer ESP32-Dependencies aus `Arduino.h`, `WiFi.h`, `HTTPClient.h` zusaetzlich IDF-Lib-Roots eintragen:
  - `~/.arduino15/packages/esp32/tools/esp32-libs/<version>/include/**`
  - `~/.arduino15/packages/esp32/tools/esp32-libs/<version>/dio_qspi/include/**`
  - `~/.arduino15/packages/esp32/tools/esp32-libs/<version>/qio_qspi/include/**`
  - `~/.arduino15/packages/esp32/tools/esp32-libs/<version>/include/freertos/FreeRTOS-Kernel/portable/xtensa/include`
  - `~/.arduino15/packages/esp32/tools/esp32-libs/<version>/include/freertos/FreeRTOS-Kernel/portable/xtensa/include/freertos`
- `compilerPath` auf den passenden ESP32-Compiler setzen (nicht System-GCC).
- In `.vscode/settings.json` keinen self-referential `C_Cpp.default.configurationProvider` setzen; sonst ignoriert cpptools teils lokale Pfadkorrekturen.

### Erwartetes Ergebnis
Falsche Dependency-Warnungen in Arduino-Headern verschwinden, ohne den Sketch-Code anzufassen.

### Bekannte Kette bei wiederkehrenden Wellenlinien
Typische Reihenfolge der fehlenden Dependencies bei unvollstaendigen Includes:
`freertos/FreeRTOS.h` -> `soc/soc_caps.h` -> `esp_netif_types.h` -> `sdkconfig.h` -> `portmacro.h`.
Wenn diese Reihenfolge auftritt, fehlen i.d.R. esp32-libs Include-Roots und/oder die expliziten FreeRTOS-Portable-Pfade.

## Globale Variablen: main loop Ownership
- Hauptschleife (`loop()`) ist Eigentümer aller globalen Variablen.
- Callbacks / ISRs können höchstens `volatile` Flags setzen.
- Komplexe Datenstrukturen: Mutex-Protected oder nur aus `loop()` lesen.

## Validation und Unit-Testing

### Serial-Output Validation
Nach jedem Feature-Zykelus:
- Serial Monitor mit korrekt gesetzter Baud-Rate öffnen
- Starten und erwartete Ausgabe (Startup-Log, Zyklen-Log) prüfen
- Typische Fehlersuche: falsche SSID, DNS-Fehler, HTTP-Timeouts

### Lokale Simulation (ohne echtes Board)
Mit `arduino-cli` Compile-Check durchführen. Nicht alle Fehler fangen sich, aber Typos und Syntax.

### Test-Checklist
- [ ] Code kompiliert (Verify)
- [ ] Upload erfolgreich
- [ ] Serial Monitor zeigt Startup-Meldung
- [ ] Erstes Test-Zyklus lädt erwartete Werte (SSID, URL, Interval)
- [ ] LED (falls vorhanden) zeigt Status
- [ ] Nach ~N Test-Zyklen: keine Memory-Leaks (RAM nicht belegt)

