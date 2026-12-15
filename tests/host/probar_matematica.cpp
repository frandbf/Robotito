// Funciones matemáticas en float de robotito/matematica.cpp, comparadas con las del computador.
// matematica.cpp reemplaza logf, expf, powf... de la librería; aquí se incluye con otros nombres
// (rbt_*) para no chocar con las del computador.
#include <math.h>

#include "prueba.h"

#define sqrtf rbt_sqrtf
#define fmodf rbt_fmodf
#define asinf rbt_asinf
#define logf rbt_logf
#define expf rbt_expf
#define powf rbt_powf
#define __aeabi_l2f rbt_l2f
// En la placa estas vienen de newlib; en el computador basta con las estándar.
extern "C" {
static float __ieee754_sqrtf(float x) { return sqrt(x); }
static float __ieee754_fmodf(float x, float y) { return fmod(x, y); }
static float __ieee754_asinf(float x) { return asin(x); }
}
#include "../../robotito/matematica.cpp"
#undef sqrtf
#undef fmodf
#undef asinf
#undef logf
#undef expf
#undef powf

// Error relativo máximo aceptado. Las series de matematica.cpp prometen < 1e-7; float tiene
// ~6e-8 de resolución, así que se deja algo de holgura para el redondeo.
static const double TOL = 5e-7;

PRUEBA(logf_en_todo_el_rango) {
  for (double x = 1e-30; x < 1e30; x *= 1.37) CERCA(rbt_logf((float)x), log((float)x), TOL);
  CERCA(rbt_logf(1), 0, 0);
}

PRUEBA(logf_casos_especiales) {
  VERDAD(isinf(rbt_logf(0)) && rbt_logf(0) < 0);
  VERDAD(isnan(rbt_logf(-1)));
  VERDAD(isnan(rbt_logf(NAN)));
  VERDAD(isinf(rbt_logf(INFINITY)) && rbt_logf(INFINITY) > 0);
}

PRUEBA(expf_en_el_rango_que_usa_robotito) {
  // Punto de rocío y presión a nivel del mar: el exponente nunca pasa de unas pocas unidades.
  for (double x = -5; x <= 5; x += 0.0137) CERCA(rbt_expf((float)x), exp((float)x), TOL);
  CERCA(rbt_expf(0), 1, 0);
}

PRUEBA(expf_en_todo_el_rango) {
  // Fuera de |x| <= 5 el error crece con |x|, hasta ~4e-6: es lo que promete matematica.cpp (#21).
  for (double x = -87; x < 88; x += 0.173) CERCA(rbt_expf((float)x), exp((float)x), 5e-6);
}

PRUEBA(expf_casos_especiales) {
  VERDAD(isinf(rbt_expf(89)));
  IGUAL(rbt_expf(-104) == 0, 1);
  VERDAD(isnan(rbt_expf(NAN)));
}

PRUEBA(powf_base_positiva) {
  // Lo que usa Robotito: presión a nivel del mar (exponente 5.255) y fracciones.
  CERCA(rbt_powf(1 - 100 / 44330.0f, 5.255f), pow(1 - 100 / 44330.0f, 5.255), TOL);
  CERCA(rbt_powf(1013.25f / 931.4f, 0.1903f), pow(1013.25 / 931.4, 0.1903), TOL);
  CERCA(rbt_powf(2, 10), 1024, TOL);
  CERCA(rbt_powf(9, 0.5f), 3, TOL);
}

PRUEBA(powf_casos_especiales) {
  CERCA(rbt_powf(123, 0), 1, 0);
  CERCA(rbt_powf(0, 2), 0, 0);
  VERDAD(isinf(rbt_powf(0, -1)));
  CERCA(rbt_powf(-2, 3), -8, TOL);
  CERCA(rbt_powf(-2, 2), 4, TOL);
  VERDAD(isnan(rbt_powf(-2, 0.5f)));
}

PRUEBA(sqrtf_fmodf_asinf_pasan_a_las_de_newlib) {
  CERCA(rbt_sqrtf(2), sqrt(2.0), TOL);
  CERCA(rbt_fmodf(7.5f, 2), 1.5, 0);
  CERCA(rbt_asinf(0.5f), asin(0.5), TOL);
}

PRUEBA(l2f_enteros_de_64_bits) {
  const long long casos[] = {0, 1, -1, 123456789, -987654321, 1LL << 40, -(1LL << 40) - 7,
                             (1LL << 62) + 12345, -(1LL << 62), 101325LL * 256};
  for (long long v : casos) CERCA(rbt_l2f(v), (double)v, 1.2e-7);
}
