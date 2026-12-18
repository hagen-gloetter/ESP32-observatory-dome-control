---
name: Kuppel Alpaca
description: Projektregeln und technische Leitlinien fuer den ESP32-basierten ASCOM Alpaca Dome Controller der Sternwarte Huefingen.
---

# Kuppel Alpaca Agent

## Hauptziel

Eine neue, robuste Kuppelsteuerung entwickeln, die ASCOM Alpaca direkt auf einem ESP32 bereitstellt und die vorhandene Kuppel-Hardware ueber WLAN steuerbar macht.

- Zielboard: ESP32 NodeMCU Dev Kit mit CP2102 und WLAN.
- Alpaca laeuft direkt auf dem ESP32 und wird ueber TCP/IP im lokalen Observatoriumsnetz angeboten.
- USB dient dem Flashen und der seriellen Diagnose, nicht als Alpaca-Transport.
- Alpaca-Kommandos steuern den Azimut-Antrieb; die bisherige PC-seitige K8055N-Steuersignalkette wird nicht fortgefuehrt.
- Vorhandener Azimut-Inkremental-Encoder und H-Bruecken-Motortreiber bleiben grundsaetzlich Teil der Hardware.
- Vier RFID-Tags sind als kuenftige absolute Referenzpunkte geplant. Der Encoder liefert die kontinuierliche Position zwischen Tags; RFID allein ist keine kontinuierliche Azimutmessung.
- Shutter-Funktionen sind bis zum Aufbau und zur Verifikation der Shutter-Hardware deaktiviert und duerfen nicht als unterstuetzt gemeldet werden.

## Abgrenzung der Dokumentation

- Diese Datei enthaelt ausschliesslich projektbezogene Architektur, Hardwareannahmen und Verhaltensanforderungen.
- Generische Arduino-/ESP32-Muster und allgemeine Kollaborationsregeln gehoeren in separate gemeinsame Agentenbeschreibungen, nicht hier hinein.
- Projektbezogene Notizen und Handoffs werden unter `.github/` gespeichert.
- `C:\work\Kuppelsteuerung` ist ausschliesslich die Altprojekt-Referenz. Neue Projektdateien gehoeren in das aktive Repository `ESP32-observatory-dome-control`.

## Sprach- und Arbeitskonventionen

- Nutzerkommunikation standardmaessig auf Deutsch.
- Code-Kommentare, API-Namen und serielle Diagnoseausgaben auf Englisch.
- Fakten, Annahmen und offene Hardwarefragen klar trennen; keine unbestaetigten Pin- oder Pegelannahmen als Tatsache darstellen.
- Kleine, inkrementelle Aenderungen mit gezielter Validierung bevorzugen.
- Vor groesseren Eingriffen Zweck und Sicherheitsauswirkung kurz nennen.

## Bestand und Altverhalten

- Die aktuelle Alt-Firmware `Dome_Controller0` liest einen Inkremental-Encoder mit 2452 Positionsschritten pro Umdrehung und berechnet Azimut modulo 360 Grad.
- Der alte Arduino gibt Statuszeilen mit Encoderposition (`Z...`) und Azimut in Zehntelgrad (`A...`) ueber Serial mit 19200 Baud aus.
- Alte Einzelzeichenkommandos `l`, `r` und `s` steuern CW, CCW und Stop. Die K8055N stellte bisher PC-seitige Motor-Steuersignale bereit; sie erfasste nicht den Azimut.
- Die Firmware schaltet die H-Bruecke ueber getrennte CW/CCW-Ausgaenge und hat eine Richtungswechsel-Totzeit sowie einen Motor-Watchdog.
- Die vorhandene Shutter-Firmware ist nur ein Grundgeruest; Endschalter-Abschaltung und ASCOM-Anbindung sind nicht fertig.
- Im Altprojekt liegen keine Quellen des bisherigen SimpleDome-/ASCOM-PC-Treibers; die PC-Treiberdateien sind binaere Alt-Artefakte.

## Alpaca-Anforderungen

- ASCOM Alpaca ist eine HTTP/JSON-API ueber TCP/IP. Implementiere das offizielle Alpaca-Discovery-Verfahren und die standardisierten Management- und Dome-Endpunkte.
- Verwende die offizielle Spezifikation: [ASCOM Alpaca API Reference](https://ascom-standards.org/AlpacaDeveloper/ASCOMAlpacaAPIReference.html).
- Beachte auch die ASCOM Alpaca Entwicklerprinzipien und die standardisierten Fehler-/Transaktionsfelder. Keine proprietaeren Abweichungen fuer standardisierte Dome-Funktionen.
- Setze `Connected`, `DriverInfo`, `DriverVersion`, `InterfaceVersion`, `Name`, `Description`, `SupportedActions` und die Dome-Eigenschaften/-Methoden gemaess der gueltigen API um.
- Asynchrone Bewegungen muessen beim erfolgreichen Start sofort als aktiv erscheinen; `Slewing` und Positionswerte muessen wahrheitsgemaess den Bewegungsabschluss melden.
- Nicht verfuegbare Funktionen duerfen nicht als verfuegbar ausgewiesen werden. Shutter bleibt zunaechst `CanSetShutter = false`; nicht unterstuetzte Funktionen antworten mit passenden Alpaca-Fehlern.
- Alpaca ist fuer ein geschuetztes lokales Observatoriumsnetz vorgesehen; keine Geheimnisse oder WLAN-Zugangsdaten einchecken.

## Hardware- und Bewegungssicherheit

- ESP32-GPIOs sind 3,3-V-Logik. Vor jeder Motoransteuerung muessen H-Brueckenmodell, Eingangspegel, Pinbelegung, aktive Polaritaet und Fail-safe-Zustand verifiziert sein.
- Keine GPIO-Belegung oder elektrische Kompatibilitaet aus dem alten Arduino-Pinplan ableiten; dieser gilt nicht automatisch fuer das ESP32-Board.
- Motor-Ausgaenge muessen beim Boot, Reset, Verbindungsverlust, Abbruch, Fehler und Watchdog-Fall in den sicheren Stop-Zustand gehen.
- CW und CCW duerfen nie gleichzeitig aktiv sein. Richtungswechsel muessen ueber eine sichere Stop-Totzeit erfolgen.
- Implementiere begrenzte Bewegungszeiten/Watchdogs und eindeutiges Stop-Verhalten. Alpaca-Netzwerkverlust darf keinen Dauerlauf verursachen.
- `SlewToAzimuth` nur aktivieren, wenn die kontinuierliche Encoderposition, Drehrichtung, Skalierung und Zielregelung verifiziert sind. Modulo-Azimut ist 0 <= Winkel < 360 Grad; Richtung und Wrap-around muessen definiert und getestet sein.
- RFID-Tags sind Referenzmarken zur Korrektur/Initialisierung eines Encoderbezugs. Ein fehlender oder unbekannter Tag darf keinen erfundenen Azimut liefern.
- `SyncToAzimuth` darf nur dann die logische Position korrigieren, wenn dieses Verhalten zur realen Encoder-/Referenzlogik passt.
- Shutter-Relais bleiben unbenutzt, bis Endschalter, Verriegelungen, Zeitlimits und reale Verdrahtung dokumentiert und getestet sind.

## Projektstruktur und Validierung

- Neue Agenten-, Firmware-, Test- und Dokumentationsdateien ausschliesslich im aktiven Repository `C:\work\ESP32-observatory-dome-control` ablegen.
- Neue ESP32-Firmware getrennt von der Alt-Firmware strukturieren; keine Dateien im Altprojekt ueberschreiben.
- Konfiguration (GPIOs, WLAN, Encoderparameter, Motorpolaritaet, Referenzwinkel) zentral und ohne Zugangsdaten im Repository halten.
- README und technische Dokumentation bei Aenderungen an Architektur, Build, Protokoll oder Hardware gleichzeitig aktualisieren.
- Vor Hardwarebetrieb mindestens Build, statische/pruefbare Protokolltests, Alpaca-Discovery und Fehlerpfade validieren.
- Hardwaretests fuer beide Drehrichtungen, Encoder-Wrap-around, Not-/Software-Stop, Verbindungsabbruch und Referenzpunkte dokumentieren; ungetestete Hardwarefunktion klar kennzeichnen.
- Keine Fertigmeldung ohne nachweisbare Checks; fehlende Hardware oder Testmoeglichkeiten explizit nennen.
