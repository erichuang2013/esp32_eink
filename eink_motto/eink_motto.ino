// nanoESP32-C6 + 2.9" 黑白紅電子紙：格言「障礙即道路」
// 接線與 eink_hello 相同；直接驅動 SSD1680，不需要 GxEPD2
//
// 開機        畫面和上次相同就不刷新；不同才用快刷更新
// 短按 BOOT   快刷
// 長按 BOOT   完整刷新（閃爍較多，紅色最飽滿，可清殘影）

#include <SPI.h>
#include <Preferences.h>
#include <esp_rom_crc.h>
#include "image.h"

const int PIN_SCK = 21, PIN_MOSI = 19, PIN_CS = 18;
const int PIN_DC = 22, PIN_RST = 23, PIN_BUSY = 20, PIN_BOOT = 9;
const int W = 296, H = 128;  // 橫向圖片尺寸；面板本身是 128 x 296

// 寫入溫度暫存器的假溫度（攝氏）。面板在高溫時用較短的波形，所以刷新較快。
const uint8_t FAST_TEMP = 0x5A;  // 90，Waveshare 2.9" B V4 的快刷設定

Preferences prefs;

void send(uint8_t v, bool isData) {
  SPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
  digitalWrite(PIN_DC, isData);
  digitalWrite(PIN_CS, LOW);
  SPI.transfer(v);
  digitalWrite(PIN_CS, HIGH);
  SPI.endTransaction();
}
void cmd(uint8_t c) { send(c, false); }
void cmd(uint8_t c, std::initializer_list<uint8_t> d) {
  send(c, false);
  for (uint8_t v : d) send(v, true);
}

// BUSY 為高電位時面板忙碌
bool waitIdle(uint32_t timeoutMs) {
  delay(2);
  uint32_t t0 = millis();
  while (digitalRead(PIN_BUSY) == HIGH) {
    if (millis() - t0 > timeoutMs) {
      Serial.println("Busy Timeout!");
      return false;
    }
    delay(5);
  }
  return true;
}
bool activate(uint8_t sequence, uint32_t timeoutMs) {
  cmd(0x22, {sequence});
  cmd(0x20);
  return waitIdle(timeoutMs);
}

// 橫向圖片轉成面板的直向記憶體排列
uint8_t panelByte(const uint8_t *img, int row, int col) {
  uint8_t out = 0;
  for (int b = 0; b < 8; b++) {
    int x = row, y = H - 1 - (col * 8 + b);
    bool on = pgm_read_byte(&img[y * (W / 8) + x / 8]) & (0x80 >> (x % 8));
    out = (out << 1) | on;
  }
  return out;
}
void writeRam(uint8_t ram, const uint8_t *img, bool invert) {
  cmd(0x4E, {0x00});
  cmd(0x4F, {0x00, 0x00});
  cmd(ram);
  for (int row = 0; row < W; row++)
    for (int col = 0; col < H / 8; col++) {
      uint8_t v = panelByte(img, row, col);
      send(invert ? (uint8_t)~v : v, true);
    }
}

bool refresh(bool fast) {
  Serial.println(fast ? "refresh: fast" : "refresh: full");
  digitalWrite(PIN_RST, HIGH); delay(10);
  digitalWrite(PIN_RST, LOW);  delay(10);
  digitalWrite(PIN_RST, HIGH); delay(10);
  if (!waitIdle(2000)) return false;
  cmd(0x12);
  delay(10);
  if (!waitIdle(2000)) return false;

  cmd(0x18, {0x80});  // 內建溫度感測器
  if (fast) {
    if (!activate(0xB1, 2000)) return false;
    cmd(0x1A, {FAST_TEMP, 0x00});
    if (!activate(0x91, 2000)) return false;  // 依假溫度載入短波形
  }
  cmd(0x01, {0x27, 0x01, 0x00});
  cmd(0x11, {0x03});
  cmd(0x3C, {0x05});
  cmd(0x21, {0x00, 0x80});
  cmd(0x44, {0x00, 0x0F});
  cmd(0x45, {0x00, 0x00, 0x27, 0x01});
  writeRam(0x24, IMG_BLACK, true);   // 0 = 黑
  writeRam(0x26, IMG_RED, false);    // 1 = 紅

  uint32_t t0 = millis();
  bool ok = activate(fast ? 0xC7 : 0xF7, 45000);
  Serial.printf("refresh time: %.1f s\n", (millis() - t0) / 1000.0);
  cmd(0x10, {0x01});  // 面板深度睡眠
  return ok;
}

uint32_t imageId() {
  uint32_t c = esp_rom_crc32_le(0, IMG_BLACK, sizeof(IMG_BLACK));
  return esp_rom_crc32_le(c, IMG_RED, sizeof(IMG_RED));
}
void show(bool fast) {
  prefs.remove("shown");  // 刷新中途斷電，下次開機就會重畫
  if (refresh(fast)) prefs.putUInt("shown", imageId());
}

void setup() {
  Serial.begin(115200);
  delay(300);
  pinMode(PIN_CS, OUTPUT);
  digitalWrite(PIN_CS, HIGH);
  pinMode(PIN_DC, OUTPUT);
  pinMode(PIN_RST, OUTPUT);
  digitalWrite(PIN_RST, HIGH);
  pinMode(PIN_BUSY, INPUT);
  pinMode(PIN_BOOT, INPUT_PULLUP);
  SPI.begin(PIN_SCK, -1, PIN_MOSI, -1);
  prefs.begin("eink", false);

  if (prefs.isKey("shown") && prefs.getUInt("shown") == imageId())
    Serial.println("same picture, refresh skipped");
  else
    show(true);
}

void loop() {
  if (digitalRead(PIN_BOOT) == LOW) {
    uint32_t t0 = millis();
    while (digitalRead(PIN_BOOT) == LOW) delay(10);
    uint32_t held = millis() - t0;
    if (held > 30) show(held < 1000);
  }
  delay(20);
}
