# How It Actually Works: Kuppelsteuerung

Dieses Dokument erklaert den belegten Altaufbau und den geplanten ESP32-Aufbau.
Es ist eine Funktions- und Verdrahtungshilfe, aber **keine Freigabe zum Einschalten
des Motors**. Boardrevision, Encoder, RFID-Leser und H-Bruecke muessen vor dem
Anschluss mit den jeweiligen Datenblaettern abgeglichen werden.

## Kurzfassung

| Aufgabe | Bisheriger Aufbau | Geplanter Aufbau |
| --- | --- | --- |
| Bedienung | PC-Software; Teile des alten Treibers fehlen | ASCOM Alpaca und Webpanel ueber WLAN |
| Motorbefehl | K8055N-Signalpfad; Arduino kennt serielle `l`/`r`/`s`-Befehle | ESP32 steuert eine verifizierte H-Bruecke |
| Winkel | Arduino liest Encoder und sendet Serial-Status | ESP32 liest Encoder A/B direkt |
| RFID | Kein fertiger Referenzablauf belegt | RFID markiert Referenzpunkte, Encoder misst dazwischen weiter |
| USB | Flashen/Diagnose und Arduino-Serial | Flashen/Diagnose; nicht Alpaca-Transport |

Der alte PC-Treiber liegt nicht als Quellcode vor. Die Altunterlagen beschreiben
PC-/K8055N- und Arduino-/Serial-Funktionen, belegen aber nicht ihre vollstaendige
gemeinsame Verdrahtung. Die Signalpfade sind deshalb getrennt gezeichnet.

## 1. Bisheriger Aufbau

### Altaufbau in einfachen Worten

1. Die PC-Seite konnte Motor-Steuersignale ueber eine K8055N ausgeben. Die
   K8055N erfasste den Azimut nicht.
2. Separat las Arduino-Firmware den Inkremental-Encoder und berechnete eine
   Position modulo 360 Grad. Serial-Ausgaben mit 19200 Baud enthielten den
   Encoderzaehler (`Z...`) und den Azimut in Zehntelgrad (`A...`).
3. Die Arduino-Firmware kennt `l` (CCW), `r` (CW), `s` (Stop) sowie `0`/`z`
   (Nullsetzen). Ein echtes Goto zur Zielposition ist im Altbestand nicht
   implementiert.
4. Die Arduino-Motorlogik beschreibt getrennte CW-/CCW-Ausgaenge, eine Totzeit
   beim Richtungswechsel und einen 5-Sekunden-Watchdog.
5. Ein fertiger RFID-Referenzablauf und ein vollstaendiger Shutter mit
   Endschalter-/ASCOM-Anbindung sind nicht belegt.

### Alt-Schaltbild: belegte Funktionspfade

```mermaid
flowchart LR
    PC[PC / alte Dome-Software] -->|Motor-Steuersignale| K[K8055N]
    K -.->|PC-Motorpfad: konkrete Verdrahtung vor Ort pruefen| H[H-Bruecke]
    H --> M[Azimutmotor]
    M --> E[Inkremental-Encoder]
    E -->|Impulse| A[Arduino Alt-Firmware]
    A -->|Z... / A... Status| U[USB-Serial, 19200 Baud]
    U -->|l / r / s / 0 / z| A
    A -.->|separater Arduino-Ausgangspfad; Verbindung zum Treiber klaeren| H
```

Die gestrichelten Pfeile markieren eine im Altbestand nicht vollstaendig
verifizierte gemeinsame Schaltung. K8055N-Ausgaenge nicht parallel mit neuen
ESP32-Ausgaengen verbinden. Vor dem Umbau die reale Verdrahtung verfolgen.

Kurz gesagt: PC-Steuersignale und Arduino-Encoder/Serial waren getrennte
Funktionen. Aus den vorhandenen Unterlagen laesst sich nicht sicher behaupten,
dass sie eine einzige durchgaengige PC-zu-Arduino-zu-Motor-Kette bildeten.

## 2. Geplanter ESP32-Aufbau

### ESP32-Ablauf in einfachen Worten

1. ASCOM-Client und Webbrowser sprechen ueber das lokale WLAN mit dem ESP32.
   Spaeter soll der ESP32 Alpaca-HTTP-Endpunkte anbieten; USB bleibt fuer Flashen
   und Logs.
2. Das Webpanel liest Statuszeilen im NDJSON-Format. Anzeige und Alpaca-API
   sollen denselben Controllerzustand verwenden.
3. Der ESP32 liest Encoder A/B und berechnet aus Zaehler, Richtung, Skalierung
   und Offset den laufenden Azimut.
4. Erkennt der RFID-Leser einen bekannten Tag (Nord, Ost, Sued oder West), kann
   die Firmware den Encoderbezug am kalibrierten Referenzpunkt korrigieren.
   Zwischen Tags liefert der Encoder die kontinuierliche Position.
5. Nur nach elektrischer Verifikation darf die Firmware CW/CCW an der H-Bruecke
   schalten. Stop, Richtungswechsel-Totzeit und Watchdog muessen Dauerlauf sowie
   gleichzeitige Aktivierung beider Richtungen verhindern.

### Ziel-Schaltbild

```mermaid
flowchart LR
    PC[ASCOM-Client / Browser] <-->|Alpaca HTTP / Web-Status| AP[WLAN]
    AP <-->|WLAN| ESP[ESP32: API, Web, Bewegungslogik]
    ENC[Encoder A/B] -->|3,3-V-kompatibel| ESP
    RFID[RFID-Leser + vier Referenz-Tags] -->|SPI / Tag-ID| ESP
    ESP -->|CW / CCW, erst nach Hardwarefreigabe| H[Verifizierte H-Bruecke]
    PSU[Separate abgesicherte Motorversorgung] -->|Motorleistung| H
    H --> M[Azimutmotor]
    M --> ENC
    USB[USB / CP2102] <-->|Flashen und Diagnose| ESP
```

Im aktuellen Firmwaregeruest sind Webserver und Webpanel vorhanden. Alpaca-API,
Encoder-/RFID-Treiber und Bewegungsregelung fehlen noch. Der aktuelle Zustand
weist Positionen daher als nicht verfuegbar aus und sperrt Fahrbefehle.

## 3. Vorlaeufiges ESP32-Pinout

Dies ist ein **Entwurf**, nicht die bestaetigte Pinbelegung einer konkreten
Boardrevision und noch nicht in der Firmware konfiguriert.

| Signal | ESP32-Pin | Anschluss / Hinweise |
| --- | --- | --- |
| Encoder A | GPIO 34 | Eingang-only; kein interner Pull-up |
| Encoder B | GPIO 35 | Eingang-only; kein interner Pull-up |
| H-Bruecke CW | GPIO 25 | Erst nach Pruefung von Logik und Inaktivpegel verbinden |
| H-Bruecke CCW | GPIO 32 | Darf nie zeitgleich mit CW aktiv sein |
| RFID SPI SCK | GPIO 18 | MFRC522-Entwurf |
| RFID SPI MISO | GPIO 19 | MFRC522-Entwurf |
| RFID SPI MOSI | GPIO 23 | MFRC522-Entwurf |
| RFID CS / SDA(SS) | GPIO 27 | SPI-Chip-Select, nicht I2C-SDA |
| RFID Reset | GPIO 26 | MFRC522-Entwurf |
| RFID IRQ | Nicht verbunden | Polling-Entwurf |
| Logikmasse | GND | Gemeinsame Masse nur nach Treiber-Datenblatt |

GPIO 34/35 sind nur Eingaenge und haben keine internen Pull-ups. Encoderpegel
muessen maximal 3,3 V betragen. Bei Open-Collector-Ausgaengen externe Pull-ups
nach 3,3 V passend zum Datenblatt verwenden. Niemals 5-V-Signale direkt an
ESP32-GPIOs anschliessen; falls erforderlich Pegelwandler einsetzen. Die
MFRC522-Pins gelten nur bei tatsaechlich passendem 3,3-V-SPI-Leser.

Motorpins 25/32 sind reine Entwurfssignale. Vor Anschluss klaeren: H-Bruecken-
Modell, Wahrheitstabelle, Logikversorgung, Enable/Brake, Motorstrom, aktiver
Pegel und sicherer Reset-/Bootzustand. CW und CCW muessen im Fehlerfall inaktiv
sein. ESP32-GPIOs sind keine Motoranschluesse.

## 4. Verdrahtungsanleitung

### Vorbereitungen

1. DevKit-Revision und Beschriftung mit dessen Schaltplan abgleichen.
2. Encoder-Modell, Versorgung, Ausgangstyp und maximale Spannung ermitteln. Die
   Altunterlagen nennen 2452 Positionsschritte/Umdrehung; klaeren, ob Impulse,
   Flanken oder bereits dekodierte Zaehlschritte gemeint sind.
3. H-Brueckenmodell, Logikpegel, Dauer-/Spitzenstrom, Wahrheitstabelle,
   Enable/Brake und Inaktivpegel beschaffen.
4. RFID-Leser und Schnittstelle verifizieren; Tag-IDs spaeter einzeln den vier
   Richtungen zuordnen.
5. Motorversorgung abklemmen. Der 3V3-Pin des ESP32 ist keine Motorversorgung.

### ESP32, Encoder und RFID

1. ESP32 zunaechst nur per USB anschliessen und Firmware flashen.
2. Encoder A auf GPIO 34 und B auf GPIO 35 fuehren, erst nachdem die Pegel
   nachweislich 3,3-V-kompatibel sind. Encoder-GND verbinden, falls die
   Schnittstelle nicht galvanisch isoliert ist.
3. Bei Open-Collector-Ausgaengen Pull-ups nach 3,3 V nach Datenblatt einsetzen.
   Niemals Pull-ups nach 5 V verwenden.
4. Bei bestaetigtem MFRC522 SPI verbinden: SCK 18, MISO 19, MOSI 23, CS 27,
   Reset 26, dazu passende 3V3- und GND-Versorgung. Anderen Leser neu zuordnen.
5. Encoderleitungen moeglichst paarweise/verdrillt und getrennt von
   Motorleitungen fuehren; Stoerfilter nur passend zur Hardware auslegen.

### H-Bruecke und Motor

1. Bis Inaktivpegel und Enable-Logik bestaetigt sind, GPIO 25/32 nicht
   anschliessen; Motorversorgung bleibt abgeklemmt.
2. Bestaetigen, dass die Treiberlogik 3,3-V-Pegel sicher erkennt. Andernfalls
   Pegelwandler einsetzen. Treiber-Logik und Motorleistung nach Schaltplan
   verdrahten und Motorversorgung passend zum Anlauf-/Blockierstrom absichern.
3. Gemeinsame Masse nur dann herstellen, wenn Treiberkonzept und Datenblatt es
   verlangen. Galvanische Isolation nicht unbeabsichtigt ueberbruecken.
4. CW/CCW nach der Wahrheitstabelle anschliessen. Enable darf beim Boot keinen
   undefinierten Pegel haben, der den Motor startet. Reset, Boot und Fehlerfall
   messen, bevor Motorleistung angeschlossen wird.
5. Erst mit freier Mechanik und erreichbarem Not-Aus einzeln, kurz und mit
   niedriger Energie testen. Bei unerwarteter Richtung sofort abschalten.

**CW und CCW niemals gleichzeitig aktivieren.** Richtungswechsel brauchen
Stop und Totzeit. Netzwerkverlust muss einen sicheren Stop ausloesen. Diese
Firmwarefunktionen sind noch nicht fertig implementiert oder getestet; bis dahin
den Motor nicht ueber den ESP32 betreiben.

## 5. Software aufspielen und verbinden

Voraussetzungen: Python 3, GNU Make und bei Bedarf der CP2102-USB-Treiber.
Windows-PowerShell bringt `make` nicht mit; GNU Make muss separat verfuegbar sein.

1. Aus dem Repository-Root lokale WLAN-Secrets anlegen:

   ```powershell
   Copy-Item firmware/kuppel-alpaca/include/Secrets.example.h firmware/kuppel-alpaca/include/Secrets.h
   ```

2. In `Secrets.h` `DOME_WIFI_SSID` und `DOME_WIFI_PASSWORD` setzen. Die Datei
   ist von Git ausgeschlossen. Nur in einem geschuetzten lokalen WLAN betreiben.
3. Dependencies installieren, Tests ausfuehren und Firmware bauen:

   ```text
   make install
   make test
   make build
   ```

4. COM-Port ermitteln, im Beispiel `COM3` ersetzen und flashen:

   ```powershell
   .\.venv\Scripts\python.exe -m platformio run -d firmware/kuppel-alpaca -e esp32dev -t upload --upload-port COM3
   ```

5. Serielle Diagnose mit 115200 Baud starten:

   ```powershell
   .\.venv\Scripts\python.exe -m platformio device monitor -d firmware/kuppel-alpaca -e esp32dev -b 115200 --port COM3
   ```

6. Die serielle Ausgabe nennt bei WLAN-Verbindung die ESP32-IP. Webpanel:
   `http://<ESP32-IP>/`. USB wird fuer Flashen und Diagnose verwendet, nicht als
   Alpaca-Transport.
7. Build-Artefakte entfernen: `make clean`.

Die aktuelle Firmware bietet noch keine Alpaca-API. Alpaca-Discovery,
Management-/Dome-Endpunkte und echte Hardwarestatuswerte bleiben ausstehende
Implementierungsschritte.

## 6. Checkliste vor Motorbetrieb

- [ ] Boardrevision und Pinout bestaetigt.
- [ ] Encoderpegel, Richtung und effektive Zaehlschritte/Umdrehung gemessen.
- [ ] RFID-Leser, Versorgung, Schnittstelle und Tag-IDs bestaetigt.
- [ ] H-Brueckenmodell, Stromgrenzen, Enable/Brake und Logikpegel dokumentiert.
- [ ] Motorversorgung passend abgesichert; Not-Aus erreichbar.
- [ ] CW/CCW im Boot-, Reset-, Fehler- und Netzwerkausfall sicher inaktiv.
- [ ] Stop, Watchdog, Totzeit, beide Richtungen und Encoder-Wrap-around getestet.
- [ ] RFID-Referenzkorrektur und Alpaca-Fehlerpfade getestet.

Motorbetrieb erst freigeben, wenn Hardware und zugehoerige Firmwaretests
verifiziert sind.
