// Ajustes guardados en la memoria del módulo WiFi (robotito/Ajustes.h), con un módulo falso.
#include "prueba.h"
// Identidad (número de serie del chip, azar) no se usa aquí: solo tiene que compilar en 64 bits
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wnarrowing"
#pragma GCC diagnostic ignored "-Wint-to-pointer-cast"
#ifdef __clang__
#pragma clang diagnostic ignored "-Wc++11-narrowing"
#endif
#include "../../robotito/Ajustes.h"
#pragma GCC diagnostic pop

// Sin optimizar (Mull compila con -O0), memcpy(&MAGIA) necesita que la constante exista en memoria
const uint32_t Almacen::MAGIA;

static void escribirArchivo(const char *n, uint32_t magia, uint32_t largo, uint32_t total) {
  uint8_t a[64] = {0};
  memcpy(a, &magia, 4);
  memcpy(a + 4, &largo, 4);
  WiFiStorage.write(n, 0, a, total);
}

PRUEBA(ajustes_guardar_y_cargar) {
  falso::borrarArchivos();
  Almacen al;
  VERDAD(al.begin());
  Ajustes a;
  a.brillo = 37;
  al.guardar(a);
  Ajustes b;
  VERDAD(al.cargar(b));
  IGUAL(b.brillo, 37);
}

// Un archivo corrupto que conserva "RBT1" pero con un largo cercano a 2^32: 12 + largo daba la
// vuelta, pasaba la comprobación y el CRC leía fuera del búfer (HardFault en cada arranque). #7
PRUEBA(ajustes_largo_que_da_la_vuelta_no_se_lee) {
  for (uint32_t largo : {0xFFFFFFF4U, 0xFFFFFFF8U, 0xFFFFFFFFU}) {
    falso::borrarArchivos();
    escribirArchivo("/fs/ajuste", 0x31544252UL, largo, 64);
    Almacen al;
    al.begin();
    Ajustes b;
    VERDAD(!al.cargar(b));
  }
}

PRUEBA(ajustes_largo_justo_en_el_borde) {
  falso::borrarArchivos();
  escribirArchivo("/fs/ajuste", 0x31544252UL, 64 - 12 + 1, 64);  // uno más de lo que cabe
  Almacen al;
  al.begin();
  Ajustes b;
  VERDAD(!al.cargar(b));
}

PRUEBA(ajustes_largo_cabe_en_sus_bordes) {
  VERDAD(largoCabe(4, 16));    // lo mínimo: 4 bytes justo después de la cabecera
  VERDAD(!largoCabe(3, 16));
  VERDAD(!largoCabe(5, 16));   // uno más de lo que cabe
  VERDAD(largoCabe(52, 64));
  VERDAD(!largoCabe(53, 64));
  VERDAD(!largoCabe(75, 64));  // dentro de 12 más que el archivo: también se rechaza
  VERDAD(!largoCabe(0xFFFFFFF8U, 64));
}
