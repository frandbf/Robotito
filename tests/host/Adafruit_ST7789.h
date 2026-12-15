// Adafruit_ST7789 falso (tests/host).
#pragma once
#include <Adafruit_GFX.h>
#define ST77XX_BLACK 0x0000
#define ST77XX_WHITE 0xFFFF
class Adafruit_ST7789 : public Adafruit_GFX {
 public:
  Adafruit_ST7789(int16_t w = 320, int16_t h = 170) : Adafruit_GFX(w, h) {}
  void init(uint16_t, uint16_t, uint8_t = 0) {}
  void setSPISpeed(uint32_t) {}
  void startWrite() {}
  void endWrite() {}
  void setAddrWindow(uint16_t, uint16_t, uint16_t, uint16_t) {}
  void writePixels(uint16_t *, uint32_t, bool = true, bool = false) {}
  static uint16_t color565(uint8_t r, uint8_t g, uint8_t b) { return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)); }
};
