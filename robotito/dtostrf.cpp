// El núcleo de Arduino trae un dtostrf (lo usa String(float)) que obliga a incluir el printf
// con decimales y su librería de doble precisión: unos 6 KB. Robotito no convierte floats a
// String (para los decimales usa decimal() en Web.ino), así que esta versión mínima ocupa su
// lugar y el enlazador no carga la del núcleo. Así el programa cabe en la actualización por WiFi.
#include <Arduino.h>  // ltoa

extern "C" char *dtostrf(double v, signed char ancho, unsigned char dec, char *s) {
  (void)ancho;
  (void)dec;
  ltoa((long)v, s, 10);
  return s;
}
