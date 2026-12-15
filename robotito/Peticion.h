// Peticion.h — Una petición HTTP ya leída (Web.ino). Va en un .h porque el IDE de Arduino
// declara las funciones de los .ino antes que los tipos definidos en ellos.
#pragma once

struct Peticion {
  char metodo[8];
  char ruta[64];
  char query[220];
  char token[40];
  long largo;
  bool larga;  // la línea de la petición, la ruta o la query no cupieron: se responde 414 (#7)
};
