// nanoESP32-C6 + 2.9" 黑白紅電子紙：序列埠圖片接收器
// 圖片由電腦上的 send_image.py 傳來，只放在 RAM，不寫入 flash。
// 接線與 eink_hello 相同。兩個 Type-C 埠（CH343 與 ESP32-C6 原生 USB）都能用。
//
// 協定（115200 8N1）
//   電腦 "EPD?"                                     -> 板子 "EPD-READY 296x128"
//   電腦 "EPD!" + 模式(F 快刷 / Q 完整) + CRC32(LE) + 9472 bytes
//     -> "EPD-RECEIVED"，刷新完 "EPD-DONE <毫秒>"，失敗 "EPD-ERROR <原因>"
//   資料為黑色 4736 bytes + 紅色 4736 bytes，橫向由左至右、由上而下，1 = 上色

#include <SPI.h>
#include <HWCDC.h>
#include <esp_rom_crc.h>

const int PIN_SCK = 21, PIN_MOSI = 19, PIN_CS = 18;
const int PIN_DC = 22, PIN_RST = 23, PIN_BUSY = 20;
const int W = 296, H = 128;
const size_t PLANE = W / 8 * H;

uint8_t frame[PLANE * 2];

HWCDC usbPort;          // ESP32-C6 原生 USB 埠；Serial 是 CH343 埠
Stream *io = &Serial;   // 目前這張圖來自哪個埠，就回覆到哪個埠

// 寫入溫度暫存器的假溫度（攝氏）。面板在高溫時用較短的波形，所以刷新較快。
const uint8_t FAST_TEMP = 0x5A;  // 90，Waveshare 2.9" B V4 的快刷設定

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
      io->println("Busy Timeout!");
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
    bool on = img[y * (W / 8) + x / 8] & (0x80 >> (x % 8));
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
  writeRam(0x24, frame, true);   // 0 = 黑
  writeRam(0x26, frame + PLANE, false);    // 1 = 紅

  bool ok = activate(fast ? 0xC7 : 0xF7, 45000);
  cmd(0x10, {0x01});  // 面板深度睡眠
  return ok;
}

bool readExact(uint8_t *dst, size_t n) {
  io->setTimeout(3000);
  return io->readBytes(dst, n) == n;
}

void receiveImage() {
  uint8_t head[5];
  if (!readExact(head, sizeof(head)) || !readExact(frame, sizeof(frame))) {
    io->println("EPD-ERROR timeout");
    return;
  }
  uint32_t want = head[1] | head[2] << 8 | head[3] << 16 | (uint32_t)head[4] << 24;
  if (esp_rom_crc32_le(0, frame, sizeof(frame)) != want) {
    io->println("EPD-ERROR crc");
    return;
  }
  io->println("EPD-RECEIVED");
  uint32_t t0 = millis();
  if (refresh(head[0] != 'Q'))
    io->printf("EPD-DONE %lu\n", (unsigned long)(millis() - t0));
  else
    io->println("EPD-ERROR panel");
}

void setup() {
  Serial.setRxBufferSize(16384);
  Serial.begin(115200);
  usbPort.setRxBufferSize(16384);
  usbPort.begin();
  pinMode(PIN_CS, OUTPUT);
  digitalWrite(PIN_CS, HIGH);
  pinMode(PIN_DC, OUTPUT);
  pinMode(PIN_RST, OUTPUT);
  digitalWrite(PIN_RST, HIGH);
  pinMode(PIN_BUSY, INPUT);
  SPI.begin(PIN_SCK, -1, PIN_MOSI, -1);
  Serial.println("EPD-READY 296x128");
}

void poll(Stream &port, char last[4]) {
  while (port.available()) {
    memmove(last, last + 1, 3);
    last[3] = port.read();
    if (memcmp(last, "EPD?", 4) == 0) {
      port.println("EPD-READY 296x128");
    } else if (memcmp(last, "EPD!", 4) == 0) {
      memset(last, 0, 4);
      io = &port;
      receiveImage();
    }
  }
}

void loop() {
  static char lastUart[4], lastUsb[4];
  poll(Serial, lastUart);
  poll(usbPort, lastUsb);
  delay(2);
}
