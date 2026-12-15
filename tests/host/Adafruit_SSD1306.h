// Adafruit_SSD1306 falso (tests/host).
#pragma once
#include <Adafruit_GFX.h>
#define SSD1306_BLACK 0
#define SSD1306_WHITE 1
#define SSD1306_INVERSE 2
class Adafruit_SSD1306 : public Adafruit_GFX {
 public:
  Adafruit_SSD1306(int16_t w = 128, int16_t h = 64) : Adafruit_GFX(w, h) {}
  void clearDisplay() { HUELLA(30); }
  void display() { HUELLA(31); }
};
