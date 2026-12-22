// =============================================================================
// TEMPBOX – Firmware (Matter-Build)
// =============================================================================
// Dieser Build bindet TEMPBOX über Matter an Google Home an.
// Die drei Sensoren werden als drei separate Matter-Geräte eingerichtet:
//   - Temperature Sensor (AHT20)
//   - Humidity Sensor    (AHT20)
//   - Pressure Sensor    (BMP280)
//
// Es gibt keinen WebServer und keinen MQTT-Server. Dafür läuft der Matter-Stack
// mit BLE-Kommissionierung.
//
// Flashen:
//   1. config.example.h nach config.h kopieren und eigene WLAN-Werte eintragen
//   2. Arduino-ESP32 Matter Bibliothek installieren:
//      - Ordner arduino-esp32-master/libraries/matter nach
//        C:\Users\<DEINNAME>\Documents\Arduino\libraries\matter kopieren
//   3. Board: ESP32-C3 Dev Module
//   4. Diesen Sketch auf den ESP32-C3 Supermini flashen
//
// Nach dem Flashen wird über die serielle Konsole ein QR-Code und ein
// manueller Pairing-Code ausgegeben. Damit kann das Gerät in der Google Home
// App hinzugefügt werden.
// =============================================================================

#define TEMPBOX_BUILD_MATTER

// --- Includes ----------------------------------------------------------------
#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <Adafruit_AHTX0.h>
#include <Adafruit_BMP280.h>

#include <Matter.h>

#include "config.h"

// --- Sensoren (Hardware) -----------------------------------------------------
Adafruit_AHTX0 aht;
Adafruit_BMP280 bmp;

// --- Matter Endpunkte (eine Instanz pro Sensor) ------------------------------
MatterTemperatureSensor tempSensor;
MatterHumiditySensor    humSensor;
MatterPressureSensor    presSensor;

// --- Zustandsvariablen -------------------------------------------------------
unsigned long lastWifiCheck   = 0;
unsigned long lastSensorRead  = 0;
unsigned long lastMatterUpdate = 0;

const unsigned long SENSOR_INTERVAL  = 5000;   // Alle 5 Sekunden messen
const unsigned long MATTER_INTERVAL  = 5000;   // Alle 5 Sekunden Matter aktualisieren

bool ahtReady  = false;
bool bmpReady  = false;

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

  if (temperatureEvent.temperature < -40.0F || temperatureEvent.temperature > 85.0F) return false;
  if (humidityEvent.relative_humidity < 0.0F || humidityEvent.relative_humidity > 100.0F) return false;
  if (pressureValue < 300.0F || pressureValue > 1100.0F) return false;

  temp      = temperatureEvent.temperature;
  humidity  = humidityEvent.relative_humidity;
  pressure  = pressureValue;

  return true;
}

// --- WiFi --------------------------------------------------------------------

void connectWiFi() {
  WiFi.setHostname("tempbox");

#if TEMPBOX_USE_STATIC_IP
  IPAddress localIP(TEMPBOX_IP_ADDRESS);
  IPAddress gateway(TEMPBOX_GATEWAY);
  IPAddress subnet(TEMPBOX_SUBNET);
  IPAddress dns(TEMPBOX_DNS);
  WiFi.config(localIP, gateway, subnet, dns);
#endif

  WiFi.begin(TEMPBOX_WIFI_SSID, TEMPBOX_WIFI_PASSWORD);
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(false);

  Serial.print("Verbinde mit WLAN ");
  Serial.print(TEMPBOX_WIFI_SSID);

  int retries = 0;
  while (WiFi.status() != WL_CONNECTED && retries < 50) {
    delay(200);
    Serial.print(".");
    retries++;
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Verbunden. IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("WLAN-Verbindung fehlgeschlagen");
  }
}

void checkWiFi() {
  if (WiFi.status() != WL_CONNECTED) {
    if (intervalElapsed(lastWifiCheck, 1000)) {
      Serial.println("WLAN getrennt, versuche Reconnect...");
      WiFi.reconnect();
    }
  }
}

// --- Setup -------------------------------------------------------------------

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println();
  Serial.println("========================================");
  Serial.println("=== TEMPBOX (Matter-Build) ===");
  Serial.println("========================================");
  Serial.println("Setup gestartet...");

  // I2C: SDA=GPIO8, SCL=GPIO9
  Serial.println("I2C initialisieren (SDA=8, SCL=9)...");
  Wire.begin(8, 9);

  // Sensoren initialisieren
  Serial.println("Initialisiere AHT20...");
  ahtReady = aht.begin();
  Serial.print("AHT20: ");
  Serial.println(ahtReady ? "OK" : "NICHT GEFUNDEN");

  Serial.println("Initialisiere BMP280...");
  bmpReady = bmp.begin(0x77);
  Serial.print("BMP280: ");
  Serial.println(bmpReady ? "OK" : "NICHT GEFUNDEN");

  // WLAN verbinden (vor Matter.begin())
  Serial.println("Verbinde mit WLAN...");
  connectWiFi();

  // WLAN-Status prüfen
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("WLAN verbunden. IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("[!] WLAN nicht verbunden – Matter startet trotzdem (BLE-Kommissionierung möglich)");
  }

  // Initiale Sensorwerte lesen für Matter-Startwerte
  float temp = 0, humidity = 0, pressure = 0;
  if (readSensors(temp, humidity, pressure)) {
    tempSensor.begin(temp);
    humSensor.begin(humidity);
    presSensor.begin(pressure);
    Serial.printf("Sensorwerte: temp=%.1f, hum=%.1f, pres=%.1f\n", temp, humidity, pressure);
  } else {
    tempSensor.begin(0.0);
    humSensor.begin(0.0);
    presSensor.begin(0.0);
    Serial.println("[!] Konnte keine Sensorwerte lesen, verwende 0.0");
  }

  // Matter Identität setzen (vor Matter.begin())
  Serial.println("Setze Matter-Identität 'TEMPBOX'...");
  matterSetExampleIdentity("TEMPBOX");

  // Matter-Stack starten
  Serial.println("Starte Matter-Stack...");
  Matter.begin();
  Serial.println("Matter.begin() abgeschlossen.");

  // Paar-Codes sofort ausgeben (auch wenn Matter noch nicht bereit ist)
  Serial.println("========================================");
  Serial.println("=== MATTER PAARUNGSCODES ===");
  Serial.println("========================================");

  String pairingCode = Matter.getManualPairingCode();
  if (pairingCode.length() > 0) {
    Serial.print("Manueller Pairing-Code: ");
    Serial.println(pairingCode);
  } else {
    Serial.println("[!] Konnte keinen manuellen Pairing-Code generieren");
  }

  String qrUrl = Matter.getOnboardingQRCodeUrl();
  if (qrUrl.length() > 0) {
    Serial.print("QR-Code URL: ");
    Serial.println(qrUrl);
  } else {
    Serial.println("[!] Konnte keine QR-Code URL generieren");
  }

  Serial.println("========================================");
  Serial.println("Scanne den QR-Code mit der Google Home App");
  Serial.println("oder gib den manuellen Code ein.");
  Serial.println("========================================");

  // Warte kurz bis Matter bereit ist (mit Timeout-Versuch)
  Serial.println("Warte auf Matter-Ready...");
  matterWaitUntilReady();
  Serial.println("Matter ist bereit!");

  Serial.println("Setup abgeschlossen.");
}

// --- Loop --------------------------------------------------------------------

void loop() {
  // Matter-Stack verarbeiten / Reboot wenn kein Fabric
  matterRestartIfNoFabric();

  // WiFi im Auge behalten
  checkWiFi();

  // Sensoren periodisch auslesen und Matter-Attribute aktualisieren
  if (intervalElapsed(lastSensorRead, SENSOR_INTERVAL)) {
    float temp = 0, humidity = 0, pressure = 0;
    if (readSensors(temp, humidity, pressure)) {
      tempSensor.setTemperature(temp);
      humSensor.setHumidity(humidity);
      presSensor.setPressure(pressure);

      Serial.printf("Matter: temp=%.2f C, humidity=%.1f %%, pressure=%.1f hPa\n",
                    temp, humidity, pressure);
    }
  }

  delay(100);
}
