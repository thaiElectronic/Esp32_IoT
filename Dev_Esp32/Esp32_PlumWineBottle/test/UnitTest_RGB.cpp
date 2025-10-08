#include <WiFi.h>
#include <HTTPClient.h>
#include "user_define.h"
#include "Adafruit_NeoPixel.h"
#include <FastLED.h>

// ---------------------------------------------------------------------------
// Function prototypes (forward declarations)
// These declare each function implemented later so the file is presented
// in a prototype-first style as requested.
void setAll(CRGB color, uint8_t brightness = 128);

// Mood functions
void moodReading();
void moodSleep();
void moodFocus();
void moodParty();
void moodChill();

// Effects
void rainbowFlash();
void strobeRedBlue();
void rainbowScanner();
void randomBlink();

// Arduino lifecycle
void setup();
void loop();

// ---------------------------------------------------------------------------

Adafruit_NeoPixel pixels(NUMPIXELS, PIN_LEDRGB, NEO_GRB + NEO_KHZ800);
CRGB leds[NUMPIXELS];
#define DELAY_TIME 50


// Hàm chung để set màu và độ sáng
void setAll(CRGB color, uint8_t brightness = 128) {
  FastLED.setBrightness(brightness);
  for(int i = 0; i < NUMPIXELS; i++){
    leds[i] = color;
  }
  FastLED.show();
}

// ===== 1. Đọc sách =====
// Ánh sáng vàng nhạt, độ sáng vừa đủ, không nhấp nháy
void moodReading() {
  CRGB warmYellow = CRGB(255, 244, 214); // vàng nhạt
  setAll(warmYellow, 150);               // brightness vừa phải
}

// ===== 2. Ngủ / thư giãn =====
// Ánh sáng xanh dương nhạt, giảm sáng, mờ dần
void moodSleep() {
  CRGB softBlue = CRGB(64, 64, 255);
  setAll(softBlue, 50);                  // mờ, thư giãn
}

// ===== 3. Làm việc tập trung =====
// Trắng sáng, ánh sáng trung tính, ổn định
void moodFocus() {
  CRGB neutralWhite = CRGB(255, 255, 255);
  setAll(neutralWhite, 200);             // sáng rõ, nhưng không chói
}

// ===== 4. Party / sôi động =====
// Nhấp nháy nhiều màu, ánh sáng mạnh, nhanh
void moodParty() {
  for(int i = 0; i < NUMPIXELS; i++){
    leds[i] = CHSV(random(0,255), 255, 255);
  }
  FastLED.setBrightness(255);
  FastLED.show();
  delay(100);
}

// ===== 5. Thư giãn / đọc truyện tranh / chill =====
// Gradient màu xanh lá – tím nhẹ, chậm chuyển màu
void moodChill() {
  static uint8_t hue = 100; // bắt đầu từ xanh lá
  for(int i = 0; i < NUMPIXELS; i++){
    leds[i] = CHSV(hue + i*5, 128, 100);
  }
  hue += 1;
  FastLED.show();
  delay(100);
}

// ===== Hiệu ứng 1: Rainbow nhấp nháy =====
void rainbowFlash() {
  static uint8_t hue = 0;
  for(int i = 0; i < NUMPIXELS; i++){
    leds[i] = CHSV(hue + i * 10, 255, 255);
  }
  hue += 5;
  FastLED.show();
  delay(DELAY_TIME);
}

// ===== Hiệu ứng 2: Strobe màu đỏ xanh =====
void strobeRedBlue() {
  static bool toggle = false;
  for(int i = 0; i < NUMPIXELS; i++){
    leds[i] = toggle ? CRGB::Red : CRGB::Blue;
  }
  toggle = !toggle;
  FastLED.show();
  delay(100);
}

// ===== Hiệu ứng 3: Chạy cầu vồng kiểu “larson scanner” =====
void rainbowScanner() {
  static int pos = 0;
  for(int i = 0; i < NUMPIXELS; i++){
    int distance = abs(i - pos);
    leds[i] = CHSV((pos * 20 + i * 15) % 255, 255, 255 / (distance + 1));
  }
  pos = (pos + 1) % NUMPIXELS;
  FastLED.show();
  delay(100);
}

// ===== Hiệu ứng 4: Đèn nhấp nháy random “psycho” =====
void randomBlink() {
  for(int i = 0; i < NUMPIXELS; i++){
    leds[i] = CRGB(random(0,255), random(0,255), random(0,255));
  }
  FastLED.show();
  delay(50);
}

void setup() {
  Serial.begin(9600);
  FastLED.addLeds<WS2812, PIN_LEDRGB, GRB>(leds, NUMPIXELS);
  FastLED.clear();
  FastLED.show();

}

void loop() {
  // rainbowFlash();
  // strobeRedBlue();
  // rainbowScanner();
  // randomBlink();

  moodReading();  delay(3000);
  moodSleep();    delay(3000);
  moodFocus();    delay(3000);
  for(int i=0;i<10;i++) moodParty();
  for(int i=0;i<20;i++) moodChill();
}
