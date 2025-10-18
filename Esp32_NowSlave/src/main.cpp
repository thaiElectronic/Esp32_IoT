#include <esp_now.h>
#include <WiFi.h>

// Cấu trúc dữ liệu nhận (phải giống hệt bên Sender)
typedef struct struct_message {
  float gasPercent;      // Gas level in %
  unsigned long time;    // timestamp
} struct_message;

struct_message incomingData;

// Callback khi nhận dữ liệu
void OnDataRecv(const uint8_t * mac, const uint8_t *incomingDataBytes, int len) {
  // Chuyển MAC sang dạng string dễ đọc
  char macStr[18];
  snprintf(macStr, sizeof(macStr), "%02X:%02X:%02X:%02X:%02X:%02X",
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

  // Copy dữ liệu vào struct
  memcpy(&incomingData, incomingDataBytes, sizeof(incomingData));

  // In dữ liệu ra Serial
  Serial.print("Received from ");
  Serial.print(macStr);
  Serial.print(" | Gas: ");
  Serial.print(incomingData.gasPercent, 1);
  Serial.print(" % | Time: ");
  Serial.println(incomingData.time);
}

void setup() {
  Serial.begin(115200);
  WiFi.mode(WIFI_STA);

  Serial.print("Receiver MAC: ");
  Serial.println(WiFi.macAddress());

  // Khởi tạo ESP-NOW
  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return;
  }

  // Đăng ký callback nhận dữ liệu
  esp_now_register_recv_cb(OnDataRecv);

  Serial.println("ESP-NOW Receiver Ready");
}

void loop() {
  // Không cần gì trong loop, mọi việc xử lý tự động trong callback
}
