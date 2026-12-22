// =============================================================================
// TEMPBOX – Firmware (Home Assistant Build)
// =============================================================================
// Dieser Build ist für die Nutzung mit Home Assistant via MQTT.
// Es gibt keinen WebServer und keine mobile App direkt.
// Damit bleibt der Code klein und passt problemlos auf den ESP32-C3.
//
// Flashen:
//   1. config.example.h nach config.h kopieren und eigene Werte eintragen
//      (WLAN + MQTT-Broker eintragen)
//   2. Board: ESP32-C3 Dev Module
//   3. Diesen Sketch auf den ESP32-C3 Supermini flashen
//
// Die Sensorwerte werden alle 2 Minuten per MQTT veröffentlicht.
// Home Assistant erkennt die Sensoren automatisch via MQTT Discovery.
// =============================================================================

#define TEMPBOX_BUILD_HOMEASSISTANT

// --- Includes ----------------------------------------------------------------
#include <ArduinoJson.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <PubSubClient.h>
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

const char* MQTT_BROKER         = TEMPBOX_MQTT_BROKER;
const uint16_t MQTT_PORT        = TEMPBOX_MQTT_PORT;
const char* MQTT_USERNAME       = TEMPBOX_MQTT_USERNAME;
const char* MQTT_PASSWORD       = TEMPBOX_MQTT_PASSWORD;
const char* MQTT_CLIENT_ID      = TEMPBOX_MQTT_CLIENT_ID;
const char* HA_DISCOVERY_PREFIX = TEMPBOX_HA_DISCOVERY_PREFIX;
const unsigned long MQTT_PUBLISH_INTERVAL = TEMPBOX_MQTT_PUBLISH_INTERVAL;

// --- Sensoren ----------------------------------------------------------------
Adafruit_AHTX0 aht;
Adafruit_BMP280 bmp;

// --- MQTT --------------------------------------------------------------------
WiFiClient wifiClient;
PubSubClient mqttClient(wifiClient);

// --- Zustandsvariablen -------------------------------------------------------
unsigned long lastWifiCheck   = 0;
unsigned long lastMqttPublish = 0;
unsigned long lastMqttReconnectAttempt = 0;

bool ahtReady  = false;
bool bmpReady  = false;
bool wifiReady = false;
bool mqttDiscoveryPublished = false;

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

// --- MQTT --------------------------------------------------------------------

bool hasMqttCredentials() {
  return strlen(MQTT_USERNAME) > 0 || strlen(MQTT_PASSWORD) > 0;
}

void publishMqttAvailability(const char* status) {
  if (!mqttClient.connected()) return;
  mqttClient.publish("tempbox/status", status, true);
}

void publishHomeAssistantDiscovery() {
  if (!mqttClient.connected()) return;

  const String device = "{\"identifiers\":[\"tempbox_esp32\"],\"name\":\"TEMPBOX\",\"manufacturer\":\"M0x37\",\"model\":\"ESP32-C3\"}";

  const String tempConfig = String("{\n") +
    "\"name\":\"TEMPBOX Temperature\",\n" +
    "\"unique_id\":\"tempbox_temperature\",\n" +
    "\"state_topic\":\"tempbox/state\",\n" +
    "\"value_template\":\"{{ value_json.temp }}\",\n" +
    "\"device_class\":\"temperature\",\n" +
    "\"unit_of_measurement\":\"°C\",\n" +
    "\"icon\":\"mdi:thermometer\",\n" +
    "\"availability_topic\":\"tempbox/status\",\n" +
    "\"payload_available\":\"online\",\n" +
    "\"payload_not_available\":\"offline\",\n" +
    "\"device\":" + device + "\n" +
    "}";

  const String humidityConfig = String("{\n") +
    "\"name\":\"TEMPBOX Humidity\",\n" +
    "\"unique_id\":\"tempbox_humidity\",\n" +
    "\"state_topic\":\"tempbox/state\",\n" +
    "\"value_template\":\"{{ value_json.humidity }}\",\n" +
    "\"device_class\":\"humidity\",\n" +
    "\"unit_of_measurement\":\"%\",\n" +
    "\"icon\":\"mdi:water-percent\",\n" +
    "\"availability_topic\":\"tempbox/status\",\n" +
    "\"payload_available\":\"online\",\n" +
    "\"payload_not_available\":\"offline\",\n" +
    "\"device\":" + device + "\n" +
    "}";

  const String pressureConfig = String("{\n") +
    "\"name\":\"TEMPBOX Pressure\",\n" +
    "\"unique_id\":\"tempbox_pressure\",\n" +
    "\"state_topic\":\"tempbox/state\",\n" +
    "\"value_template\":\"{{ value_json.pressure }}\",\n" +
    "\"device_class\":\"pressure\",\n" +
    "\"unit_of_measurement\":\"hPa\",\n" +
    "\"icon\":\"mdi:gauge\",\n" +
    "\"availability_topic\":\"tempbox/status\",\n" +
    "\"payload_available\":\"online\",\n" +
    "\"payload_not_available\":\"offline\",\n" +
    "\"device\":" + device + "\n" +
    "}";

  const String tempTopic     = String(HA_DISCOVERY_PREFIX) + "/sensor/tempbox_temperature/config";
  const String humidityTopic = String(HA_DISCOVERY_PREFIX) + "/sensor/tempbox_humidity/config";
  const String pressureTopic = String(HA_DISCOVERY_PREFIX) + "/sensor/tempbox_pressure/config";

  mqttClient.publish(tempTopic.c_str(),     tempConfig.c_str(),     true);
  mqttClient.publish(humidityTopic.c_str(), humidityConfig.c_str(), true);
  mqttClient.publish(pressureTopic.c_str(), pressureConfig.c_str(), true);

  mqttDiscoveryPublished = true;
  Serial.println("Home Assistant Discovery veröffentlicht");
}

void publishSensorState() {
  if (!mqttClient.connected()) return;

  float temp = 0, humidity = 0, pressure = 0;
  if (!readSensors(temp, humidity, pressure)) {
    publishMqttAvailability("offline");
    return;
  }

  currentTemp    = temp;
  currentHumidity = humidity;
  currentPressure = pressure;

  String payload = "{";
  payload += "\"temp\":" + String(currentTemp, 2) + ",";
  payload += "\"humidity\":" + String(currentHumidity, 1) + ",";
  payload += "\"pressure\":" + String(currentPressure, 1);
  payload += "}";

  if (mqttClient.publish("tempbox/state", payload.c_str(), true)) {
    publishMqttAvailability("online");
    Serial.println("Sensorwerte per MQTT veröffentlicht");
  } else {
    Serial.println("MQTT-Publish fehlgeschlagen");
  }
}

bool connectMqtt() {
  if (WiFi.status() != WL_CONNECTED) return false;
  if (mqttClient.connected()) return true;

  Serial.print("Verbinde mit MQTT-Broker ");
  Serial.print(MQTT_BROKER);
  Serial.print(":");
  Serial.println(MQTT_PORT);

  const char* willTopic = "tempbox/status";
  const char* willPayload = "offline";

  bool connected;
  if (hasMqttCredentials()) {
    connected = mqttClient.connect(MQTT_CLIENT_ID, MQTT_USERNAME, MQTT_PASSWORD,
                                   willTopic, 1, true, willPayload);
  } else {
    connected = mqttClient.connect(MQTT_CLIENT_ID, willTopic, 1, true, willPayload);
  }

  if (connected) {
    Serial.println("MQTT verbunden");
    publishHomeAssistantDiscovery();
    publishMqttAvailability("online");
  } else {
    Serial.print("MQTT fehlgeschlagen, rc=");
    Serial.println(mqttClient.state());
  }

  return connected;
}

void checkMqtt() {
  if (!mqttClient.connected()) {
    if (millis() - lastMqttReconnectAttempt > 5000) {
      lastMqttReconnectAttempt = millis();
      connectMqtt();
    }
  } else {
    mqttClient.loop();

    if (intervalElapsed(lastMqttPublish, MQTT_PUBLISH_INTERVAL)) {
      publishSensorState();
    }
  }
}

// --- Setup -------------------------------------------------------------------

void setup() {
  Serial.begin(115200);
  Serial.println();
  Serial.println("=== TEMPBOX (Home Assistant Build) ===");

  // I2C: SDA=GPIO8, SCL=GPIO9
  Wire.begin(8, 9);

  // Sensoren initialisieren
  ahtReady = aht.begin();
  bmpReady = bmp.begin(0x77);

  if (!ahtReady) Serial.println("[!] AHT20 nicht gefunden");
  if (!bmpReady) Serial.println("[!] BMP280 nicht gefunden");

  // WLAN
  connectWiFi();

  // MQTT
  mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
  mqttClient.setKeepAlive(60);
  mqttClient.setSocketTimeout(30);
  mqttClient.setBufferSize(1024);

  Serial.println("=== Bereit ===");
}

// --- Loop --------------------------------------------------------------------

void loop() {
  checkWiFi();

  if (wifiReady) {
    checkMqtt();
  }

  delay(2);
}
