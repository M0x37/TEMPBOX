# TEMPBOX – Komplett-Update-Paket (Firmware + Mobile App)

Dieses Paket enthält alles, was du für ein eigenständiges TEMPBOX-Update brauchst:
die ESP32-C3 Firmware (in zwei separaten Builds) und die mobile Expo/React-Native-App.

Du flashst **immer nur einen Firmware-Build** auf den ESP32-C3. Welchen, entscheidest du
je nachdem, wie du die Sensordaten nutzen willst.

---

## 1. Firmware – zwei Build-Varianten (jeweils einzeln flashen)

| Build | Ordner | Wofür | Was ist drin | Was ist raus |
|-------|--------|-------|--------------|--------------|
| **App** | `firmware/builds/app/` | Mobile TEMPBOX-App | WiFi, AHT20 + BMP280, HTTP-Server Port 80 (`GET /`, `GET /health`) | MQTT, Matter, Home Assistant |
| **Home Assistant** | `firmware/builds/homeassistant/` | Home Assistant via MQTT | WiFi, AHT20 + BMP280, MQTT, HA-Discovery, Publish alle 2 Min | WebServer, Matter |

### Warum getrennt?
Der ESP32-C3 hat begrenzten Flash- und RAM-Speicher. Wenn du die App nutzen willst, flashst du den **App-Build** – der ist klein und lässt Raum für die HTTP-API. Wenn du Home Assistant nutzen willst, flashst du den **HA-Build** – der ist auf MQTT optimiert und verzichtet auf den WebServer. Beide gleichzeitig in einem Sketch wären zu groß für den C3.

### Flashen (Arduino IDE)

1. Board: **ESP32-C3 Dev Module**
2. `firmware/config.example.h` → `firmware/config.h` kopieren, eigene WLAN- (und ggf. MQTT-)Werte eintragen
3. Den gewünschten Build öffnen:
   - App: `firmware/builds/app/CODE.ino`
   - Home Assistant: `firmware/builds/homeassistant/CODE.ino`
4. Bibliotheken installieren (Bibliotheksverwalter):
   - ArduinoJson
   - Adafruit AHTX0
   - Adafruit BMP280 Library
   - Adafruit Unified Sensor
   - PubSubClient (nur Home Assistant Build)
5. Auf den ESP32-C3 Supermini flashen

### Pinbelegung (ESP32-C3 Supermini)

| Komponente | Pin |
|------------|-----|
| AHT20 SDA | GPIO8 |
| AHT20 SCL | GPIO9 |
| BMP280 SDA | GPIO8 |
| BMP280 SCL | GPIO9 |
| BMP280 Adresse | 0x77 |

### API (nur App-Build)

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

Zusätzlich:
```
GET http://<ESP32-IP>/health
```

---

## 2. Mobile App (Expo + React Native)

Die App lebt unter `firmware/builds/app/tempbox-mobile/` und spricht die HTTP-API des ESP32 ab.

### Ordnerstruktur

```
firmware/builds/app/tempbox-mobile/
├── App.tsx           Haupt-App (Live, Verlauf, Einstellungen)
├── src/
│   ├── api.ts        HTTP-Abfrage der Sensorwerte
│   ├── storage.ts    Lokale Einstellungen + Verlauf (AsyncStorage)
│   └── api.test.ts   Tests für die API-Schicht
├── package.json      Expo 57, React Native 0.86, TypeScript
├── app.json          Expo-Konfiguration
├── eas.json          EAS Build-Konfiguration
└── scripts/          Android-Build-Skripte
```

### Funktionen

- **Live-Ansicht:** Aktuelle Temperatur (°C), Luftfeuchte (%), Luftdruck (hPa) mit Zeitstempel
- **Verlauf:** Gespeicherte Messhistorie mit Zeit und Datum
- **Einstellungen:** Geräteadresse (z. B. `http://192.168.178.100/`) und Aktualisierungsintervall (2–60 Sekunden)
- Automatisches Polling im eingestellten Intervall

### Installieren & Starten

```bash
cd firmware/builds/app/tempbox-mobile
npm install
npm start          # Expo Go auf dem Smartphone
```

### Android APK bauen

```bash
cd firmware/builds/app/tempbox-mobile
npm run apk:release
```

Die fertige APK landet unter `release/tempbox-release.apk`.

---

## 3. Vollständiges Update – Schritt für Schritt

So bringst du TEMPBOX auf den neuesten Stand:

### Schritt A: ESP32-C3 flashen (Firmware)

1. `firmware/config.example.h` → `firmware/config.h` kopieren
2. WLAN-Zugangsdaten in `config.h` eintragen
3. Entweder `firmware/builds/app/CODE.ino` (für die App) **oder** `firmware/builds/homeassistant/CODE.ino` (für Home Assistant) in der Arduino IDE öffnen
4. Board: ESP32-C3 Dev Module, Bibliotheken installieren, flashen

### Schritt B: Mobile App installieren

```bash
cd firmware/builds/app/tempbox-mobile
npm install
npm start
```

Dann mit Expo Go scannen oder als APK bauen:

```bash
npm run apk:release
```

### Schritt C: App mit dem ESP32 verbinden

In der App unter **Einstellungen** die IP-Adresse des ESP32 eintragen (z. B. `http://192.168.178.100/`), speichern – die Live-Ansicht zeigt sofort die Sensordaten.

---

## 4. Was wurde entfernt?

Die alten Code-Varianten wurden entfernt:
- `firmware/CODE/` (alter einzelner Sketch mit HTTP + MQTT gemischt)
- `firmware/legacy/` (alte Skizzen)

Stattdessen gibt es jetzt nur noch die zwei sauberen, getrennten Builds unter `firmware/builds/`.

---

## 5. Geplante Erweiterungen (später)

- **Matter-Build:** Ein separater Matter-Build für direkte Google-Home-Einbindung (benötigt mehr Speicher, daher als eigener Build geplant)
- **MetaBridge:** Über den App-Build kann MetaBridge die HTTP-API abfragen und an Google Home weiterleiten
