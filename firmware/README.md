# TEMPBOX – Firmware (neuer modularer Aufbau)

Dies ist der komplett neu aufgebaute Firmware-Zweig für TEMPBOX. Ziel ist ein kleiner,
modularer Code, der auf dem ESP32-C3 Platz hat und je nach Einsatzzweck einzeln geflasht
werden kann.

## Build-Varianten (jeweils einzeln flashen)

| Build | Ordner | Zweck | Features |
|-------|--------|-------|----------|
| **App** | `firmware/builds/app/` | Mobile TEMPBOX-App | HTTP-API auf Port 80, AHT20 + BMP280, WiFi + Mobile App Code (`tempbox-mobile/`) |
| **Home Assistant** | `firmware/builds/homeassistant/` | Home Assistant via MQTT | MQTT, HA-Discovery, AHT20 + BMP280, WiFi |

**Wichtig:** Jeder Build wird separat geflasht. Mische nicht beide Builds auf einem Gerät,
sonst ist der Speicher auf dem ESP32-C3 überlastet.

## Flashen

1. **Arduino IDE** mit ESP32 Board Support installieren.
2. Board wählen: **ESP32-C3 Dev Module**.
3. `firmware/config.example.h` nach `firmware/config.h` kopieren und eigene Werte eintragen
   (WLAN, ggf. MQTT).
4. Den gewünschten Build-Ordner in der Arduino IDE öffnen:
   - App: `firmware/builds/app/CODE.ino` (darin liegt auch der Mobile-App-Code unter `tempbox-mobile/`)
   - Home Assistant: `firmware/builds/homeassistant/CODE.ino`
5. Benötigte Bibliotheken über den Bibliotheksverwalter installieren:
   - ArduinoJson
   - Adafruit AHTX0
   - Adafruit BMP280 Library
   - Adafruit Unified Sensor
   - PubSubClient (nur Home Assistant Build)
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

## Dateistruktur

```
firmware/
├── config.example.h      Vorlage für config.h (nicht im Git)
├── config.h              Eigene WLAN/MQTT-Werte (gitignored)
├── README.md             Diese Datei
├── builds/
│   ├── app/              App-only Build (HTTP-API + Mobile App)
│   │   ├── CODE.ino
│   │   └── tempbox-mobile/   Mobile App (Expo + React Native)
│   └── homeassistant/    Home Assistant Build (MQTT)
│       └── CODE.ino
```

## Hinweise

- **Speicher:** Der ESP32-C3 hat begrenzten Flash und RAM. Deshalb sind App und Home
  Assistant als separate Builds aufgebaut. Wenn du beides willst, musst du dich für einen
  Build entscheiden oder auf ESP-IDF umsteigen.
- **Matter:** Eine Matter-Integration ist geplant, erfordert jedoch deutlich mehr Speicher
  und wird als separater Build oder späterer Schritt umgesetzt.
- **MetaBridge:** Falls du TEMPBOX über MetaBridge an Google Home anbinden möchtest,
  verwende den App-Build und lasse MetaBridge die HTTP-API abfragen.
