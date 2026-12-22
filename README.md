# TEMPBOX

ESP32-C3 Temperaturstation mit AHT20 (Temperatur & Luftfeuchtigkeit) und BMP280 (Luftdruck), mit mobiler App (Expo + React Native), optionaler Home-Assistant-Anbindung via MQTT und Matter-Anbindung für Google Home.

Der ESP32-C3 hat begrenzten Speicher. Deshalb gibt es **drei separate Firmware-Builds** – jeder wird einzeln geflasht:

| Build | Wofür | Was ist drin |
|-------|-------|--------------|
| **App** | Mobile TEMPBOX-App | HTTP-API auf Port 80, AHT20 + BMP280, WiFi |
| **Home Assistant** | Home Assistant via MQTT | MQTT, HA-Discovery, AHT20 + BMP280, WiFi |
| **Matter** | Matter Bridge für Google Home | Matter-Stack, BLE-Kommissionierung, AHT20 + BMP280, WiFi |

> **Wichtig für Google Home:** Das Matter-Build ist der **direkte Weg** zu Google Home. Du brauchst dafür **keine MetaBridge** mehr – flashe einfach das Matter-Build direkt auf den ESP32-C3.
> 
> > **Hinweis:** Für die dauerhafte Nutzung in Google Home benötigst du einen **Matter-Hub** (z. B. Nest Hub 2. Generation, Nest Wifi Pro oder Google TV Streamer). Ohne Hub lässt sich das Gerät zwar einrichten, aber nicht dauerhaft in Google Home verwenden.

---

## Projektstruktur

```
TEMPBOX/
├── firmware/
│   ├── config.example.h      Vorlage für config.h (WLAN + MQTT)
│   ├── README.md             Firmware-Dokumentation (Details)
│   └── builds/
│       ├── app/              App-Build: HTTP-API + Mobile App Code
│       │   ├── CODE.ino
│       │   └── tempbox-mobile/   Mobile App (Expo + React Native)
│       │           ├── App.tsx
│       │           ├── src/
│       │           ├── package.json
│       │           └── ...
│       ├── homeassistant/    Home Assistant Build (MQTT)
│       │   └── CODE.ino
│       └── matter/           Matter-Build (Matter Bridge für Google Home)
│           └── CODE.ino
├── docs/                     Architektur, Hardware, Verkabelung
├── release/                  Fertige Android-APK
├── .vscode/                  ESP32-IntelliSense-Konfiguration
└── README.md                 Diese Datei
```

---

## Schnellstart (Schritt für Schritt)

### 1. Konfiguration anlegen

Kopiere `firmware/config.example.h` nach `firmware/config.h` und trage deine WLAN-Zugangsdaten ein (SSID, Passwort). Optional: Statische IP und MQTT-Broker eintragen (nur für Home Assistant Build).

### 2. ESP32-C3 flashen

Wähle **einen** der drei Builds und flashe ihn auf den ESP32-C3 Supermini.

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

#### Variante C: Für Matter / Google Home

1. Öffne `firmware/builds/matter/CODE.ino` in der Arduino IDE.
2. Board: **ESP32-C3 Dev Module**.
3. Bibliotheken installieren:
   - ArduinoJson
   - Adafruit AHTX0
   - Adafruit BMP280 Library
   - Adafruit Unified Sensor
   - Arduino-ESP32 Matter Bibliothek
4. Auf den ESP32-C3 flashen.

Nach dem Flashen wird über die serielle Konsole ein QR-Code und ein manueller Pairing-Code ausgegeben. Damit kann das Gerät in der Google Home App hinzugefügt werden. BLE wird für die Matter-Kommissionierung verwendet.

Die drei Matter-Endpunkte sind:
- Temperatur (Temperature Measurement)
- Luftfeuchte (Relative Humidity Measurement)
- Luftdruck (Pressure Measurement)

> **Wichtig:** Flashe nie mehrere Builds gleichzeitig auf einen ESP32-C3. Der Speicher reicht nicht für mehrere Builds auf einmal.

### 3. Mobile App installieren (nur bei Variante A)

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
- Stattdessen gibt es jetzt drei saubere, getrennte Builds unter `firmware/builds/`: App, Home Assistant und Matter.
- Der Mobile-App-Code liegt zusammen mit dem App-Firmware-Build unter `firmware/builds/app/tempbox-mobile/`.

---

## Google Home über Matter (direkt)

Das Matter-Build unter `firmware/builds/matter/` ist der direkte Weg zu Google Home. Du brauchst dafür **keine MetaBridge** mehr – flashe einfach das Matter-Build direkt auf den ESP32-C3.

Nach dem Flashen wird über die serielle Konsole ein QR-Code und ein manueller Pairing-Code ausgegeben. Damit kann das Gerät in der Google Home App hinzugefügt werden. BLE wird für die Matter-Kommissionierung verwendet.

Die drei Matter-Endpunkte sind:
- Temperatur (Temperature Measurement)
- Luftfeuchte (Relative Humidity Measurement)
- Luftdruck (Pressure Measurement)

> **Hinweis:** Für die dauerhafte Nutzung in Google Home benötigst du einen **Matter-Hub** (z. B. Nest Hub 2. Generation, Nest Wifi Pro oder Google TV Streamer). Ohne Hub lässt sich das Gerät zwar einrichten, aber nicht dauerhaft in Google Home verwenden.

## Lizenz

MIT
