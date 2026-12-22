// =============================================================================
// TEMPBOX – Firmware (App-Only Build)
// =============================================================================
// Dieser Build ist für die Nutzung mit der mobilen TEMPBOX-App (HTTP-API).
// Es gibt kein MQTT, keinen Matter-Stack und kein Home Assistant.
// Damit bleibt der Code klein und passt problemlos auf den ESP32-C3.
//
// Flashen:
//   1. config.example.h nach config.h kopieren und eigene Werte eintragen
//   2. Board: ESP32-C3 Dev Module
//   3. Diesen Sketch auf den ESP32-C3 Supermini flashen
//
// Die App fragt GET http://<ESP32-IP>/ alle 5 Sekunden ab.
// =============================================================================

#define TEMPBOX_BUILD_APP

// --- Includes ----------------------------------------------------------------
#include <ArduinoJson.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <WebServer.h>
#include <Wire.h>
#include <Adafruit_AHTX0.h>
#include <Adafruit_BMP280.h>

#include "../config.h"

// --- Konfiguration aus config.h ---------------------------------------------
const char* WIFI_SSID     = TEMPBOX_WIFI_SSID;
const char* WIFI_PASSWORD = TEMPBOX_WIFI_PASSWORD;
const bool  USE_STATIC_IP = TEMPBOX_USE_STATIC_IP;

IPAddress localIP(TEMPBOX_IP_ADDRESS);
IPAddress gateway(TEMPBOX_GATEWAY);
IPAddress subnet(TEMPBOX_SUBNET);
IPAddress dns(TEMPBOX_DNS);

// --- Sensoren ----------------------------------------------------------------
Adafruit_AHTX0 aht;
Adafruit_BMP280 bmp;

// --- HTTP-Server (Port 80) ---------------------------------------------------
WebServer server(80);

// --- Zustandsvariablen -------------------------------------------------------
unsigned long lastWifiCheck   = 0;
unsigned long lastSensorRead  = 0;
const unsigned long SENSOR_INTERVAL = 5000;  // Alle 5 Sekunden neue Messwerte

bool ahtReady  = false;
bool bmpReady  = false;
bool wifiReady = false;

float currentTemp    = 0.0f;
float currentHumidity = 0.0f;
float currentPressure = 0.0f;

// --- Hilfsfunktionen ---------------------------------------------------------

bool intervalElapsed(unsigned long& lastRun, unsigned long interval) {
  const unsigned long now = millis();
  if ((unsigned long)(now - lastRun) < interval) return false;
  lastRun = now;
  return true;
}

bool readSensors(float& temp, float& humidity, float& pressure) {
  if (!ahtReady || !bmpReady) return false;

  sensors_event_t humidityEvent, temperatureEvent;
  aht.getEvent(&humidityEvent, &temperatureEvent);

  const float pressureValue = bmp.readPressure() / 100.0F;  // hPa

  if (isnan(temperatureEvent.temperature) ||
      isnan(humidityEvent.relative_humidity) ||
      isnan(pressureValue)) {
    return false;
  }

  // Plausibilitätsprüfung
  if (temperatureEvent.temperature < -40.0F || temperatureEvent.temperature > 85.0F) return false;
  if (humidityEvent.relative_humidity < 0.0F || humidityEvent.relative_humidity > 100.0F) return false;
  if (pressureValue < 300.0F || pressureValue > 1100.0F) return false;

  temp      = temperatureEvent.temperature;
  humidity  = humidityEvent.relative_humidity;
  pressure  = pressureValue;

  return true;
}

void sendJsonResponse(int code, const char* json) {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
  server.send(code, "application/json", json);
}

// --- HTTP-Handler ------------------------------------------------------------

void handleRoot() {
  if (!ahtReady || !bmpReady) {
    sendJsonResponse(503, "{\"error\":\"sensors not ready\"}");
    return;
  }

  float temp = 0, humidity = 0, pressure = 0;
  if (!readSensors(temp, humidity, pressure)) {
    sendJsonResponse(503, "{\"error\":\"sensor read failed\"}");
    return;
  }

  StaticJsonDocument<200> doc;
  doc["temp"]     = temp;
  doc["humidity"] = humidity;
  doc["pressure"] = pressure;

  String json;
  serializeJson(doc, json);
  sendJsonResponse(200, json.c_str());
}

void handleHealth() {
  const bool healthy = ahtReady && bmpReady && wifiReady;
  StaticJsonDocument<100> doc;
  doc["status"]   = healthy ? "ok" : "unavailable";
  doc["wifi"]     = wifiReady;
  doc["aht20"]    = ahtReady;
  doc["bmp280"]   = bmpReady;

  String json;
  serializeJson(doc, json);
  sendJsonResponse(healthy ? 200 : 503, json.c_str());
}

void handleOptions() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
  server.send(204, "text/plain", "");
}

void handleNotFound() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(404, "application/json", "{\"error\":\"not found\"}");
}

// --- WiFi --------------------------------------------------------------------

void connectWiFi() {
  WiFi.setHostname("tempbox");
  if (USE_STATIC_IP) {
    WiFi.config(localIP, gateway, subnet, dns);
  }
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(false);

  Serial.print("Verbinde mit WLAN ");
  Serial.print(WIFI_SSID);

  int retries = 0;
  while (WiFi.status() != WL_CONNECTED && retries < 50) {
    delay(200);
    Serial.print(".");
    retries++;
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    wifiReady = true;
    Serial.print("Verbunden. IP: ");
    Serial.println(WiFi.localIP());
  } else {
    wifiReady = false;
    Serial.println("WLAN-Verbindung fehlgeschlagen");
  }
}

void checkWiFi() {
  if (WiFi.status() != WL_CONNECTED) {
    wifiReady = false;
    if (intervalElapsed(lastWifiCheck, 1000)) {
      Serial.println("WLAN getrennt, versuche Reconnect...");
      WiFi.reconnect();
    }
  } else {
    wifiReady = true;
  }
}

// --- Setup -------------------------------------------------------------------

void setup() {
  Serial.begin(115200);
  Serial.println();
  Serial.println("=== TEMPBOX (App-Only Build) ===");

  // I2C: SDA=GPIO8, SCL=GPIO9
  Wire.begin(8, 9);

  // Sensoren initialisieren
  ahtReady = aht.begin();
  bmpReady = bmp.begin(0x77);

  if (!ahtReady) Serial.println("[!] AHT20 nicht gefunden");
  if (!bmpReady) Serial.println("[!] BMP280 nicht gefunden");

  // WLAN
  connectWiFi();

  // HTTP-Server
  server.on("/", HTTP_GET, handleRoot);
  server.on("/", HTTP_OPTIONS, handleOptions);
  server.on("/health", HTTP_GET, handleHealth);
  server.on("/health", HTTP_OPTIONS, handleOptions);
  server.onNotFound(handleNotFound);
  server.begin();

  Serial.println("HTTP-Server auf Port 80 gestartet");
  Serial.println("=== Bereit ===");
}

// --- Loop --------------------------------------------------------------------

void loop() {
  checkWiFi();

  // Sensoren periodisch auslesen (werte werden bei jeder HTTP-Anfrage frisch gelesen,
  // aber wir halten aktuelle Werte für /health vor)
  if (intervalElapsed(lastSensorRead, SENSOR_INTERVAL)) {
    readSensors(currentTemp, currentHumidity, currentPressure);
  }

  server.handleClient();
  delay(2);
}
