// El código de 6 cifras en pantalla (emparejamiento): formato, intentos y vencimiento.
#include "../../robotito/CodigoEnPantalla.h"
#include "prueba.h"

PRUEBA(codigo_usa_las_ultimas_6_cifras_con_ceros_a_la_izquierda) {
  CodigoEnPantalla c;
  VERDAD(!c.hay());
  c.nuevo(4012345, 0, 1000);
  IGUAL_TEXTO(c.texto(), "012 345");
  VERDAD(c.hay());
  IGUAL(c.fallos(), 0);
  c.nuevo(999999, 0, 1000);
  IGUAL_TEXTO(c.texto(), "999 999");
  c.nuevo(1000000, 0, 1000);
  IGUAL_TEXTO(c.texto(), "000 000");
}

PRUEBA(codigo_acierta_con_o_sin_espacio_y_se_quita) {
  CodigoEnPantalla c;
  c.nuevo(123456, 0, 1000);
  IGUAL(c.probar("123 456"), CodigoEnPantalla::BIEN);
  VERDAD(!c.hay());
  IGUAL(c.probar("123456"), CodigoEnPantalla::NINGUNO);
  c.nuevo(123456, 0, 1000);
  IGUAL(c.probar("a1b2-3 4x56"), CodigoEnPantalla::BIEN);
}

PRUEBA(codigo_solo_mira_las_primeras_6_cifras) {
  CodigoEnPantalla c;
  c.nuevo(123456, 0, 1000);
  IGUAL(c.probar("1234567"), CodigoEnPantalla::BIEN);
  c.nuevo(123456, 0, 1000);
  IGUAL(c.probar("12345"), CodigoEnPantalla::MAL);
  IGUAL(c.probar(""), CodigoEnPantalla::MAL);
  IGUAL(c.probar("\xb9" "23456"), CodigoEnPantalla::MAL);  // un byte alto no cuenta como cifra
}

PRUEBA(codigo_se_agota_al_quinto_intento_malo) {
  CodigoEnPantalla c;
  c.nuevo(123456, 0, 1000);
  for (int i = 1; i <= 4; i++) {
    IGUAL(c.probar("000000"), CodigoEnPantalla::MAL);
    IGUAL(c.fallos(), i);
    VERDAD(c.hay());
  }
  IGUAL(c.probar("000000"), CodigoEnPantalla::AGOTADO);
  IGUAL(c.fallos(), 5);
  VERDAD(!c.hay());
  IGUAL(c.probar("123456"), CodigoEnPantalla::NINGUNO);
  c.nuevo(123456, 0, 1000);  // uno nuevo vuelve a dar 5 intentos
  IGUAL(c.fallos(), 0);
  IGUAL(c.probar("000000"), CodigoEnPantalla::MAL);
}

PRUEBA(codigo_vence_al_cumplirse_su_tiempo) {
  CodigoEnPantalla c;
  VERDAD(!c.vencio(5000));  // sin código no vence nada
  c.nuevo(123456, 1000, 120000);
  VERDAD(!c.vencio(1000));
  VERDAD(!c.vencio(120999));
  VERDAD(c.hay());
  VERDAD(c.vencio(121000));
  VERDAD(!c.hay());
  VERDAD(!c.vencio(121001));  // una sola vez
}

PRUEBA(codigo_quitado_no_vence) {
  CodigoEnPantalla c;
  c.nuevo(123456, 0, 1000);
  c.quitar();
  VERDAD(!c.vencio(5000));
}

PRUEBA(codigo_vence_aunque_millis_de_la_vuelta) {
  CodigoEnPantalla c;
  c.nuevo(123456, 0xFFFFFF00UL, 1000);
  VERDAD(!c.vencio(0x200));
  VERDAD(c.vencio(0x300));
}
