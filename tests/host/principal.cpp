// Corre todas las PRUEBA registradas. Sale con 1 si alguna falla.
#include "prueba.h"

int main() {
  int total = 0;
  for (Prueba *p = primeraPrueba(); p; p = p->siguiente, total++) {
    int antes = fallas();
    p->correr();
    if (fallas() != antes) fprintf(stderr, "FALLA %s\n", p->nombre);
  }
  printf("%d pruebas, %d fallas\n", total, fallas());
  return fallas() ? 1 : 0;
}
