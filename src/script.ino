//======================================================================
// Libraries
//======================================================================
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <DFRobot_WT61PC.h>
#include "Adafruit_VL53L0X.h"

//======================================================================
// Configuration - CHANGE THIS SECTION AS NEEDED
//======================================================================

// Wi-Fi Configuration
const char* ssid = "NAMA_WIFI_ANDA";
const char* password = "PASSWORD_WIFI_ANDA";

// MQTT Broker Configuration
const char* mqtt_server = "IP_ADDRESS_BROKER_ANDA"; // Example: "103.152.119.203"
const int   mqtt_port = 1883;
const char* mqtt_user = "USER_MQTT_ANDA";       // Change if your broker requires user
const char* mqtt_password = "PASSWORD_MQTT_ANDA"; // Change if your broker requires password
const char* mqtt_topic = "devices/kai";          // Topic to publish data
const char* mqtt_client_id = "ESP32_VibrationSensor"; // Unique ID for this client

//======================================================================
// Hardware & Client Initialization
//======================================================================

// Initialize Wi-Fi and MQTT client
WiFiClient espClient;
PubSubClient client(espClient);

// Initialize vibration sensor (WT61PC)
// ESP32 uses Serial1 (default GPIO: RX=9, TX=10).
// However, we can define custom pins in .begin().
#define RX_PIN 5
#define TX_PIN 4
DFRobot_WT61PC sensor(&Serial1);

// Initialize distance sensor (VL53L0X)
#define SHT_LOX1 25
#define SHT_LOX2 26
Adafruit_VL53L0X lox1 = Adafruit_VL53L0X();
Adafruit_VL53L0X lox2 = Adafruit_VL53L0X();

//======================================================================
// Wi-Fi Setup Function
//======================================================================
void setup_wifi() {
  delay(10);
  Serial.println();
  Serial.print("Connecting to ");
  Serial.println(ssid);
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("");
  Serial.println("WiFi connected");
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());
}

//======================================================================
// Distance Sensor ID Setup Function
//======================================================================
void setID_VL53L0X() {
  // Turn off both sensors to reset
  digitalWrite(SHT_LOX1, LOW);
  digitalWrite(SHT_LOX2, LOW);
  delay(10);
  // Enable all sensors
  digitalWrite(SHT_LOX1, HIGH);
  digitalWrite(SHT_LOX2, HIGH);
  delay(10);

  // Enable sensor 1, disable sensor 2
  digitalWrite(SHT_LOX1, HIGH);
  digitalWrite(SHT_LOX2, LOW);

  // Initialize sensor 1
  if (!lox1.begin(0x30)) { // Set new I2C address
    Serial.println(F("Failed to initialize VL53L0X sensor 1"));
    while (1);
  }
  delay(10);

  // Enable sensor 2
  digitalWrite(SHT_LOX2, HIGH);
  delay(10);

  // Initialize sensor 2
  if (!lox2.begin(0x31)) { // Set new I2C address
    Serial.println(F("Failed to initialize VL53L0X sensor 2"));
    while (1);
  }
}

//======================================================================
// MQTT Reconnect Function
//======================================================================
void reconnect() {
  while (!client.connected()) {
    Serial.print("Attempting MQTT connection...");
    if (client.connect(mqtt_client_id, mqtt_user, mqtt_password)) {
      Serial.println("connected!");
    } else {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      Serial.println(" try again in 5 seconds");
      delay(5000);
    }
  }
}

//======================================================================
// Main Setup Function
//======================================================================
void setup() {
  Serial.begin(115200);
  
  // --- Distance Sensor Setup ---
  pinMode(SHT_LOX1, OUTPUT);
  pinMode(SHT_LOX2, OUTPUT);
  Serial.println(F("Setup VL53L0X shutdown pins..."));
  setID_VL53L0X();

  // --- Vibration Sensor Setup ---
  Serial1.begin(9600, SERIAL_8N1, RX_PIN, TX_PIN);
  sensor.modifyFrequency(FREQUENCY_10HZ); // Set data output rate to 10Hz

  // --- Connectivity Setup ---
  setup_wifi();
  client.setServer(mqtt_server, mqtt_port);
}

//======================================================================
// Main Loop
//======================================================================
void loop() {
  // Ensure WiFi and MQTT connections are always alive
  if (WiFi.status() != WL_CONNECTED) {
    setup_wifi();
  }
  if (!client.connected()) {
    reconnect();
  }
  client.loop(); // Important to maintain MQTT connection

  // If vibration sensor data is available, read all data and send
  if (sensor.available()) {
    // Read data from both distance sensors
    VL53L0X_RangingMeasurementData_t measure1;
    VL53L0X_RangingMeasurementData_t measure2;
    lox1.rangingTest(&measure1, false);
    lox2.rangingTest(&measure2, false);

    // Create JSON document
    JsonDocument doc; // Use JsonDocument for ArduinoJson v6+

    // Insert sensor data into JSON document
    doc["Acceleration_X"] = sensor.Acc.X;
    doc["Acceleration_Y"] = sensor.Acc.Y;
    doc["Acceleration_Z"] = sensor.Acc.Z;
    doc["Rotation_X"] = sensor.Gyro.X;
    doc["Rotation_Y"] = sensor.Gyro.Y; // Correction: previously used Z twice
    doc["Rotation_Z"] = sensor.Gyro.Z;
    doc["Distance_A"] = measure1.RangeMilliMeter;
    doc["Distance_B"] = measure2.RangeMilliMeter;

    // Serialize JSON into char buffer
    char jsonBuffer[256];
    serializeJson(doc, jsonBuffer);

    // Send data via MQTT
    Serial.print("Sending message to topic ");
    Serial.println(mqtt_topic);
    Serial.println(jsonBuffer);

    if (client.publish(mqtt_topic, jsonBuffer)) {
      Serial.println("Message sent successfully");
    } else {
      Serial.println("Failed to send message");
    }
  }

  delay(100); // Small delay to avoid flooding the broker
}
