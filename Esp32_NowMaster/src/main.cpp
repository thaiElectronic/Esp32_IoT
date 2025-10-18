#include <esp_now.h>
#include <WiFi.h>

#define GAS_PIN 34       
#define NUM_SAMPLES 50   

typedef struct struct_message {
  float gasPercent;   // Gas level in %
  unsigned long time; 
} struct_message;

struct_message myData;

// MAC của board nhận
// Thay bằng MAC chính xác của Receiver
uint8_t receiverAddress[] = {0xCC, 0xDB, 0xA7, 0x3F, 0xCC, 0xC8};

esp_now_peer_info_t peerInfo;

void OnDataSent(const uint8_t *mac_addr, esp_now_send_status_t status) {
  Serial.print("Send Status: ");
  Serial.println(status == ESP_NOW_SEND_SUCCESS ? "Success" : "Fail");
}

void setup() {
  Serial.begin(115200);
  WiFi.mode(WIFI_STA);

  Serial.print("Sender MAC: ");
  Serial.println(WiFi.macAddress());

  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return;
  }

  esp_now_register_send_cb(OnDataSent);

  memcpy(peerInfo.peer_addr, receiverAddress, 6);
  peerInfo.channel = 0;
  peerInfo.encrypt = false;

  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("Failed to add peer");
    return;
  }

  Serial.println("ESP-NOW Sender Ready");
}

void loop() {
  float sum = 0;

  // Lấy 50 mẫu
  for (int i = 0; i < NUM_SAMPLES; i++) {
    int raw = analogRead(GAS_PIN);
    float voltage = (float)raw * 3.3 / 4095; // 0–3.3V
    sum += voltage;
    delay(10);
  }

  // Tính trung bình
  float avgVoltage = sum / NUM_SAMPLES;

  // Chuyển sang % (0V -> 0%, 3.3V -> 100%)
  // myData.gasPercent = (avgVoltage / 3.3) * 100.0;
   myData.gasPercent = 20;
  myData.time = millis();

  // Gửi dữ liệu
  esp_err_t result = esp_now_send(receiverAddress, (uint8_t*)&myData, sizeof(myData));

  if (result == ESP_OK) {
    Serial.print("Sent → Gas: ");
    Serial.print(myData.gasPercent, 1);
    Serial.print(" % | Time: ");
    Serial.println(myData.time);
  } else {
    Serial.println("Error sending data");
  }

  delay(2000);
}
