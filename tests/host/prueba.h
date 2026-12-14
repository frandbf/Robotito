// Mini marco de pruebas, sin dependencias. Cada PRUEBA se registra sola; principal.cpp las corre.
#pragma once

#include <math.h>
#include <stdio.h>
#include <string.h>

struct Prueba {
  const char *nombre;
  void (*correr)();
  Prueba *siguiente;
};

inline Prueba *&primeraPrueba() { static Prueba *p = nullptr; return p; }
inline int &fallas() { static int n = 0; return n; }

struct RegistroPrueba {
  Prueba p;
  RegistroPrueba(const char *nombre, void (*correr)()) : p{nombre, correr, primeraPrueba()} { primeraPrueba() = &p; }
};

#define PRUEBA(nombre)                                         \
  static void nombre();                                        \
  static RegistroPrueba registro_##nombre(#nombre, nombre);    \
  static void nombre()

inline void falla(const char *archivo, int linea, const char *que) {
  fprintf(stderr, "  %s:%d: %s\n", archivo, linea, que);
  fallas()++;
}

#define VERDAD(c) do { if (!(c)) falla(__FILE__, __LINE__, "se esperaba verdadero: " #c); } while (0)
#define IGUAL(a, b) do { long long _a = (long long)(a), _b = (long long)(b); if (_a != _b) {           \
    char _m[200]; snprintf(_m, sizeof(_m), "%s = %lld, se esperaba %lld", #a, _a, _b);            \
    falla(__FILE__, __LINE__, _m); } } while (0)
#define IGUAL_TEXTO(a, b) do { const char *_a = (a), *_b = (b); if (strcmp(_a, _b) != 0) {          \
    char _m[400]; snprintf(_m, sizeof(_m), "%s = \"%s\", se esperaba \"%s\"", #a, _a, _b);        \
    falla(__FILE__, __LINE__, _m); } } while (0)
// |a - b| <= tol · max(1, |b|): error relativo para números grandes, absoluto cerca de 0
#define CERCA(a, b, tol) do { double _a = (a), _b = (b); double _e = fabs(_a - _b) / fmax(1.0, fabs(_b)); \
    if (!(_e <= (tol))) { char _m[200]; snprintf(_m, sizeof(_m), "%s = %.9g, se esperaba %.9g (error %.2g)", #a, _a, _b, _e); \
    falla(__FILE__, __LINE__, _m); } } while (0)
