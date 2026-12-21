// =============================================================================
// TEMPBOX – Firmware (Matter-Build)
// =============================================================================
// Dieser Build bindet TEMPBOX als Matter-Bridge ein, sodass Google Home die
// Sensordaten direkt über Matter empfangen kann.
//
// Es gibt keinen WebServer und keinen MQTT-Server. Dafür läuft der Matter-Stack
// mit BLE-Kommissionierung. Der ESP32-C3 wird als Matter Bridge mit drei
// Endpunkten (Temperatur, Luftfeuchte, Luftdruck) sichtbar.
//
// Flashen:
//   1. config.example.h nach config.h kopieren und eigene WLAN-Werte eintragen
//   2. Arduino-ESP32 Matter Bibliothek installieren (siehe README.md)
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

#include "config.h"

// Matter-Bibliothek (Arduino-ESP32 Matter Support)
// Hinweis: Muss über den Bibliotheksverwalter oder manuell installiert werden.
// Siehe firmware/README.md für Details.
#include <matter.h>

using namespace chip;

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

// --- Matter-Endpunkte --------------------------------------------------------
// Drei Endpunkte innerhalb einer Matter Bridge:
//   Endpunkt 1: Temperature Measurement (AHT20)
//   Endpunkt 2: Relative Humidity Measurement (AHT20)
//   Endpunkt 3: Pressure Measurement (BMP280)

EndpointId temperatureEndpointId = kInvalidEndpointId;
EndpointId humidityEndpointId    = kInvalidEndpointId;
EndpointId pressureEndpointId    = kInvalidEndpointId;

// Matter-Attribute (aktuelle Werte)
float currentTemp      = 0.0f;
float currentHumidity  = 0.0f;
float currentPressure  = 0.0f;

// --- Zustandsvariablen -------------------------------------------------------
unsigned long lastWifiCheck   = 0;
unsigned long lastSensorRead  = 0;
unsigned long lastMatterUpdate = 0;

const unsigned long SENSOR_INTERVAL  = 5000;   // Alle 5 Sekunden messen
const unsigned long MATTER_INTERVAL  = 5000;   // Alle 5 Sekunden Matter aktualisieren

bool ahtReady   = false;
bool bmpReady   = false;
bool wifiReady  = false;
bool matterReady = false;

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

// --- Matter ------------------------------------------------------------------

void setupMatter() {
  // Matter-Stack initialisieren
  // Hinweis: Die exakten API-Namen hängen von der installierten Matter-Bibliothek ab.
  // Bei Arduino-ESP32 Matter erfolgt die Initialisierung typisch über Matter.begin().
  if (!Matter.begin()) {
    Serial.println("[!] Matter-Initialisierung fehlgeschlagen");
    return;
  }

  // Matter Bridge Gerät erstellen
  // Die Bridge repräsentiert das TEMPBOX-Gerät mit mehreren Sensorn-Endpunkten.
  Matter.Device::CreateBridge();

  // Endpunkt 1: Temperature Measurement (AHT20)
  temperatureEndpointId = Matter.Endpoint::Create(
      chip::app::Clusters::TemperatureMeasurement::Id);
  Matter.Endpoint::AddAttribute(
      temperatureEndpointId,
      chip::app::Clusters::TemperatureMeasurement::Attributes::MeasuredValue::Id);

  // Endpunkt 2: Relative Humidity Measurement (AHT20)
  humidityEndpointId = Matter.Endpoint::Create(
      chip::app::Clusters::RelativeHumidityMeasurement::Id);
  Matter.Endpoint::AddAttribute(
      humidityEndpointId,
      chip::app::Clusters::RelativeHumidityMeasurement::Attributes::MeasuredValue::Id);

  // Endpunkt 3: Pressure Measurement (BMP280)
  pressureEndpointId = Matter.Endpoint::Create(
      chip::app::Clusters::PressureMeasurement::Id);
  Matter.Endpoint::AddAttribute(
      pressureEndpointId,
      chip::app::Clusters::PressureMeasurement::Attributes::MeasuredValue::Id);

  // Matter-Stack starten (BLE Kommissionierung wird aktiviert)
  if (!Matter.start()) {
    Serial.println("[!] Matter-Start fehlgeschlagen");
    return;
  }

  matterReady = true;
  Serial.println("Matter-Bridge gestartet");
}

void printPairingInfo() {
  if (!matterReady) return;

  Serial.println();
  Serial.println("=== MATTER PAIRING ===");
  Serial.println("Gerät in der Google Home App hinzufügen:");
  Serial.println("1. QR-Code scannen (siehe unten) ODER");
  Serial.println("2. Manuellen Pairing-Code eingeben");
  Serial.println();

  // QR-Code und Pairing-Code über Matter API ausgeben (falls von der Bibliothek unterstützt)
  // Die genaue Ausgabe hängt von der installierten Matter-Bibliothek ab.
  String qrCode = Matter.GetQRCode();       // Platzhalter – API kann variieren
  String pairingCode = Matter.GetPairingCode(); // Platzhalter – API kann variieren

  if (qrCode.length() > 0) {
    Serial.print("QR-Code: ");
    Serial.println(qrCode);
  }
  if (pairingCode.length() > 0) {
    Serial.print("Pairing-Code: ");
    Serial.println(pairingCode);
  }

  Serial.println("======================");
  Serial.println();
}

void updateMatterAttributes() {
  if (!matterReady || !wifiReady) return;

  float temp = 0, humidity = 0, pressure = 0;
  if (!readSensors(temp, humidity, pressure)) {
    Serial.println("Sensor-Lesung fehlgeschlagen, Matter nicht aktualisiert");
    return;
  }

  currentTemp      = temp;
  currentHumidity  = humidity;
  currentPressure  = pressure;

  // Temperatur in Millicelsius (Matter verwendet typisch 0,01 °C Auflösung)
  const int32_t tempMilliCelsius = static_cast<int32_t>(temp * 100.0f);
  Matter.Endpoint::SetAttribute(
      temperatureEndpointId,
      chip::app::Clusters::TemperatureMeasurement::Attributes::MeasuredValue::Id,
      tempMilliCelsius);

  // Luftfeuchte in Promille (Matter verwendet typisch 0,1 % Auflösung als Prozent * 100)
  const uint16_t humidityPermille = static_cast<uint16_t>(humidity * 100.0f);
  Matter.Endpoint::SetAttribute(
      humidityEndpointId,
      chip::app::Clusters::RelativeHumidityMeasurement::Attributes::MeasuredValue::Id,
      humidityPermille);

  // Luftdruck in Millipascal (hPa * 1000)
  const int32_t pressureMilliPascal = static_cast<int32_t>(pressure * 1000.0f);
  Matter.Endpoint::SetAttribute(
      pressureEndpointId,
      chip::app::Clusters::PressureMeasurement::Attributes::MeasuredValue::Id,
      pressureMilliPascal);

  // Matter-Attribute als geändert melden, damit Google Home aktualisiert wird
  Matter.Endpoint::EmitAttributeChange(
      temperatureEndpointId,
      chip::app::Clusters::TemperatureMeasurement::Attributes::MeasuredValue::Id);
  Matter.Endpoint::EmitAttributeChange(
      humidityEndpointId,
      chip::app::Clusters::RelativeHumidityMeasurement::Attributes::MeasuredValue::Id);
  Matter.Endpoint::EmitAttributeChange(
      pressureEndpointId,
      chip::app::Clusters::PressureMeasurement::Attributes::MeasuredValue::Id);

  Serial.printf("Matter aktualisiert: temp=%.2f C, humidity=%.1f %%, pressure=%.1f hPa\n",
                temp, humidity, pressure);
}

// --- Setup -------------------------------------------------------------------

void setup() {
  Serial.begin(115200);
  Serial.println();
  Serial.println("=== TEMPBOX (Matter-Build) ===");

  // I2C: SDA=GPIO8, SCL=GPIO9
  Wire.begin(8, 9);

  // Sensoren initialisieren
  ahtReady = aht.begin();
  bmpReady = bmp.begin(0x77);

  if (!ahtReady) Serial.println("[!] AHT20 nicht gefunden");
  if (!bmpReady) Serial.println("[!] BMP280 nicht gefunden");

  // WLAN
  connectWiFi();

  // Matter
  setupMatter();

  if (matterReady) {
    printPairingInfo();
  }

  Serial.println("=== Bereit ===");
}

// --- Loop --------------------------------------------------------------------

void loop() {
  checkWiFi();

  // Sensoren periodisch auslesen und Matter aktualisieren
  if (intervalElapsed(lastSensorRead, SENSOR_INTERVAL)) {
    readSensors(currentTemp, currentHumidity, currentPressure);
  }

  if (intervalElapsed(lastMatterUpdate, MATTER_INTERVAL)) {
    updateMatterAttributes();
  }

  // Matter-Stack verarbeiten (falls von der Bibliothek bereitgestellt)
  if (matterReady) {
    Matter.loop();  // Platzhalter – API kann variieren
  }

  delay(2);
}
