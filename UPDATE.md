# TEMPBOX – Update-Paket

Dieses Repository enthält alles für ein eigenständiges TEMPBOX-Update:

| Teil | Ort | Zweck |
|------|-----|-------|
| Firmware App-Build | `firmware/builds/app/CODE.ino` | HTTP-API für die Mobile App |
| Firmware Home Assistant Build | `firmware/builds/homeassistant/CODE.ino` | MQTT + HA-Discovery |
| Mobile App | `firmware/builds/app/tempbox-mobile/` | Expo + React Native App |
| Konfiguration | `firmware/config.example.h` | WLAN + MQTT Werte (selbst ausfüllen) |

## Vollständige Anleitung

Alle Schritte zum Flashen der Firmware, Installieren der App und Verbinden mit dem ESP32 finden sich in der **[Haupt-README](./README.md)** unter „Schnellstart (Schritt für Schritt)“.

## Wichtige Hinweise

- **Jeder Firmware-Build wird separat geflasht** – nie beide gleichzeitig, da der ESP32-C3-Speicher sonst überlastet wird.
- **`firmware/config.example.h` → `firmware/config.h` kopieren** und eigene WLAN-Werte eintragen, bevor du flashst.
- Die Mobile App spricht die HTTP-API des App-Builds an (`GET http://<ESP32-IP>/`).
