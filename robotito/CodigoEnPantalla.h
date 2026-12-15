// Un código de 6 cifras que Robotito muestra en su pantalla: quien lo escribe está frente a él.
// Lo usa el emparejamiento (Web.ino). Sin hardware: se prueba en tests/host.
#pragma once

#include <Arduino.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "Plazo.h"

class CodigoEnPantalla {
 public:
  static const uint8_t INTENTOS = 5;  // después de 5 códigos malos hay que pedir otro
  enum Resultado { BIEN, MAL, AGOTADO, NINGUNO };

  // azar: cualquier número; se usan sus últimas 6 cifras ("012 345")
  void nuevo(uint32_t azar, uint32_t ahora, uint32_t ms) {
    azar %= 1000000UL;
    snprintf(_texto, sizeof(_texto), "%03lu %03lu", (unsigned long)(azar / 1000), (unsigned long)(azar % 1000));
    _dura.empezar(ahora, ms);
    _fallos = 0;
  }
  bool hay() const { return _texto[0] != '\0'; }
  const char *texto() const { return _texto; }
  uint8_t fallos() const { return _fallos; }
  void quitar() { _texto[0] = '\0'; }
  // Verdadero si había un código y se le acabó el tiempo (lo quita).
  bool vencio(uint32_t ahora) {
    if (!hay() || _dura.corre(ahora)) return false;
    quitar();
    return true;
  }
  // Compara solo las cifras de lo escrito ("123 456" o "123456"). Si acierta o se agotan los
  // intentos, el código se quita.
  Resultado probar(const char *escrito) {
    if (!hay()) return NINGUNO;
    char dig[7];
    size_t n = 0;
    for (; *escrito && n < 6; escrito++) if (isdigit((unsigned char)*escrito)) dig[n++] = *escrito;
    dig[n] = '\0';
    const char esperado[7] = {_texto[0], _texto[1], _texto[2], _texto[4], _texto[5], _texto[6], '\0'};
    if (strcmp(dig, esperado) == 0) { quitar(); return BIEN; }
    if (++_fallos >= INTENTOS) { quitar(); return AGOTADO; }
    return MAL;
  }

 private:
  char _texto[8] = "";
  Plazo _dura;
  uint8_t _fallos = 0;
};
