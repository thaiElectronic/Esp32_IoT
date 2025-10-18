#include <WiFi.h>
#include <HTTPClient.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <DHT.h>
#include <WiFiClientSecure.h>
#include "user_define.h"
#include <FastLED.h>

// FreeRTOS includes for mutex
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

// ---------- Configuration ----------
const char *ssid = "HEC";
const char *wifi_pw = "vnpttech";

// MQTT
const char *broker_ip = "192.168.240.17";
const uint16_t broker_port = 1883;
const char *mqtt_user = "BinhRuouMo";
const char *mqtt_pw = "03102004";
const char *mqtt_topic = "Broker/Esp32";

// ThingSpeak
const String thingspeak_apiKey = "N0KRWA55TIZYYBKC";
const String thingspeak_server = "http://api.thingspeak.com/update";

// Local DB POST
const char *serverName = "http://192.168.240.17:3000/add";

// DHT
#define DHTPIN 4
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

// ---------- Globals ----------
WiFiClient espClient;
PubSubClient client(espClient);

// Parsed values from incoming MQTT JSON message (shared)
static String incoming_device_type = "";
static String incoming_location = "";
static int incoming_mode = -1;

// LED strip (FastLED)
CRGB leds[NUMPIXELS];
uint8_t g_ledBrightness = 160; // default brightness (0-255)

// Mutex for LED operations to avoid concurrent FastLED.show() calls
static SemaphoreHandle_t xLedMutex = NULL;

// Mutex to protect access to shared parsed variables
static SemaphoreHandle_t xParsedMutex = NULL;

// Effect control flags and task handles
static volatile bool readingActive = false;
static volatile bool partyActive = false;
static TaskHandle_t readingTaskHandle = NULL;
static TaskHandle_t partyTaskHandle = NULL;

// ---------- Forward declarations ----------
void processMqttPayload(const char *json);
void callback(char *topic, byte *payload, unsigned int length);
void mqttTask(void *pvParameters);
void thingSpeakTask(void *pvParameters);
void postDbTask(void *pvParameters);
void ledTask(void *pvParameters);
void readingEffectTask(void *pvParameters);
void partyEffectTask(void *pvParameters);
void applyLedMode(const String &device_type, const String &location, int mode, bool log = true);
bool ensureMqttConnected();

// Helper: thread-safe FastLED.show()
static void safeShow()
{
  if (xLedMutex && xSemaphoreTake(xLedMutex, pdMS_TO_TICKS(200)))
  {
    FastLED.show();
    xSemaphoreGive(xLedMutex);
  }
  else
  {
    // fallback if mutex unavailable
    FastLED.show();
  }
}

// ---------- Implementation ----------

void processMqttPayload(const char *json)
{
  if (!json)
    return;

  // Quick check: if payload doesn't start with '{' or '[', assume it's not JSON
  const char *p = json;
  while (*p && isspace((unsigned char)*p))
    p++;
  if (!*p || (*p != '{' && *p != '['))
  {
    Serial.println("processMqttPayload: payload is not JSON, skipping parse");
    return;
  }

  StaticJsonDocument<256> doc;
  DeserializationError err = deserializeJson(doc, json);
  if (err)
  {
    Serial.print("deserializeJson() failed: ");
    Serial.println(err.c_str());
    return;
  }

  String device_type = "";
  String location = "";
  int mode = -1;

  if (doc.containsKey("device_type"))
    device_type = String((const char *)doc["device_type"]);
  if (doc.containsKey("location"))
    device_type = device_type; // noop in case field missing (keeps compiler happy)
  if (doc.containsKey("location"))
    location = String((const char *)doc["location"]);

  if (doc.containsKey("mode"))
  {
    if (doc["mode"].is<const char *>())
    {
      const char *modeStr = doc["mode"].as<const char *>();
      mode = atoi(modeStr);
    }
    else if (doc["mode"].is<int>())
    {
      mode = doc["mode"].as<int>();
    }
  }

  // store parsed values under mutex
  if (xParsedMutex != NULL)
  {
    if (xSemaphoreTake(xParsedMutex, pdMS_TO_TICKS(200)))
    {
      incoming_device_type = device_type;
      incoming_location = location;
      incoming_mode = mode;
      xSemaphoreGive(xParsedMutex);
    }
  }

  // Apply LED mode immediately for quicker response and diagnostics
  applyLedMode(device_type, location, mode, true);

  Serial.println("[MQTT] Parsed payload:");
  Serial.print("  device_type: ");
  Serial.println(device_type);
  Serial.print("  location:    ");
  Serial.println(location);
  Serial.print("  mode:        ");
  Serial.println(mode);
}

// Apply mode immediately (used for diagnostics & immediate response)
void applyLedMode(const String &device_type, const String &location, int mode, bool log)
{
  // Decide if this device should respond
  bool targetThis = false;
  if (device_type.length() == 0 || device_type.equalsIgnoreCase("light"))
  {
    if (location.length() == 0 || location.equalsIgnoreCase("living_room"))
      targetThis = true;
  }

  if (!targetThis)
  {
    if (log)
      Serial.println("applyLedMode: not targeted -> ignoring");
    return;
  }

  if (log)
  {
    Serial.print("applyLedMode: applying mode ");
    Serial.print(mode);
    Serial.print(" for ");
    Serial.print(device_type);
    Serial.print("/");
    Serial.println(location);
  }

  // Immediately set LEDs for simple modes (non-animated) for immediate feedback
  switch (mode)
  {
    case 0: // off
      Serial.print("applyLedMode: forcing full clear (NUMPIXELS="); Serial.print(NUMPIXELS); Serial.println(")");
      // stop any running effects
      readingActive = false;
      partyActive = false;
      // clear buffer and show immediately
      FastLED.clear(true);
      // also ensure brightness is zero
      FastLED.setBrightness(0);
      safeShow();
      break;
  case 1: // on
    fill_solid(leds, NUMPIXELS, CRGB(255, 244, 214));
    // stop any running effects
    readingActive = false;
    partyActive = false;
    safeShow();
    break;
  case 3: // relax
    FastLED.setBrightness(120);
    fill_solid(leds, NUMPIXELS, CRGB(64, 128, 255));
    readingActive = false;
    partyActive = false;
    safeShow();
    break;
  case 4: // work
    FastLED.setBrightness(230);
    fill_solid(leds, NUMPIXELS, CRGB::White);
    readingActive = false;
    partyActive = false;
    safeShow();
    break;
  case 2: // reading (animated)
    // enable reading effect task
    partyActive = false;
    readingActive = true;
    break;
  case 5: // party (animated)
    // enable party effect task
    readingActive = false;
    partyActive = true;
    break;
  default:
    // animated modes and others will be handled by ledTask in its next loop
    break;
  }
}

// Reading effect: breathing warm yellow (runs in its own task)
void readingEffectTask(void* pvParameters) {
  (void) pvParameters;
  while (true) {
    if (!readingActive) {
      vTaskDelay(pdMS_TO_TICKS(200));
      continue;
    }
    // animate while active
    int step = 0;
    while (readingActive) {
      // triangle wave 0..255
      int v = (step / 4) % 512;
      uint8_t bri = (v < 256) ? v : 511 - v;
      FastLED.setBrightness(map(bri, 0, 255, 50, g_ledBrightness));
      fill_solid(leds, NUMPIXELS, CRGB(255, 180, 60));
      safeShow();
      step++;
      vTaskDelay(pdMS_TO_TICKS(25));
    }
  }
}

// Party effect: rotating rainbow (runs in its own task)
void partyEffectTask(void* pvParameters) {
  (void) pvParameters;
  uint16_t hue = 0;
  while (true) {
    if (!partyActive) {
      vTaskDelay(pdMS_TO_TICKS(200));
      continue;
    }
    while (partyActive) {
      for (int i = 0; i < NUMPIXELS; ++i) leds[i] = CHSV((hue + i * 8) & 0xFF, 255, 255);
      hue += 2;
      safeShow();
      vTaskDelay(pdMS_TO_TICKS(40));
    }
  }
}

void callback(char *topic, byte *payload, unsigned int length)
{
  // Create a null-terminated buffer and pass to processor
  size_t bufSize = length + 1;
  char *buf = (char *)malloc(bufSize);
  if (!buf)
  {
    Serial.println("Failed to allocate buffer for MQTT payload");
    return;
  }
  memcpy(buf, payload, length);
  buf[length] = '\0';

  Serial.print("Message arrived [");
  Serial.print(topic);
  Serial.print("]: ");
  Serial.println(buf);

  processMqttPayload(buf);

  free(buf);
}

bool ensureMqttConnected()
{
  if (client.connected())
    return true;

  Serial.print("Attempting MQTT connection...");
  String clientId = "ESP32Client-" + String((uint32_t)esp_random(), HEX);
  if (client.connect(clientId.c_str(), mqtt_user, mqtt_pw))
  {
    Serial.println("connected");
    client.subscribe(mqtt_topic);
    client.publish(mqtt_topic, "Hello from ESP32");
    return true;
  }
  else
  {
    Serial.print("failed, rc=");
    Serial.println(client.state());
    return false;
  }
}

void mqttTask(void *pvParameters)
{
  (void)pvParameters;
  const TickType_t delay100ms = pdMS_TO_TICKS(100);

  for (;;)
  {
    if (WiFi.status() != WL_CONNECTED)
    {
      // wait for WiFi
      vTaskDelay(pdMS_TO_TICKS(1000));
      continue;
    }

    if (!client.connected())
    {
      if (!ensureMqttConnected())
      {
        // wait a bit before retry
        vTaskDelay(pdMS_TO_TICKS(5000));
        continue;
      }
    }
    client.loop();
    vTaskDelay(delay100ms);
  }
}

void thingSpeakTask(void *pvParameters)
{
  (void)pvParameters;
  for (;;)
  {
    if (WiFi.status() == WL_CONNECTED)
    {
      float humidity = dht.readHumidity();
      float temperature = dht.readTemperature();
      if (isnan(humidity) || isnan(temperature))
      {
        Serial.println("ThingSpeak task: Failed to read from DHT sensor");
      }
      else
      {
        Serial.print("ThingSpeak: temp=");
        Serial.print(temperature);
        Serial.print(" hum=");
        Serial.println(humidity);

        // Try to resolve hostname first for debugging DNS issues
        IPAddress resolvedIP;
        if (WiFi.hostByName("api.thingspeak.com", resolvedIP))
        {
          Serial.print("Resolved api.thingspeak.com -> ");
          Serial.println(resolvedIP);
        }
        else
        {
          Serial.println("DNS resolution failed for api.thingspeak.com");
        }

        HTTPClient http;
        String url = thingspeak_server + "?api_key=" + thingspeak_apiKey +
                     "&field1=" + String(temperature) + "&field2=" + String(humidity);

        Serial.print("ThingSpeak URL: ");
        Serial.println(url);
        http.begin(url);
        int httpCode = http.GET();
        if (httpCode > 0)
        {
          Serial.print("ThingSpeak HTTP code: ");
          Serial.println(httpCode);
          String payload = http.getString();
          if (payload.length())
          {
            Serial.print("ThingSpeak response: ");
            Serial.println(payload);
          }
        }
        else
        {
          Serial.print("ThingSpeak send failed (HTTP): ");
          Serial.println(http.errorToString(httpCode));
          // If connection refused or DNS failed, try HTTPS fallback (port 443)
          Serial.println("Attempting HTTPS fallback on port 443...");
          WiFiClientSecure secureClient;
          secureClient.setInsecure(); // accept any cert (ok for non-production testing)
          HTTPClient https;
          String httpsUrl = String("https://api.thingspeak.com/update?api_key=") + thingspeak_apiKey +
                            "&field1=" + String(temperature) + "&field2=" + String(humidity);
          Serial.print("HTTPS URL: ");
          Serial.println(httpsUrl);
          https.begin(secureClient, httpsUrl);
          int httpsCode = https.GET();
          if (httpsCode > 0)
          {
            Serial.print("ThingSpeak HTTPS code: ");
            Serial.println(httpsCode);
            String payload = https.getString();
            if (payload.length())
            {
              Serial.print("ThingSpeak HTTPS response: ");
              Serial.println(payload);
            }
          }
          else
          {
            Serial.print("ThingSpeak send failed (HTTPS): ");
            Serial.println(https.errorToString(httpsCode));
            if (httpsCode == -1)
              Serial.println("Hint: check network/DNS or firewall blocking outbound HTTP/HTTPS (ports 80/443)");
          }
          https.end();
        }
        http.end();
      }
    }
    else
    {
      Serial.println("ThingSpeak task: WiFi not connected");
    }
    // ThingSpeak requires >= 15s between updates
    vTaskDelay(pdMS_TO_TICKS(15000));
  }
}

void postDbTask(void *pvParameters)
{
  (void)pvParameters;
  for (;;)
  {
    if (WiFi.status() == WL_CONNECTED)
    {
      float temp = dht.readTemperature();
      float hum = dht.readHumidity();
      if (isnan(temp) || isnan(hum))
      {
        Serial.println("DB task: Failed to read DHT");
      }
      else
      {
        Serial.print("POST DB: temp=");
        Serial.print(temp);
        Serial.print(" hum=");
        Serial.println(hum);

        HTTPClient http;
        http.begin(serverName);
        http.addHeader("Content-Type", "application/json");
        String httpRequestData = "{\"temperature\": " + String(temp) + ", \"humidity\": " + String(hum) + "}";
        int httpResponseCode = http.POST(httpRequestData);
        if (httpResponseCode > 0)
        {
          String response = http.getString();
          Serial.print("DB response code: ");
          Serial.println(httpResponseCode);
          Serial.println(response);
        }
        else
        {
          Serial.print("Error on sending POST: ");
          Serial.println(httpResponseCode);
        }
        http.end();
      }
    }
    else
    {
      Serial.println("DB task: WiFi not connected");
    }
    // wait 60s between DB posts
    vTaskDelay(pdMS_TO_TICKS(60000));
  }
}

void setup()
{
  Serial.begin(9600);
  delay(100);

  // start WiFi
  WiFi.begin(ssid, wifi_pw);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED)
  {
    delay(500);
    Serial.print('.');
  }
  Serial.println("\nWiFi connected");

  dht.begin();

  client.setServer(broker_ip, broker_port);
  client.setCallback(callback);

  // create mutex
  xParsedMutex = xSemaphoreCreateMutex();

  // create LED mutex
  xLedMutex = xSemaphoreCreateMutex();

  // Create FreeRTOS tasks
  xTaskCreatePinnedToCore(mqttTask, "MQTT Task", 4096, NULL, 2, NULL, 1);
  xTaskCreatePinnedToCore(thingSpeakTask, "ThingSpeak Task", 4096, NULL, 1, NULL, 1);
  xTaskCreatePinnedToCore(postDbTask, "PostDB Task", 4096, NULL, 1, NULL, 1);

  // Create effect tasks
  xTaskCreatePinnedToCore(readingEffectTask, "Reading Effect Task", 4096, NULL, 1, &readingTaskHandle, 1);
  xTaskCreatePinnedToCore(partyEffectTask, "Party Effect Task", 4096, NULL, 1, &partyTaskHandle, 1);

  // Init FastLED and create LED task
  FastLED.addLeds<WS2812, PIN_LEDRGB, GRB>(leds, NUMPIXELS);
  FastLED.setBrightness(g_ledBrightness);
  xTaskCreatePinnedToCore(ledTask, "LED Task", 4096, NULL, 1, NULL, 1);

  // Note: loop() won't be used when tasks are running, but keep an empty one
}

void loop()
{
  // idle
  vTaskDelay(pdMS_TO_TICKS(1000));
}

// LED control task: reads incoming_device_type/location/mode and updates LEDs
void ledTask(void *pvParameters)
{
  (void)pvParameters;
  int lastMode = -1;
  String lastDevice = "";
  String lastLocation = "";
  uint16_t hue = 0;

  for (;;)
  {
    // copy parsed values under mutex
    String device_type = "";
    String location = "";
    int mode = -1;
    if (xParsedMutex != NULL)
    {
      if (xSemaphoreTake(xParsedMutex, pdMS_TO_TICKS(200)))
      {
        device_type = incoming_device_type;
        location = incoming_location;
        mode = incoming_mode;
        xSemaphoreGive(xParsedMutex);
      }
    }

    // Only control if message targets a light (or device_type empty = global)
    bool targetThis = false;
    if (device_type.length() == 0 || device_type.equalsIgnoreCase("light"))
    {
      // location empty or matches
      if (location.length() == 0 || location.equalsIgnoreCase("living_room"))
        targetThis = true;
    }

    // Log when target or device/location changes
    if (device_type != lastDevice || location != lastLocation)
    {
      Serial.print("LED control: target updated -> device_type='");
      Serial.print(device_type);
      Serial.print("' location='");
      Serial.print(location);
      Serial.println("'");
      lastDevice = device_type;
      lastLocation = location;
    }

    if (!targetThis)
    {
      // turn off LEDs if not targeted
      if (lastMode != -2)
      {
        Serial.println("LED control: not targeted -> turning off LEDs");
        fill_solid(leds, NUMPIXELS, CRGB::Black);
        FastLED.setBrightness(0);
        safeShow();
        lastMode = -2;
      }
      vTaskDelay(pdMS_TO_TICKS(200));
      continue;
    }

    // Ensure brightness reset
    FastLED.setBrightness(g_ledBrightness);
    
    // Diagnostic: print what the task read for mode/device/location
    // Serial.print("LED task read -> device='"); Serial.print(device_type);
    // Serial.print("' location='"); Serial.print(location);
    // Serial.print("' mode="); Serial.println(mode);

    // Log and only announce on mode changes
    if (mode != lastMode)
    {
      const char *modeName = "unknown";
      switch (mode)
      {
      case 0:
        modeName = "turn_off";
        break;
      case 1:
        modeName = "turn_on";
        break;
      case 2:
        modeName = "reading";
        break;
      case 3:
        modeName = "relax";
        break;
      case 4:
        modeName = "work";
        break;
      case 5:
        modeName = "party";
        break;
      }
      Serial.print("LED control: mode changed -> ");
      Serial.print(mode);
      Serial.print(" (");
      Serial.print(modeName);
      Serial.println(")");
    }

    switch (mode)
    {
    case 0: // turn_off
        FastLED.clear(true);
        FastLED.setBrightness(0);
        safeShow();
      break;

    case 1: // turn_on (solid warm white)
      fill_solid(leds, NUMPIXELS, CRGB(255, 244, 214));
      safeShow();
      break;

    case 2:
      // reading effect delegated to readingEffectTask
      break;

    case 3: // relax: soft blue dim
      FastLED.setBrightness(120);
      fill_solid(leds, NUMPIXELS, CRGB(64, 128, 255));
      safeShow();
      break;

    case 4: // work: bright cool white
      FastLED.setBrightness(230);
      fill_solid(leds, NUMPIXELS, CRGB::White);
      safeShow();
      break;

    case 5: // party effect delegated to partyEffectTask
      break;

    default:
      // unknown mode: keep previous
      break;
    }

    // heartbeat log every N loops
    static int hb = 0;
    if (++hb >= 40)
    { // ~2s (40 * 50ms)
      Serial.print("LED task heartbeat: mode=");
      Serial.println(mode);
      hb = 0;
    }

    lastMode = mode;
    vTaskDelay(pdMS_TO_TICKS(50)); // ~20Hz update for animations
  }
}