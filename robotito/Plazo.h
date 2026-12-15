// Un plazo medido con millis(): "hasta cuándo dura algo" o "cuándo toca lo próximo".
//
// Guarda desde cuándo corre y cuánto dura, y compara con una resta sin signo. Así sigue bien
// cuando millis() pasa 2^31 (24,8 días encendido) y cuando da la vuelta (49,7 días), cosa que
// no hacen "hasta = millis() + ms" con una comparación con signo (fallan si hasta queda en 0)
// ni "millis() > hasta" (falla cuando la suma da la vuelta). Ver #3.
//
// Un plazo nuevo o apagado no corre: para un "próximo", eso quiere decir que ya toca.
// Límite: si nadie mira un plazo en 49,7 días, puede volver a correr durante `ms` una vez.
#pragma once
#include <math.h>
#include <stdint.h>

class Plazo {
 public:
  void empezar(uint32_t ahora, uint32_t ms) { _desde = ahora; _ms = ms; _activo = true; }
  void apagar() { _activo = false; }
  // Lo da por cumplido ya: la próxima consulta vence (si estaba activo).
  void terminar() { _ms = 0; }
  bool activo() const { return _activo; }
  // Verdadero mientras no se cumple.
  bool corre(uint32_t ahora) const { return _activo && ahora - _desde < _ms; }
  // Verdadero si se cumplió y nadie lo apagó (no lo apaga: para esperar algo más antes).
  bool cumplido(uint32_t ahora) const { return _activo && ahora - _desde >= _ms; }
  // Verdadero una sola vez: en la primera consulta después de cumplirse (y lo apaga).
  bool vencio(uint32_t ahora) {
    if (!cumplido(ahora)) return false;
    _activo = false;
    return true;
  }
  // Cuántos ms faltan (0 si no corre).
  uint32_t falta(uint32_t ahora) const { return corre(ahora) ? _ms - (ahora - _desde) : 0; }

 private:
  uint32_t _desde = 0, _ms = 0;
  bool _activo = false;
};

// Segundos para las animaciones (sinf(t * k), respiración, lágrimas, Zzz...). En float,
// millis() / 1000 pierde precisión con los días: al día 20 solo avanza cada 125 ms y todo se
// mueve a saltos. Con millis() módulo 2^23 ms (2,3 h) la resolución es de 1 ms o mejor; al dar la
// vuelta, cada 2,3 h, la animación salta una vez. #8
inline float segundosAnimacion(uint32_t ahora) { return (ahora & 0x7FFFFFUL) / 1000.0f; }

// Un salto que rebota: 0 en el piso, hasta -a arriba, f veces por segundo (en radianes). Lo usan
// los ojos y la boca para que "salten" al mismo ritmo.
inline float rebote(float t, float f, float a) { return -fabsf(sinf(t * f)) * a; }
