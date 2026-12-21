# TEMPBOX

ESP32-C3 Temperaturstation mit AHT20 (Temperatur & Luftfeuchtigkeit) und BMP280 (Luftdruck), mit mobiler App (Expo + React Native) und optionaler Home-Assistant-Anbindung via MQTT.

Der ESP32-C3 hat begrenzten Speicher. Deshalb gibt es **zwei separate Firmware-Builds** – jeder wird einzeln geflasht:

| Build | Wofür | Was ist drin |
|-------|-------|--------------|
| **App** | Mobile TEMPBOX-App | HTTP-API auf Port 80, AHT20 + BMP280, WiFi |
| **Home Assistant** | Home Assistant via MQTT | MQTT, HA-Discovery, AHT20 + BMP280, WiFi |

---

## Projektstruktur

```
TEMPBOX/
├── firmware/
│   ├── config.example.h      Vorlage für config.h (WLAN + MQTT)
│   ├── README.md             Firmware-Dokumentation
│   └── builds/
│       ├── app/              App-Build: HTTP-API + Mobile App Code
│       │   ├── CODE.ino
│       │   └── tempbox-mobile/   Mobile App (Expo + React Native)
│       │           ├── App.tsx
│       │           ├── src/
│       │           ├── package.json
│       │           └── ...
│       └── homeassistant/    Home Assistant Build (MQTT)
│           └── CODE.ino
├── docs/                     Architektur, Hardware, Verkabelung
├── release/                  Fertige Android-APK
├── .vscode/                  ESP32-IntelliSense-Konfiguration
└── README.md                 Diese Datei
```

---

## Schnellstart (Schritt für Schritt)

### Schritt 1: Konfiguration anlegen

1. Kopiere `firmware/config.example.h` nach `firmware/config.h`.
2. Trage deine WLAN-Zugangsdaten ein (SSID, Passwort).
3. Optional: Statische IP und MQTT-Broker eintragen (nur für Home Assistant Build).

### Schritt 2: ESP32-C3 flashen

Wähle **einen** der beiden Builds und flashe ihn auf den ESP32-C3 Supermini.

#### Variante A: Für die mobile App (empfohlen)

1. Öffne `firmware/builds/app/CODE.ino` in der Arduino IDE.
2. Board: **ESP32-C3 Dev Module**.
3. Bibliotheken installieren (Bibliotheksverwalter):
   - ArduinoJson
   - Adafruit AHTX0
   - Adafruit BMP280 Library
   - Adafruit Unified Sensor
4. Auf den ESP32-C3 flashen.

Der ESP32 stellt dann eine HTTP-API bereit:
```
GET http://<ESP32-IP>/
```
Antwort:
```json
{
  "temp": 23.5,
  "humidity": 45.2,
  "pressure": 1013.2
}
```

#### Variante B: Für Home Assistant

1. Öffne `firmware/builds/homeassistant/CODE.ino` in der Arduino IDE.
2. Board: **ESP32-C3 Dev Module**.
3. Bibliotheken installieren:
   - ArduinoJson
   - PubSubClient
   - Adafruit AHTX0
   - Adafruit BMP280 Library
   - Adafruit Unified Sensor
4. MQTT-Broker in `config.h` eintragen.
5. Auf den ESP32-C3 flashen.

Die Sensorwerte werden per MQTT unter `tempbox/state` veröffentlicht. Home Assistant erkennt das Gerät automatisch via MQTT-Discovery.

> **Wichtig:** Flashe nie beide Builds gleichzeitig auf einen ESP32-C3. Der Speicher reicht nicht für beides auf einmal.

### Schritt 3: Mobile App installieren (nur bei Variante A)

Die App liegt unter `firmware/builds/app/tempbox-mobile/`.

```bash
cd firmware/builds/app/tempbox-mobile
npm install
npm start
```

Scanne den QR-Code mit der Expo Go App auf deinem Smartphone. Smartphone und ESP32 müssen im selben WLAN sein.

In der App unter **Einstellungen** trägst du die IP-Adresse des ESP32 ein (z. B. `http://192.168.178.100/`). Danach zeigt die Live-Ansicht Temperatur, Luftfeuchte und Luftdruck an.

#### Android APK bauen

```bash
cd firmware/builds/app/tempbox-mobile
npm run apk:release
```

Die fertige APK landet unter `release/tempbox-release.apk`.

---

## Pinbelegung (ESP32-C3 Supermini)

| Komponente | Pin |
|------------|-----|
| AHT20 SDA | GPIO8 |
| AHT20 SCL | GPIO9 |
| BMP280 SDA | GPIO8 |
| BMP280 SCL | GPIO9 |
| BMP280 I2C-Adresse | 0x77 |

---

## Was wurde geändert (gegenüber dem alten Code)

- Der alte, gemischte Sketch unter `firmware/CODE/` wurde entfernt.
- Der alte `legacy/` Ordner wurde entfernt.
- Stattdessen gibt es jetzt zwei saubere, getrennte Builds unter `firmware/builds/`.
- Der Mobile-App-Code liegt zusammen mit dem App-Firmware-Build unter `firmware/builds/app/tempbox-mobile/`.

---

## Geplante Erweiterungen

- **Matter-Build:** Separater Build für direkte Google-Home-Einbindung (benötigt mehr Speicher, daher als eigener Build geplant).
- **MetaBridge:** Über den App-Build kann MetaBridge die HTTP-API abfragen und an Google Home weiterleiten.

## Lizenz

MIT
