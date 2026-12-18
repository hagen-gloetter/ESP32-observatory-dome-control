# ESP32 Observatory Dome Control

Firmwaregrundlage fuer einen ASCOM-Alpaca-Kuppelcontroller auf einem ESP32-DevKit
mit CP2102 und WLAN. Neue Projektdateien gehoeren in dieses Repository; das alte
Verzeichnis `C:\work\Kuppelsteuerung` dient nur als Referenz.

## Projektstatus und Sicherheit

Der ESP32-Webserver liefert ein responsives Bedienpanel und Statusdatensaetze als
NDJSON unter `/api/status.ndjson` (`application/x-ndjson`). Die Oberfläche zeigt
Azimut, Richtung, Zielwinkel und die letzte RFID-Referenz und nimmt einen
manuellen Zielwinkel entgegen. Der Fahrbefehl bleibt deaktiviert, solange der
Status `motionAllowed: false` meldet. Faellt das WLAN aus, versucht die Firmware
alle 30 s eine Neuverbindung, ohne die Hauptschleife zu blockieren.

Die Encoder-, RFID-, Alpaca- und Motorsteuerung ist noch nicht fertig integriert.
Statuswerte werden deshalb nicht erfunden und Motorbewegungen sind gesperrt.
Die vorgeschlagenen GPIOs unten sind ein Planungs-Pinout, keine Freigabe zum
Anschluss oder Betrieb. Motorversorgung und Motortreiber bis zur Verifikation von
Board, Datenblatt, Pegeln und Fail-safe-Verhalten getrennt lassen.

## Hardware

### Benötigte Baugruppen

- ESP32 DevKit mit CP2102 und USB-Datenkabel.
- Azimut-Inkrementalgeber mit A/B- und Index-Ausgang. Laut Alt-Firmware ergeben
  2452 Schritte nach 4x-Dekodierung (jede A/B-Flanke) eine Kuppelumdrehung;
  der low-aktive Index setzt den Zaehler auf 0. Am realen Aufbau bestaetigen.
- Motortreiber, dessen Steuerspannung, Stromgrenzen, Enable-Verhalten und
  Eingangslogik zum Motor passen. Die Altunterlagen nennen eine H-Bruecke, der
  Altcode eine FU-Schnittstelle (vermutlich Frequenzumrichter, Fwd/Rev). Typ und
  Modell sind zu bestaetigen; Details in `documentation/how-it-actually-works.md`.
- RFID-Leser und vier eindeutig zugeordnete Tags (Nord, Ost, Sued, West). Die
  folgende SPI-Zuordnung passt als Entwurf zu einem MFRC522; Lesermodell und
  Tag-IDs muessen vor der Integration festgelegt werden.
- Separate, passend abgesicherte Motorversorgung. Motor nicht aus dem 3V3-Pin
  des ESP32 speisen.
- Gemeinsame Signalmasse zwischen ESP32, Encoder und nicht galvanisch isoliertem
  Motortreiber, sofern dessen Datenblatt dies verlangt.

### Vorläufiges Pinout

| Funktion | ESP32-Pin | Anschluss / Hinweise |
| --- | --- | --- |
| Encoder Kanal A | GPIO 34 | Eingang-only; Signal muss ESP32-kompatibel, maximal 3,3 V sein |
| Encoder Kanal B | GPIO 35 | Eingang-only; externe Pull-ups nach 3,3 V, falls Open-Collector-Ausgang |
| Encoder Index | GPIO 33 | Low-aktiv laut Altcode; interner Pull-up moeglich, Pegel maximal 3,3 V |
| Motor Richtung CW | GPIO 25 | Nur an verifizierten Treiber-Logikeingang anschliessen |
| Motor Richtung CCW | GPIO 32 | Nur an verifizierten Treiber-Logikeingang anschliessen |
| RFID SPI SCK | GPIO 18 | MFRC522 SPI-Takt |
| RFID SPI MISO | GPIO 19 | MFRC522 SPI-Daten zum ESP32 |
| RFID SPI MOSI | GPIO 23 | MFRC522 SPI-Daten zum Leser |
| RFID Chip Select (SDA/SS) | GPIO 27 | MFRC522 SPI-Auswahl, nicht I2C-SDA |
| RFID Reset | GPIO 26 | MFRC522 Reset |
| RFID IRQ | Nicht belegt | Polling-Entwurf; nur nach Firmwareintegration anschliessen |
| Logikversorgung | 3V3 / GND | Leser und Encoder nur gemaess deren Datenblaettern versorgen |

Das Pinout vermeidet die ueblichen ESP32-Bootstrap-GPIOs fuer die genannten
Signale. Trotzdem muessen Boardrevision und DevKit-Schaltplan geprueft werden.
GPIO34/35 sind nur Eingaenge und haben keine internen Pull-ups. Niemals
5-V-Encoder- oder Treibersignale direkt an ESP32-GPIOs legen; geeignete
Pegelwandler, Open-Collector-Beschaltung und Stoerunterdrueckung nach Datenblatt
vorsehen. Lange Encoderleitungen paarweise/verdrillt fuehren und gegen
Motorstoerungen schuetzen.

Die GPIOs fuer CW/CCW sind Entwurfssignale. Keine Verbindung zum Motor herstellen,
bevor geklaert ist, welche Pegel den Treiber aktivieren, wie beide Eingaenge beim
Boot sicher inaktiv bleiben und ob Enable/Brake zusaetzlich erforderlich ist.
CW und CCW duerfen niemals gleichzeitig aktiv sein. Die Firmware setzt diese
Pinbelegung derzeit noch nicht um.

### Verdrahtungsreihenfolge

1. ESP32 nur per USB anschliessen und Boardmodell sowie Pinbeschriftung anhand des
   Schaltplans verifizieren.
2. RFID-Leser ohne Motor anschliessen: SPI-Leitungen, CS, Reset, 3V3 und GND.
   Versorgung und Logikpegel des konkreten Lesers pruefen; 5-V-Module nicht ohne
   Pegelpruefung verwenden.
3. Encoder A/B/Index und GND anschliessen. Ausgangspegel mit Datenblatt oder Messung
   bestaetigen. Bei 5-V-Ausgaengen einen geeigneten Pegelwandler verwenden.
4. Signalmasse und Treiber-Eingangslogik nach deren Datenblatt verifizieren.
   Motorversorgung bleibt dabei abgeklemmt; CW/CCW-Pins vorerst nicht verbinden.
5. Erst nach Software- und Hardwaretests Motorversorgung mit Sicherung,
   Not-Aus-Moeglichkeit und mechanisch freier Kuppel anschliessen. Richtung,
   Stop, Watchdog und Verbindungsabbruch einzeln mit niedriger Energie testen.
6. RFID-Tags einzeln erfassen und ihre IDs den vier Referenzrichtungen zuordnen.
   RFID dient der Referenzkorrektur, nicht der kontinuierlichen Winkelmessung.

## Software einrichten

### Voraussetzungen

- Python 3.
- GNU Make. Unter Windows muss `make` separat installiert sein (z. B. ueber
  MSYS2 oder Git Bash mit passendem Make-Paket). PowerShell allein stellt Make
  nicht bereit.
- USB-Treiber fuer den CP2102, falls Windows den seriellen Port nicht erkennt.

### WLAN konfigurieren

Zugangsdaten liegen nie im Repository. Es gibt zwei Wege, die sich ergaenzen:

**A) Einmal pro Rechner (Build-Zeit).** Der Build liest
`%USERPROFILE%\.kuppel-alpaca\wifi.ini` (Linux/macOS: `~/.kuppel-alpaca/wifi.ini`).
Fehlt die Datei, legt der erste Build eine leere Vorlage an und warnt:

```ini
[wifi]
ssid = MeinObservatoriumsWLAN
password = MeinPasswort
# Optional, mindestens 8 Zeichen: Passwort des Einrichtungs-Hotspots.
ap_password =
```

Umgebungsvariablen `DOME_WIFI_SSID`, `DOME_WIFI_PASSWORD` und
`DOME_AP_PASSWORD` haben Vorrang vor der Datei; `DOME_WIFI_FILE` waehlt einen
anderen Dateipfad. Das Skript `firmware/kuppel-alpaca/scripts/pio_wifi_credentials.py`
erzeugt daraus `WifiBuildConfig.h` im Build-Verzeichnis `.pio/` (nicht versioniert).
Ungueltige Laengen (SSID > 32 Byte, Passwort nicht 8 bis 63 Zeichen) brechen den
Build ab.

**B) Am Geraet aendern (Einrichtungs-Hotspot).** Der ESP32 versucht zuerst die
am Geraet gespeicherten Daten, dann die Build-Daten aus A. Gelingt keine
Verbindung innerhalb von je 20 s, oeffnet er den WPA2-Hotspot
`Kuppel-Setup-XXXX`. Nach dem Verbinden oeffnet sich die Einrichtungsseite
automatisch, sonst `http://192.168.4.1/wifi` aufrufen. Die dort eingegebenen
Daten werden im Flash (NVS) gespeichert und bleiben bei erneutem Flashen
erhalten. Im normalen Betrieb ist dieselbe Seite unter `http://<ESP32-IP>/wifi`
erreichbar, etwa um ein neues Router-Passwort vorab einzutragen.

- Hotspot-Passwort: `ap_password` aus A. Ist keines gesetzt, erzeugt das Geraet
  einmalig ein zufaelliges Passwort, speichert es und gibt es beim Oeffnen des
  Hotspots seriell aus (`[wifi] setup hotspot ssid=... password=...`). Ein
  offener Hotspot wird nie gestartet. Fuer den Betrieb ohne USB-Zugang daher
  `ap_password` setzen.
- Ohne verbundenen Client schliesst der Hotspot nach 5 min und die Firmware
  versucht die bekannten Zugangsdaten erneut (z. B. wenn der Router nach einem
  Stromausfall langsamer startet).
- Bei Verbindungsverlust versucht die Firmware alle 30 s eine Neuverbindung;
  nach 3 min ohne Verbindung durchlaeuft sie alle Zugangsdaten erneut und
  oeffnet danach den Hotspot.
- Die Seite `/wifi` ist im lokalen Netz ohne Anmeldung erreichbar. Das passt
  nur zu einem geschuetzten Observatoriumsnetz.

### Installieren und bauen

Alle Make-Befehle aus dem Repository-Root ausfuehren:

```text
make install
make test
make build
```

`install` erzeugt `.venv` und installiert PlatformIO samt Projektpaketen.
`test` fuehrt die hostseitigen Web-/Sicherheits-Vertragstests aus. `build`
kompiliert die Umgebung `esp32dev`; Artefakte landen unter
`firmware/kuppel-alpaca/.pio/`.

### Flashen und serielle Diagnose

ESP32 per USB anschliessen, den COM-Port ermitteln und das Board im Flash-Modus
starten, falls das DevKit dies verlangt. Dann aus dem Repository-Root:

```powershell
.\.venv\Scripts\python.exe -m platformio run -d firmware/kuppel-alpaca -e esp32dev -t upload --upload-port COM3
.\.venv\Scripts\python.exe -m platformio device monitor -d firmware/kuppel-alpaca -e esp32dev -b 115200 --port COM3
```

`COM3` durch den tatsaechlichen Port ersetzen. USB wird zum Flashen und fuer
Diagnose verwendet; die vorgesehene Alpaca-Verbindung laeuft spaeter ueber WLAN.
Nach erfolgreicher WLAN-Verbindung gibt die serielle Ausgabe die ESP32-IP aus
(`[wifi] connected ... ip=...`); das Webpanel ist dann unter
`http://<ESP32-IP>/` erreichbar.

### Bereinigen

```text
make clean
```

Das entfernt die von PlatformIO erzeugten Build-Artefakte, nicht `.venv`, WLAN-
Zugangsdaten oder Quelldateien.

## Verzeichnisstruktur

- `documentation/how-it-actually-works.md`: Alt-/Zielaufbau, Blockschaltbilder,
  vorlaeufiges Pinout und Verdrahtungsanleitung.
- `firmware/kuppel-alpaca/src/`: ESP32-Webserver, WLAN-Verwaltung mit
  Einrichtungs-Hotspot und eingebettete Oberfläche.
- `firmware/kuppel-alpaca/include/`: Hardwarekonfiguration und Modulschnittstellen.
- `firmware/kuppel-alpaca/scripts/`: Build-Skript fuer lokale WLAN-Zugangsdaten.
- `firmware/kuppel-alpaca/platformio.ini`: Board, Framework und Bibliotheken.
- `tests/`: hostseitige Vertrags- und Sicherheitsprüfungen.
- `.github/agents/kuppel-alpaca.agent.md`: projektspezifische Entwicklungsregeln.

## Noch offene Inbetriebnahme

- Exaktes Encoder- und RFID-Lesermodell sowie die vier RFID-Tag-IDs festlegen.
- Motortreibertyp (H-Bruecke oder Frequenzumrichter) und Modell, Steuerpegel,
  Motorstrom, Enable/Brake und sichere Inaktivpegel dokumentieren.
- Entwurfs-Pinout gegen reale Boardrevision und Verdrahtung pruefen und danach
  erst in `HardwareConfig.h`/Firmware implementieren.
- Encoder-Skalierung und Drehrichtung messen; danach Alpaca-Dome-Endpunkte,
  RFID-Referenzkorrektur, Watchdog und Bewegungsregelung implementieren und
  testen. Aktuell ist noch keine Alpaca-API oder Motorfahrt freigegeben.
