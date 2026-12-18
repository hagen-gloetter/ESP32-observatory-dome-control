# How It Actually Works: Kuppelsteuerung

Dieses Dokument erklaert den belegten Altaufbau und den geplanten ESP32-Aufbau.
Es ist eine Funktions- und Verdrahtungshilfe, aber **keine Freigabe zum Einschalten
des Motors**. Boardrevision, Encoder, RFID-Leser und H-Bruecke muessen vor dem
Anschluss mit den jeweiligen Datenblaettern abgeglichen werden.

## Kurzfassung

| Aufgabe | Bisheriger Aufbau | Geplanter Aufbau |
| --- | --- | --- |
| Bedienung | PC-Software; Teile des alten Treibers fehlen | ASCOM Alpaca und Webpanel ueber WLAN |
| Motorbefehl | K8055N Enable/Richtung -> Arduino -> CW/CCW; zusaetzlich serielle `l`/`r`/`s` | ESP32 steuert einen verifizierten Motortreiber |
| Winkel | Arduino liest Encoder A/B/Index und sendet Serial-Status | ESP32 liest Encoder A/B/Index direkt |
| RFID | Kein fertiger Referenzablauf belegt | RFID markiert Referenzpunkte, Encoder misst dazwischen weiter |
| USB | Flashen/Diagnose und Arduino-Serial | Flashen/Diagnose; nicht Alpaca-Transport |

Der alte PC-Treiber liegt nicht als Quellcode vor. Die folgenden Aussagen zum
Altaufbau stammen aus dem Arduino-Quellcode (`Dome_Controller0`, Version
20160808). Ob die reale Verdrahtung vor Ort diesem Code entspricht, ist nicht
belegt und vor dem Umbau zu pruefen.

## 1. Bisheriger Aufbau

### Altaufbau in einfachen Worten

1. Die PC-Seite gibt ueber die K8055N zwei Digitalsignale aus: Out1 = Motor
   Enable, Out2 = Richtung. Beide gehen laut `IO_Defines.h` low-aktiv auf
   Arduino-Eingaenge (`drivePinEn`, `drivePinDir`).
2. Der Arduino setzt Enable/Richtung auf getrennte Ausgaenge `ctrlPinR` (CW,
   rechts) und `ctrlPinL` (CCW, links) um. Die Richtungszuordnung ist per
   `AzDrive_setup(true)` invertiert.
3. Der Arduino liest den Inkremental-Encoder (A, B, Index) per Polling. Jede
   A/B-Flanke zaehlt (4x-Dekodierung); 2452 dekodierte Schritte entsprechen
   einer Kuppelumdrehung. Serial-Ausgaben mit 19200 Baud enthalten den
   Zaehler (`Z...`) und den Azimut in Zehntelgrad (`A...`).
4. Das low-aktive Index-Signal sowie die Kommandos `0`/`z` setzen den Zaehler
   auf 0. Azimut 0 ist damit die Index-/Reset-Position, kein Nordbezug.
5. Serielle Kommandos: `l` = CCW, `r` = CW, `s` = Stop. Ein Goto zur
   Zielposition ist im Altbestand nicht implementiert (`2Do Goto`).
6. Der Arduino gibt die Encodersignale als Echo oder als synthetisiertes
   Quadratursignal (0,5-Grad-Raster, 720 Flanken/Umdrehung, per Jumper
   waehlbar) fuer den PC-seitigen ASCOM-Treiber aus. Welcher Eingang dieses
   Signal empfing, ist nicht dokumentiert.
7. Ein fertiger RFID-Referenzablauf und ein vollstaendiger Shutter mit
   Endschalter-/ASCOM-Anbindung sind nicht belegt.

### Alt-Schaltbild laut Arduino-Quellcode

```mermaid
flowchart LR
    PC[PC / alte Dome-Software] -->|USB| K[K8055N]
    K -->|Out1 Enable, Out2 Richtung, low-aktiv| A[Arduino Alt-Firmware]
    A -->|ctrlPinR CW / ctrlPinL CCW| D[Motortreiber: FU oder H-Bruecke?]
    D --> M[Azimutmotor]
    M --> E[Inkremental-Encoder A/B/Index]
    E -->|A, B, Index| A
    A -.->|Encoder-Echo oder Synthese; Empfaenger unklar| PC
    A <-->|Z... / A... Status; l / r / s / 0 / z| U[USB-Serial, 19200 Baud]
```

Gestrichelt: im Code vorhanden, Gegenstelle nicht belegt. K8055N-Ausgaenge
nicht parallel mit neuen ESP32-Ausgaengen verbinden.

### Motortreiber: offene Frage

Die Altunterlagen nennen ein H-Brueckenmodul. Der Quellcode-Header sagt
dagegen: "FU interface ok, YE=CW (Rechts, FU Rev), GN=CCW (Links, FU Fwd)".
FU steht vermutlich (~75 %) fuer Frequenzumrichter mit Fwd/Rev-Steuereingaengen.
Das aendert die Anschaltung grundlegend: FU-Steuereingaenge arbeiten oft mit
12/24 V und brauchen Relais oder Optokoppler statt direkter GPIO-Verbindung.
Treibertyp, Klemmenbelegung und Aderfarben (YE/GN) vor Ort feststellen.

### Altverhalten, das nicht uebernommen werden darf

- Die "Totzeit" beim Richtungswechsel ist nur ein Loop-Durchlauf (wenige
  Millisekunden) mit beiden Ausgaengen aus. Fuer einen traegen Kuppelantrieb
  braucht der ESP32 eine definierte, konfigurierbare Stillstandszeit.
- Der 5-s-Motor-Watchdog gilt nur fuer serielle `l`/`r`-Kommandos. Ein ueber die
  K8055N gestarteter Lauf hatte keine Zeitbegrenzung.
- Die Watchdog-Abfrage `driveWDTtimeout < millis()` ist nicht ueberlaufsicher.
- Der Encoder wird gepollt (Loop mit `delay(2)` und Serial-Ausgaben); schnelle
  Flanken koennen verloren gehen. Der ESP32 sollte A/B per Hardware-Zaehler
  (PCNT) mit 4x-Dekodierung erfassen, damit die Skalierung 2452/Umdrehung gilt.

### Altdaten zur Uebernahme

Azimut im Altcode: `A = encoderPos * 3600 / 2452` (Zehntelgrad, Festkomma).

32 vermessene Halterpositionen (Encoderwerte, Messung 2016-01-09, `Dome.h`),
Abstand im Mittel ~76,6 Schritte = 2452 / 32. Die Positionsauswertung
verschiebt den Zaehler um `MOUNTOFFSET - MountPosition[0]` = 802 - 51:

```text
  51,  123,  209,  282,  354,  439,  512,  584,  669,  741,
 815,  900,  973, 1061, 1146, 1214, 1280, 1353, 1427, 1511,
1583, 1656, 1740, 1813, 1886, 1972, 2044, 2115, 2201, 2274,
2346, 2430
```

Die Werte beziehen sich auf den alten Index-Nullpunkt und sind nur gueltig,
wenn Encoder, Index und Mechanik unveraendert bleiben. Sie koennen beim
Hardwaretest die Skalierung pruefen, ersetzen aber keine RFID-Referenz.

Nicht uebernommen werden: LCD-Code, Encoder-Echo/-Synthese fuer den alten
PC-Treiber, der Due-spezifische Radius-Quadraturzaehler (`R...`) und das
Shutter-Grundgeruest (Shutter-Ausgabe zeigt im Altcode faelschlich `driveEn`).

## 2. Geplanter ESP32-Aufbau

### ESP32-Ablauf in einfachen Worten

1. ASCOM-Client und Webbrowser sprechen ueber das lokale WLAN mit dem ESP32.
   Spaeter soll der ESP32 Alpaca-HTTP-Endpunkte anbieten; USB bleibt fuer Flashen
   und Logs.
2. Das Webpanel liest Statuszeilen im NDJSON-Format. Anzeige und Alpaca-API
   sollen denselben Controllerzustand verwenden.
3. Der ESP32 liest Encoder A/B/Index und berechnet aus Zaehler, Richtung,
   Skalierung und Offset den laufenden Azimut.
4. Erkennt der RFID-Leser einen bekannten Tag (Nord, Ost, Sued oder West), kann
   die Firmware den Encoderbezug am kalibrierten Referenzpunkt korrigieren.
   Zwischen Tags liefert der Encoder die kontinuierliche Position.
5. Nur nach elektrischer Verifikation darf die Firmware CW/CCW am Motortreiber
   schalten. Stop, Richtungswechsel-Totzeit und Watchdog muessen Dauerlauf sowie
   gleichzeitige Aktivierung beider Richtungen verhindern.

### Ziel-Schaltbild

```mermaid
flowchart LR
    PC[ASCOM-Client / Browser] <-->|Alpaca HTTP / Web-Status| AP[WLAN]
    AP <-->|WLAN| ESP[ESP32: API, Web, Bewegungslogik]
    ENC[Encoder A/B/Index] -->|3,3-V-kompatibel| ESP
    RFID[RFID-Leser + vier Referenz-Tags] -->|SPI / Tag-ID| ESP
    ESP -->|CW / CCW, erst nach Hardwarefreigabe| H[Verifizierter Motortreiber]
    PSU[Separate abgesicherte Motorversorgung] -->|Motorleistung| H
    H --> M[Azimutmotor]
    M --> ENC
    USB[USB / CP2102] <-->|Flashen und Diagnose| ESP
```

Im aktuellen Firmwaregeruest sind Webserver und Webpanel vorhanden. Alpaca-API,
Encoder-/RFID-Treiber und Bewegungsregelung fehlen noch. Der aktuelle Zustand
weist Positionen daher als nicht verfuegbar aus und sperrt Fahrbefehle; das
Webpanel deaktiviert den Fahrbefehl, solange `motionAllowed` false ist.

## 3. Vorlaeufiges ESP32-Pinout

Dies ist ein **Entwurf**, nicht die bestaetigte Pinbelegung einer konkreten
Boardrevision und noch nicht in der Firmware konfiguriert.

| Signal | ESP32-Pin | Anschluss / Hinweise |
| --- | --- | --- |
| Encoder A | GPIO 34 | Eingang-only; kein interner Pull-up |
| Encoder B | GPIO 35 | Eingang-only; kein interner Pull-up |
| Encoder Index | GPIO 33 | Im Altcode low-aktiv mit Pull-up; interner Pull-up moeglich |
| Motor CW | GPIO 25 | Erst nach Pruefung von Logik und Inaktivpegel verbinden |
| Motor CCW | GPIO 32 | Darf nie zeitgleich mit CW aktiv sein |
| RFID SPI SCK | GPIO 18 | MFRC522-Entwurf |
| RFID SPI MISO | GPIO 19 | MFRC522-Entwurf |
| RFID SPI MOSI | GPIO 23 | MFRC522-Entwurf |
| RFID CS / SDA(SS) | GPIO 27 | SPI-Chip-Select, nicht I2C-SDA |
| RFID Reset | GPIO 26 | MFRC522-Entwurf |
| RFID IRQ | Nicht verbunden | Polling-Entwurf |
| Logikmasse | GND | Gemeinsame Masse nur nach Treiber-Datenblatt |

GPIO 34/35 sind nur Eingaenge und haben keine internen Pull-ups. GPIO 36/39
sind fuer Encodersignale bewusst nicht vorgesehen: Laut ESP32-Errata koennen
dort beim Einschalten von ADC/WLAN kurze Stoerpegel auftreten. Encoderpegel
muessen maximal 3,3 V betragen. Bei Open-Collector-Ausgaengen externe Pull-ups
nach 3,3 V passend zum Datenblatt verwenden. Niemals 5-V-Signale direkt an
ESP32-GPIOs anschliessen; falls erforderlich Pegelwandler einsetzen. Die
MFRC522-Pins gelten nur bei tatsaechlich passendem 3,3-V-SPI-Leser.

Motorpins 25/32 sind reine Entwurfssignale. Sie sind beim Boot und Reset
hochohmig; externe Widerstaende muessen die Treibereingaenge dann auf den
inaktiven Pegel ziehen. Vor Anschluss klaeren: Treibertyp (H-Bruecke oder
Frequenzumrichter, siehe Abschnitt 1), Wahrheitstabelle, Logik-/Steuerspannung,
Enable/Brake, Motorstrom, aktiver Pegel und sicherer Reset-/Bootzustand. CW und
CCW muessen im Fehlerfall inaktiv sein. ESP32-GPIOs sind keine Motoranschluesse.

## 4. Verdrahtungsanleitung

### Vorbereitungen

1. DevKit-Revision und Beschriftung mit dessen Schaltplan abgleichen.
2. Encoder-Modell, Versorgung, Ausgangstyp und maximale Spannung ermitteln.
   Laut Altcode sind 2452 Schritte pro Kuppelumdrehung nach 4x-Dekodierung
   (jede A/B-Flanke) gezaehlt, also 613 Quadraturperioden. Am realen Aufbau
   mit einer vollen Umdrehung bestaetigen; ebenso, ob der Index genau einmal
   pro Kuppelumdrehung kommt.
3. Motortreiber (H-Bruecke oder Frequenzumrichter), Steuerspannung,
   Dauer-/Spitzenstrom, Wahrheitstabelle, Enable/Brake und Inaktivpegel
   beschaffen.
4. RFID-Leser und Schnittstelle verifizieren; Tag-IDs spaeter einzeln den vier
   Richtungen zuordnen.
5. Motorversorgung abklemmen. Der 3V3-Pin des ESP32 ist keine Motorversorgung.

### ESP32, Encoder und RFID

1. ESP32 zunaechst nur per USB anschliessen und Firmware flashen.
2. Encoder A auf GPIO 34, B auf GPIO 35 und Index auf GPIO 33 fuehren, erst
   nachdem die Pegel nachweislich 3,3-V-kompatibel sind. Encoder-GND
   verbinden, falls die Schnittstelle nicht galvanisch isoliert ist.
3. Bei Open-Collector-Ausgaengen Pull-ups nach 3,3 V nach Datenblatt einsetzen.
   Niemals Pull-ups nach 5 V verwenden.
4. Bei bestaetigtem MFRC522 SPI verbinden: SCK 18, MISO 19, MOSI 23, CS 27,
   Reset 26, dazu passende 3V3- und GND-Versorgung. Anderen Leser neu zuordnen.
5. Encoderleitungen moeglichst paarweise/verdrillt und getrennt von
   Motorleitungen fuehren; Stoerfilter nur passend zur Hardware auslegen.

### Motortreiber und Motor

1. Bis Inaktivpegel und Enable-Logik bestaetigt sind, GPIO 25/32 nicht
   anschliessen; Motorversorgung bleibt abgeklemmt.
2. Bestaetigen, dass die Treiberlogik 3,3-V-Pegel sicher erkennt. Andernfalls
   Pegelwandler, Optokoppler oder Relais einsetzen (bei Frequenzumrichtern mit
   12/24-V-Steuereingaengen zwingend). Treiber-Logik und Motorleistung nach
   Schaltplan verdrahten und Motorversorgung passend zum Anlauf-/Blockierstrom
   absichern.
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

1. WLAN-Zugangsdaten einmal pro Rechner in
   `%USERPROFILE%\.kuppel-alpaca\wifi.ini` eintragen (`[wifi]`, `ssid`,
   `password`, optional `ap_password`). Der erste Build legt eine leere Vorlage
   an. Die Datei liegt ausserhalb des Repositorys.
2. Alternativ oder spaeter: Findet der ESP32 kein WLAN, oeffnet er den
   Einrichtungs-Hotspot `Kuppel-Setup-XXXX`; Zugangsdaten dort unter
   `http://192.168.4.1/wifi` eintragen. Details im README, Abschnitt
   "WLAN konfigurieren". Nur in einem geschuetzten lokalen WLAN betreiben.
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
- [ ] Encoderpegel, Richtung, Index und effektive Zaehlschritte/Umdrehung gemessen.
- [ ] RFID-Leser, Versorgung, Schnittstelle und Tag-IDs bestaetigt.
- [ ] Motortreibertyp (H-Bruecke/FU), Stromgrenzen, Enable/Brake und Steuerpegel dokumentiert.
- [ ] Motorversorgung passend abgesichert; Not-Aus erreichbar.
- [ ] CW/CCW im Boot-, Reset-, Fehler- und Netzwerkausfall sicher inaktiv.
- [ ] Stop, Watchdog, Totzeit, beide Richtungen und Encoder-Wrap-around getestet.
- [ ] RFID-Referenzkorrektur und Alpaca-Fehlerpfade getestet.

Motorbetrieb erst freigeben, wenn Hardware und zugehoerige Firmwaretests
verifiziert sind.
