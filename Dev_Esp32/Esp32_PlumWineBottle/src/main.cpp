#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

const char* ssid = "VnptTech";
const char* wifi_pw = "88888888";

const char* broker_ip = "192.168.240.17"; // đổi thành IP của PC chạy broker
const uint16_t broker_port = 1883;

const char* mqtt_user = "BinhRuouMo";
const char* mqtt_pw   = "03102004";

WiFiClient espClient;
PubSubClient client(espClient);

// Parsed values from incoming MQTT JSON message
String incoming_device_type = "";
String incoming_location = "";
int incoming_mode = -1;

// Parse JSON payload and populate incoming_* globals
void processMqttPayload(const char* buf) {
  // Parse JSON: expected {"device_type":"light","location":"living_room","mode":"1"}
  StaticJsonDocument<200> doc;
  DeserializationError err = deserializeJson(doc, buf);
  if (err) {
    Serial.print("deserializeJson() failed: ");
    Serial.println(err.c_str());
    return;
  }

  // Extract fields safely
  if (doc.containsKey("device_type")) {
    incoming_device_type = String((const char*)doc["device_type"]);
  } else {
    incoming_device_type = "";
  }

  if (doc.containsKey("location")) {
    incoming_location = String((const char*)doc["location"]);
  } else {
    incoming_location = "";
  }

  // mode may be string or number
  if (doc.containsKey("mode")) {
    if (doc["mode"].is<const char*>()) {
      const char* modeStr = doc["mode"].as<const char*>();
      incoming_mode = atoi(modeStr);
    } else if (doc["mode"].is<int>()) {
      incoming_mode = doc["mode"].as<int>();
    } else {
      incoming_mode = -1;
    }
  } else {
    incoming_mode = -1;
  }

  Serial.print("Parsed -> device_type: "); Serial.println(incoming_device_type);
  Serial.print("Parsed -> location: "); Serial.println(incoming_location);
  Serial.print("Parsed -> mode: "); Serial.println(incoming_mode);
}

void callback(char* topic, byte* payload, unsigned int length) {
  Serial.print("Message arrived [");
  Serial.print(topic);
  Serial.print("]: ");
  // Copy payload into a null-terminated buffer and hand off to processor
  const size_t bufSize = length + 1;
  char* buf = (char*)malloc(bufSize);
  if (!buf) {
    Serial.println("Failed to allocate buffer for payload");
    return;
  }
  memcpy(buf, payload, length);
  buf[length] = '\0';
  Serial.println(buf);

  processMqttPayload(buf);
  free(buf);
}

void reconnect() {
  while (!client.connected()) {
    Serial.print("Attempting MQTT connection...");
    String clientId = "ESP32Client-";
    clientId += String(random(0xffff), HEX);
    if (client.connect(clientId.c_str(), mqtt_user, mqtt_pw)) {
      Serial.println("connected");
      client.subscribe("Broker/Esp32");
      client.publish("Broker/Esp32", "Hello from ESP32");
    } else {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      Serial.println("; retrying in 5s");
      delay(5000);
    }
  }
}

void setup() {
  Serial.begin(9600);
  WiFi.begin(ssid, wifi_pw);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected");
  client.setServer(broker_ip, broker_port);
  client.setCallback(callback);
}

void loop() {
  if (!client.connected()) {
    reconnect();
  }
  client.loop();
  // publish hàng vài giây để test
  static unsigned long last = 0;
  if (millis() - last > 10000) {
    last = millis();
    client.publish("Broker/Esp32", "Ping from ESP32");
  }
}