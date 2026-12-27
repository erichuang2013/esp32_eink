// nanoESP32-C6 + 2.9" 黑白紅電子紙：紅色測試圖
// 接線與 eink_hello 相同
#include <SPI.h>
#include <GxEPD2_3C.h>
#include "image.h"

const int PIN_SCK = 21, PIN_MOSI = 19, PIN_CS = 18;
const int PIN_DC = 22, PIN_RST = 23, PIN_BUSY = 20;

GxEPD2_3C<GxEPD2_290_C90c, GxEPD2_290_C90c::HEIGHT> display(
    GxEPD2_290_C90c(PIN_CS, PIN_DC, PIN_RST, PIN_BUSY));

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("red test: start");
  SPI.begin(PIN_SCK, -1, PIN_MOSI, PIN_CS);
  display.init(115200, true, 2, false);
  display.setRotation(1);
  display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(GxEPD_WHITE);
    display.drawBitmap(0, 0, IMG_BLACK, 296, 128, GxEPD_BLACK);
    display.drawBitmap(0, 0, IMG_RED, 296, 128, GxEPD_RED);
  } while (display.nextPage());
  display.hibernate();
  Serial.println("red test: done");
}

void loop() {}
