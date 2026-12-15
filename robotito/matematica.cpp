// Funciones matemáticas sin doble precisión.
//
// La librería de esta placa (newlib) calcula expf, logf y powf por dentro con double, y
// sqrtf, fmodf y asinf revisan sus errores con double; la conversión de enteros de 64 bits
// a float (__aeabi_l2f, la usa el sensor BMP280) también. El Cortex-M0 no tiene unidad de
// coma flotante, así que eso arrastra unos 6 KB de librería de doble precisión. Estas
// versiones (todo en float) ocupan su lugar: el enlazador ya no carga las de la librería y
// el programa cabe en la actualización por WiFi.
#include <math.h>
#include <stdint.h>

extern "C" {
float __ieee754_sqrtf(float);
float __ieee754_fmodf(float, float);
float __ieee754_asinf(float);

float sqrtf(float x) { return __ieee754_sqrtf(x); }
float fmodf(float x, float y) { return __ieee754_fmodf(x, y); }
float asinf(float x) { return __ieee754_asinf(x); }

// ln(x) = ln(m) + e·ln2, con x = m·2^e y m en [0.5, 1): serie de atanh (error < 1e-7)
float logf(float x) {
  if (!(x > 0)) return x == 0 ? -INFINITY : NAN;
  if (isinf(x)) return x;
  int e;
  float m = frexpf(x, &e);
  if (m < 0.70710678f) { m *= 2; e--; }  // m en [0.707, 1.414): la serie converge rápido
  float z = (m - 1) / (m + 1), z2 = z * z;
  float s = z * (2 + z2 * (2.0f / 3 + z2 * (2.0f / 5 + z2 * (2.0f / 7 + z2 * (2.0f / 9)))));
  return s + e * 0.69314718f;
}

// e^x = 2^n · e^r, con |r| <= ln2/2: Taylor de 8 términos. Error relativo < 1e-7 con |x| <= 5,
// el rango que usa Robotito; crece con |x| (hasta ~4e-6 cerca de 88) porque ln 2 va en una sola
// constante float y su error se multiplica por n. Partirla en dos lo arreglaría (#21).
float expf(float x) {
  if (isnan(x)) return x;
  if (x > 88.7f) return INFINITY;
  if (x < -103.9f) return 0;
  int n = (int)lroundf(x * 1.44269504f);
  float r = x - n * 0.69314718f;
  float p = 1 + r * (1 + r * (0.5f + r * (1.0f / 6 + r * (1.0f / 24 + r * (1.0f / 120 + r * (1.0f / 720 + r * (1.0f / 5040)))))));
  return ldexpf(p, n);
}

float powf(float b, float e) {
  if (e == 0) return 1;
  if (b == 0) return e > 0 ? 0 : INFINITY;
  if (b < 0) {  // solo exponentes enteros tienen sentido con base negativa
    float ei = roundf(e);
    if (ei != e) return NAN;
    float r = expf(e * logf(-b));
    return ((long)ei & 1) ? -r : r;
  }
  return expf(e * logf(b));
}

// Entero de 64 bits a float sin pasar por double (lo usa Adafruit_BMP280::readPressure)
float __aeabi_l2f(long long v) {
  bool neg = v < 0;
  unsigned long long u = neg ? 0ULL - (unsigned long long)v : (unsigned long long)v;
  float r = (float)(uint32_t)(u >> 32) * 4294967296.0f + (float)(uint32_t)u;
  return neg ? -r : r;
}
}
