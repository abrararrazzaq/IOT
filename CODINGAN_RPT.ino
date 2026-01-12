#include <WiFi.h>
#include <HTTPClient.h>
#include <PubSubClient.h>
#include <DHT.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ==================== WiFi & MQTT ====================
const char* ssid = "idham";
const char* password = "idm2420050";
const char* mqtt_server = "broker.hivemq.com";

WiFiClient espClient;
PubSubClient client(espClient);

// ==================== SENSOR PIN ====================
#define DHTPIN 18
#define DHTTYPE DHT22
#define MQ135_PIN 34
#define FLAME_PIN 27

// ==================== OBJECT ====================
DHT dht(DHTPIN, DHTTYPE);
LiquidCrystal_I2C lcd(0x27, 16, 2);

// ==================== SPEEDTEST CONFIG ====================
#define TEST_URL "http://speedtest.tele2.net/1MB.zip"
#define FILE_SIZE_BYTES 1000000

// ==================== FUNCTION SPEEDTEST ====================
float runSpeedtest() {
  HTTPClient http;
  http.begin(TEST_URL);

  unsigned long startTime = millis();
  int httpCode = http.GET();

  if (httpCode == 200) {
    WiFiClient *stream = http.getStreamPtr();
    while (stream->available()) {
      stream->read(); 
    }
  }

  unsigned long elapsed = millis() - startTime;
  http.end();

  float seconds = elapsed / 1000.0;
  float mbps = (FILE_SIZE_BYTES * 8.0) / seconds / 1000000.0;

  return mbps;
}

// ==================== MQTT RECONNECT ====================
void reconnect() {
  while (!client.connected()) {
    Serial.println("Connecting to MQTT...");
    if (client.connect("NOC_ESP32_ABRAR")) {
      Serial.println("Connected!");
    } else {
      Serial.println("Retry in 2s...");
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  dht.begin();
  pinMode(MQ135_PIN, INPUT);
  pinMode(FLAME_PIN, INPUT);

  lcd.init();
  lcd.backlight();
  lcd.print("Booting...");

  WiFi.begin(ssid, password);
  Serial.print("Connecting WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi Connected!");

  client.setServer(mqtt_server, 1883);

  delay(1000);
  lcd.clear();
  lcd.print("System Ready");
}

void loop() {
  if (!client.connected()) reconnect();
  client.loop();

  // ==== READ SENSOR ====
  float temperature = dht.readTemperature();
  float humidity = dht.readHumidity();
  int gasValue = analogRead(MQ135_PIN);
  int flameStatus = digitalRead(FLAME_PIN);
  int rssi = WiFi.RSSI();
  String bssid = WiFi.BSSIDstr();

  // ==== RUN SPEEDTEST ====
  float speedMbps = runSpeedtest();

  // ==== MQTT PUBLISH ====
  client.publish("/NOC/ESP32/DHT22/temperature", String(temperature).c_str());
  client.publish("/NOC/ESP32/DHT22/humidity", String(humidity).c_str());
  client.publish("/NOC/ESP32/MQ135/airquality", String(gasValue).c_str());
  client.publish("/NOC/ESP32/Flame/status", flameStatus == LOW ? "FIRE" : "SAFE");
  client.publish("/NOC/ESP32/WiFi/RSSI", String(rssi).c_str());
  client.publish("/NOC/ESP32/WiFi/BSSID", bssid.c_str());
  client.publish("/NOC/ESP32/Speed/Mbps", String(speedMbps, 2).c_str());

  // ==== SERIAL MONITOR ====
  Serial.println("===== MQTT DATA =====");
  Serial.println("Temp      : " + String(temperature));
  Serial.println("Humidity  : " + String(humidity));
  Serial.println("Gas       : " + String(gasValue));
  Serial.println("Flame     : " + String(flameStatus == LOW ? "🔥 FIRE" : "✔ SAFE"));
  Serial.println("RSSI      : " + String(rssi));
  Serial.println("SpeedTest : " + String(speedMbps, 2) + " Mbps");

  // ==== LCD ====
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("T:");
  lcd.print(temperature);
  lcd.print(" H:");
  lcd.print(humidity);

  lcd.setCursor(0, 1);
  lcd.print("Net:");
  lcd.print(speedMbps, 1);
  lcd.print("Mbps");

  delay(5000); // tes setiap 5 detik biar tidak spam server
}
