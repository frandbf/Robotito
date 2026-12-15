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

// Los ajustes que guardó la versión anterior (sin la llave de visión, #4) se siguen leyendo, y
// la llave de visión queda vacía: Robotito la crea cuando el Mac la pide.
PRUEBA(ajustes_de_antes_de_la_llave_de_vision_se_leen) {
  falso::borrarArchivos();
  Ajustes a;
  a.brillo = 37;
  strcpy(a.tokenAlertas, "0123456789abcdef0123456789abcdef");
  strcpy(a.claveRed, "clave12345");
  strcpy(a.tokenVision, "no-deberia-leerse-no-deberia-lee");
  const uint32_t largo = offsetof(Ajustes, claveRed) + 11;  // el FIN_AJUSTES de antes
  uint8_t buf[12 + sizeof(Ajustes) + 4] = {0};
  const uint32_t magia = 0x31544252UL, crc = crc32(0, (const uint8_t *)&a, largo);
  memcpy(buf, &magia, 4);
  memcpy(buf + 4, &largo, 4);
  memcpy(buf + 8, &crc, 4);
  memcpy(buf + 12, &a, largo);
  WiFiStorage.write("/fs/ajuste", 0, buf, (12 + largo + 3) & ~3UL);
  Almacen al;
  al.begin();
  Ajustes b;
  VERDAD(al.cargar(b));
  IGUAL(b.brillo, 37);
  IGUAL_TEXTO(b.tokenAlertas, "0123456789abcdef0123456789abcdef");
  IGUAL_TEXTO(b.claveRed, "clave12345");
  IGUAL_TEXTO(b.tokenVision, "");
}

PRUEBA(ajustes_guardan_la_llave_de_vision) {
  falso::borrarArchivos();
  Almacen al;
  VERDAD(al.begin());
  Ajustes a;
  strcpy(a.tokenVision, "fedcba9876543210fedcba9876543210");
  al.guardar(a);
  Ajustes b;
  VERDAD(al.cargar(b));
  IGUAL_TEXTO(b.tokenVision, "fedcba9876543210fedcba9876543210");
}

// Si el módulo no guarda, guardar lo dice (la API responde 500, #7) y quedan los de antes.
PRUEBA(ajustes_guardar_avisa_si_el_modulo_no_guarda) {
  falso::borrarArchivos();
  Almacen al;
  VERDAD(al.begin());
  Ajustes a;
  a.brillo = 37;
  VERDAD(al.guardar(a));
  falso::escrituraFalla = true;
  a.brillo = 90;
  VERDAD(!al.guardar(a));
  falso::escrituraFalla = false;
  Ajustes b;
  VERDAD(al.cargar(b));
  IGUAL(b.brillo, 37);
}

PRUEBA(ajustes_guardar_sin_modulo_avisa) {
  falso::borrarArchivos();
  WiFi.estado = WL_NO_MODULE;
  Almacen al;
  VERDAD(!al.begin());
  Ajustes a;
  VERDAD(!al.guardar(a));
  WiFi.estado = WL_CONNECTED;
}
