// Arduino.h falso para compilar en el computador lo que no toca hardware (tests/host).
// Solo trae lo que usan los archivos probados; agrega aquí lo que haga falta, no en el código.
#pragma once

#include <ctype.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

// El reloj lo mueve cada prueba: falso::ms = 0x80000000UL + 1000 simula 24,9 días encendido.
namespace falso { inline uint32_t ms = 0; }
inline uint32_t millis() { return falso::ms; }
inline uint32_t micros() { return falso::ms * 1000UL; }
inline void delay(uint32_t ms) { falso::ms += ms; }

// random() propio (xorshift32): rand() da otra secuencia en macOS que en Linux, y la huella de
// probar_plazos.cpp tiene que dar lo mismo en los dos.
namespace falso {
inline uint32_t azar = 2463534242UL;
inline uint32_t siguiente() { azar ^= azar << 13; azar ^= azar >> 17; azar ^= azar << 5; return azar; }
// Lo que dibujan las pantallas falsas y lo que escribe Print, mezclado (FNV-1a de 64 bits).
inline uint64_t huella = 14695981039346656037ULL;
inline void mezclar(int64_t v) {
  for (int i = 0; i < 8; i++) { huella ^= (uint8_t)(v >> (8 * i)); huella *= 1099511628211ULL; }
}
}  // namespace falso
inline long random(long hasta) { return hasta > 0 ? (long)(falso::siguiente() % (uint32_t)hasta) : 0; }
inline long random(long desde, long hasta) { return hasta > desde ? desde + random(hasta - desde) : desde; }
inline void randomSeed(unsigned long s) { falso::azar = s ? (uint32_t)s : 1; }

#ifndef min
#define min(a, b) ((a) < (b) ? (a) : (b))
#define max(a, b) ((a) > (b) ? (a) : (b))
#endif
#define constrain(x, lo, hi) ((x) < (lo) ? (lo) : ((x) > (hi) ? (hi) : (x)))
#define PI 3.14159265358979f

#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
#define pgm_read_dword(p) (*(const uint32_t *)(p))
#define pgm_read_ptr(p) (*(void *const *)(p))
class __FlashStringHelper;
#define F(s) (reinterpret_cast<const __FlashStringHelper *>(s))

#define INPUT 0
#define OUTPUT 1
#define LOW 0
#define HIGH 1
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
inline int digitalRead(int) { return 0; }
inline void analogWrite(int, int) {}
inline int analogRead(int) { return 0; }
enum { A0 = 14, A1, A2, A3, A4, A5, A6, A7 };
typedef uint8_t byte;

class String {
 public:
  String(const char *s = "") : _s(s ? s : "") {}
  const char *c_str() const { return _s.c_str(); }
  unsigned int length() const { return (unsigned)_s.size(); }
  bool equals(const String &o) const { return _s == o._s; }
  bool equalsIgnoreCase(const String &o) const { return strcasecmp(c_str(), o.c_str()) == 0; }
  bool operator==(const char *o) const { return _s == o; }
  char operator[](unsigned int i) const { return i < _s.size() ? _s[i] : 0; }
  void toLowerCase() { for (auto &c : _s) c = (char)tolower((unsigned char)c); }
  void trim() { while (!_s.empty() && isspace((unsigned char)_s.back())) _s.pop_back(); while (!_s.empty() && isspace((unsigned char)_s[0])) _s.erase(0, 1); }
 private:
  std::string _s;
};

// Print falso: lo que se imprime se descarta (las pruebas miran el estado, no la pantalla).
class Print {
 public:
  virtual ~Print() {}
  virtual size_t write(uint8_t c) { falso::mezclar(1000 + c); return 1; }
  size_t write(const char *s) { size_t n = 0; while (s && s[n]) write((uint8_t)s[n++]); return n; }
  size_t write(const uint8_t *, size_t n) { return n; }
  size_t print(const char *s) { return write(s); }
  size_t print(const __FlashStringHelper *s) { return write((const char *)s); }
  size_t print(char c) { return write((uint8_t)c); }
  size_t print(long n, int = 10) { char b[24]; snprintf(b, sizeof(b), "%ld", n); return write(b); }
  size_t print(int n, int b = 10) { return print((long)n, b); }
  size_t print(unsigned long n, int = 10) { char b[24]; snprintf(b, sizeof(b), "%lu", n); return write(b); }
  size_t print(unsigned int n, int b = 10) { return print((unsigned long)n, b); }
  size_t print(double, int = 2) { return 1; }
  size_t print(const String &s) { return write(s.c_str()); }
  template <typename T> size_t println(T v) { return print(v) + 1; }
  size_t println() { return 1; }
};
