# TEMPBOX – Firmware (neuer modularer Aufbau)

Dies ist der komplett neu aufgebaute Firmware-Zweig für TEMPBOX. Ziel ist ein kleiner,
modularer Code, der auf dem ESP32-C3 Platz hat und je nach Einsatzzweck einzeln geflasht
werden kann.

## Build-Varianten (jeweils einzeln flashen)

| Build | Ordner | Zweck | Features |
|-------|--------|-------|----------|
| **App** | `firmware/builds/app/` | Mobile TEMPBOX-App | HTTP-API auf Port 80, AHT20 + BMP280, WiFi + Mobile App Code (`tempbox-mobile/`) |
| **Home Assistant** | `firmware/builds/homeassistant/` | Home Assistant via MQTT | MQTT, HA-Discovery, AHT20 + BMP280, WiFi |
| **Matter** | `firmware/builds/matter/` | Matter Bridge für Google Home | Matter-Stack, BLE-Kommissionierung, AHT20 + BMP280, WiFi |

**Wichtig:** Jeder Build wird separat geflasht. Mische nicht mehrere Builds auf einem Gerät,
sonst ist der Speicher auf dem ESP32-C3 überlastet.

## Flashen

1. **Arduino IDE** mit ESP32 Board Support installieren.
2. Board wählen: **ESP32-C3 Dev Module**.
3. `firmware/config.example.h` nach `firmware/config.h` kopieren und eigene Werte eintragen
   (WLAN, ggf. MQTT).
4. Den gewünschten Build-Ordner in der Arduino IDE öffnen:
   - App: `firmware/builds/app/CODE.ino` (darin liegt auch der Mobile-App-Code unter `tempbox-mobile/`)
   - Home Assistant: `firmware/builds/homeassistant/CODE.ino`
   - Matter: `firmware/builds/matter/CODE.ino`
5. Benötigte Bibliotheken über den Bibliotheksverwalter installieren:
   - ArduinoJson
   - Adafruit AHTX0
   - Adafruit BMP280 Library
   - Adafruit Unified Sensor
   - PubSubClient (nur Home Assistant Build)
   - Arduino-ESP32 Matter Bibliothek (nur Matter Build)
6. Auf den ESP32-C3 Supermini flashen.

## Pinbelegung (ESP32-C3 Supermini)

| Komponente | Pin |
|------------|-----|
| AHT20 SDA | GPIO8 |
| AHT20 SCL | GPIO9 |
| BMP280 SDA | GPIO8 |
| BMP280 SCL | GPIO9 |
| BMP280 Adresse | 0x77 |

## API (nur App-Build)

Der ESP32 stellt einen HTTP-Server auf Port 80 bereit:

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

Zusätzlicher Endpunkt:
```
GET http://<ESP32-IP>/health
```

## Home Assistant (nur HA-Build)

Die Sensorwerte werden per MQTT unter `tempbox/state` veröffentlicht. Home Assistant
erkennt das Gerät automatisch via MQTT-Discovery unter dem Prefix `homeassistant`.

## Matter (nur Matter-Build)

Der ESP32-C3 wird als Matter Bridge mit drei Endpunkten sichtbar:
- Temperatur (Temperature Measurement)
- Luftfeuchte (Relative Humidity Measurement)
- Luftdruck (Pressure Measurement)

Nach dem Flashen wird über die serielle Konsole ein QR-Code und ein manueller
Pairing-Code ausgegeben. Damit kann das Gerät in der Google Home App hinzugefügt
werden. BLE wird für die Matter-Kommissionierung verwendet.

## Dateistruktur

```
firmware/
├── config.example.h      Vorlage für config.h (nicht im Git)
├── config.h              Eigene WLAN/MQTT-Werte (gitignored)
├── README.md             Diese Datei
├── builds/
│   ├── app/              App-Build (HTTP-API + Mobile App)
│   │   ├── CODE.ino
│   │   └── tempbox-mobile/   Mobile App (Expo + React Native)
│   ├── homeassistant/    Home Assistant Build (MQTT)
│   │   └── CODE.ino
│   └── matter/           Matter-Build (Matter Bridge für Google Home)
│       └── CODE.ino
```

## Hinweise

- **Speicher:** Der ESP32-C3 hat begrenzten Flash und RAM. Deshalb sind App und Home
  Assistant als separate Builds aufgebaut. Wenn du beides willst, musst du dich für einen
  Build entscheiden oder auf ESP-IDF umsteigen.
- **Matter / Google Home:** Der Matter-Build unter `firmware/builds/matter/` ist als separater Build
  verfügbar. Er benötigt mehr Speicher als der App-Build, deshalb wird er einzeln geflasht.
  Das Matter-Build ist der **direkte Weg** zu Google Home – du brauchst dafür **keine MetaBridge** mehr.
  > **Hinweis:** Für die dauerhafte Nutzung in Google Home benötigst du einen **Matter-Hub**
  > (z. B. Nest Hub 2. Generation, Nest Wifi Pro oder Google TV Streamer). Ohne Hub lässt sich das
  > Gerät zwar einrichten, aber nicht dauerhaft in Google Home verwenden.
