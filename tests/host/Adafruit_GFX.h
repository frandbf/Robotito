// Adafruit_GFX falso (tests/host): los mismos métodos que usan Ojos.h y Boca.h. No dibuja: mezcla
// cada llamada y sus argumentos en falso::huella, para comparar dos versiones del código.
#pragma once
#include <Arduino.h>

template <typename... T> inline void huellaDe(int id, T... args) {
  falso::mezclar(id);
  (falso::mezclar((int64_t)args), ...);
}
#define HUELLA(...) huellaDe(__VA_ARGS__)

class Adafruit_GFX : public Print {
 public:
  Adafruit_GFX(int16_t w = 0, int16_t h = 0) : _w(w), _h(h) {}
  int16_t width() const { return _w; }
  int16_t height() const { return _h; }
  void drawPixel(int16_t x, int16_t y, uint16_t c) { HUELLA(1, x, y, c); }
  void drawLine(int16_t a, int16_t b, int16_t c, int16_t d, uint16_t k) { HUELLA(2, a, b, c, d, k); }
  void drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t c) { HUELLA(3, x, y, w, c); }
  void drawFastVLine(int16_t x, int16_t y, int16_t h, uint16_t c) { HUELLA(4, x, y, h, c); }
  void drawCircle(int16_t x, int16_t y, int16_t r, uint16_t c) { HUELLA(5, x, y, r, c); }
  void fillCircle(int16_t x, int16_t y, int16_t r, uint16_t c) { HUELLA(6, x, y, r, c); }
  void drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t c) { HUELLA(7, x, y, w, h, c); }
  void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t c) { HUELLA(8, x, y, w, h, c); }
  void drawRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint16_t c) { HUELLA(9, x, y, w, h, r, c); }
  void fillRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint16_t c) { HUELLA(10, x, y, w, h, r, c); }
  void fillTriangle(int16_t a, int16_t b, int16_t c, int16_t d, int16_t e, int16_t f, uint16_t k) { HUELLA(11, a, b, c, d, e, f, k); }
  void fillScreen(uint16_t c) { HUELLA(12, c); }
  void drawChar(int16_t x, int16_t y, unsigned char ch, uint16_t c, uint16_t b, uint8_t s) { HUELLA(13, x, y, ch, c, b, s); }
  void setCursor(int16_t x, int16_t y) { HUELLA(14, x, y); }
  void setTextSize(uint8_t s) { HUELLA(15, s); }
  void setTextColor(uint16_t c) { HUELLA(16, c); }
  void setTextColor(uint16_t c, uint16_t b) { HUELLA(17, c, b); }
  void setTextWrap(bool w) { HUELLA(18, w); }
  void setRotation(uint8_t r) { HUELLA(19, r); }
  void cp437(bool x = true) { HUELLA(20, x); }
  void invertDisplay(bool i) { HUELLA(21, i); }
 protected:
  int16_t _w, _h;
};
