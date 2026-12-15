// Adafruit_GFX falso (tests/host): los mismos métodos que usan Ojos.h y Boca.h, sin dibujar nada.
#pragma once
#include <Arduino.h>

class Adafruit_GFX : public Print {
 public:
  Adafruit_GFX(int16_t w = 0, int16_t h = 0) : _w(w), _h(h) {}
  int16_t width() const { return _w; }
  int16_t height() const { return _h; }
  void drawPixel(int16_t, int16_t, uint16_t) {}
  void drawLine(int16_t, int16_t, int16_t, int16_t, uint16_t) {}
  void drawFastHLine(int16_t, int16_t, int16_t, uint16_t) {}
  void drawFastVLine(int16_t, int16_t, int16_t, uint16_t) {}
  void drawCircle(int16_t, int16_t, int16_t, uint16_t) {}
  void fillCircle(int16_t, int16_t, int16_t, uint16_t) {}
  void drawRect(int16_t, int16_t, int16_t, int16_t, uint16_t) {}
  void fillRect(int16_t, int16_t, int16_t, int16_t, uint16_t) {}
  void drawRoundRect(int16_t, int16_t, int16_t, int16_t, int16_t, uint16_t) {}
  void fillRoundRect(int16_t, int16_t, int16_t, int16_t, int16_t, uint16_t) {}
  void fillTriangle(int16_t, int16_t, int16_t, int16_t, int16_t, int16_t, uint16_t) {}
  void fillScreen(uint16_t) {}
  void drawChar(int16_t, int16_t, unsigned char, uint16_t, uint16_t, uint8_t) {}
  void setCursor(int16_t, int16_t) {}
  void setTextSize(uint8_t) {}
  void setTextColor(uint16_t) {}
  void setTextColor(uint16_t, uint16_t) {}
  void setTextWrap(bool) {}
  void setRotation(uint8_t) {}
  void cp437(bool = true) {}
  void invertDisplay(bool) {}
 protected:
  int16_t _w, _h;
};
