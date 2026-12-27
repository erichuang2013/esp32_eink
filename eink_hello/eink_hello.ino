// nanoESP32-C6 + 2.9" 電子紙 (296x128) Hello World
// 面板標示：ZJYE290S08ROG01
// 函式庫：GxEPD2、Adafruit GFX Library（用 Arduino IDE 的程式庫管理員安裝）
//
// 接線（電子紙模組 -> 開發板）
//   VCC -> 3V3    GND -> GND
//   SCL/CLK -> 21   SDA/DIN -> 19   CS -> 18
//   DC -> 22        RES/RST -> 23      BUSY -> 20

// 面板顏色：1 = 黑白紅（由料號 "R" 推測，刷新約 27 秒），0 = 黑白（約 4 秒）。
// 若畫面不對，改這裡再試。
#define PANEL_3COLOR 1

#include <SPI.h>
#if PANEL_3COLOR
#include <GxEPD2_3C.h>
#else
#include <GxEPD2_BW.h>
#endif
#include <Fonts/FreeSansBold18pt7b.h>

const int PIN_SCK = 21, PIN_MOSI = 19, PIN_CS = 18;
const int PIN_DC = 22, PIN_RST = 23, PIN_BUSY = 20;

#if PANEL_3COLOR
GxEPD2_3C<GxEPD2_290_C90c, GxEPD2_290_C90c::HEIGHT> display(
    GxEPD2_290_C90c(PIN_CS, PIN_DC, PIN_RST, PIN_BUSY));
#else
GxEPD2_BW<GxEPD2_290_BS, GxEPD2_290_BS::HEIGHT> display(
    GxEPD2_290_BS(PIN_CS, PIN_DC, PIN_RST, PIN_BUSY));
#endif

const char TEXT[] = "Hello World";

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("e-ink: start");

  SPI.begin(PIN_SCK, -1, PIN_MOSI, PIN_CS);
  display.init(115200, true, 2, false);

  display.setRotation(1);  // 橫向 296 x 128
  display.setFont(&FreeSansBold18pt7b);
  display.setTextColor(GxEPD_BLACK);
  display.setTextWrap(false);

  // 量出文字外框後置中
  int16_t bx, by;
  uint16_t bw, bh;
  display.getTextBounds(TEXT, 0, 0, &bx, &by, &bw, &bh);
  int16_t x = (display.width() - bw) / 2 - bx;
  int16_t y = (display.height() - bh) / 2 - by;

  display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(GxEPD_WHITE);
    display.setCursor(x, y);
    display.print(TEXT);
  } while (display.nextPage());

  display.hibernate();  // 斷電後畫面仍會保留
  Serial.println("e-ink: done");
}

void loop() {}
