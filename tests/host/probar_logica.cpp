// Funciones puras de robotito/Logica.h: lectura de la URL, texto para la pantalla y CRC32.
#include "prueba.h"
#include "../../robotito/Logica.h"

// ---- param y paramNum ----------------------------------------------------------------

PRUEBA(param_encuentra_el_valor) {
  char v[16];
  VERDAD(param("a=1&b=22", "b", v, sizeof(v)));
  IGUAL_TEXTO(v, "22");
}

PRUEBA(param_no_confunde_un_nombre_con_su_final) {
  char v[16];
  VERDAD(param("ab=1&b=2", "b", v, sizeof(v)));
  IGUAL_TEXTO(v, "2");
}

PRUEBA(param_sin_el_nombre_da_falso_y_vacio) {
  char v[16] = "basura";
  VERDAD(!param("a=1", "b", v, sizeof(v)));
  IGUAL_TEXTO(v, "");
  VERDAD(!param("a&b=1", "a", v, sizeof(v)));  // "a" sin "=" no es el parámetro
}

PRUEBA(param_valor_vacio_es_verdadero) {
  char v[16] = "basura";
  VERDAD(param("a=&b=1", "a", v, sizeof(v)));
  IGUAL_TEXTO(v, "");
}

PRUEBA(param_recorta_al_tamano_y_no_decodifica) {
  char v[4];
  VERDAD(param("t=abcdef", "t", v, sizeof(v)));
  IGUAL_TEXTO(v, "abc");
  char w[16];
  param("t=a%20b+c", "t", w, sizeof(w));
  IGUAL_TEXTO(w, "a%20b+c");
}

PRUEBA(paramNum_numero_o_valor_por_defecto) {
  IGUAL(paramNum("ms=3000", "ms", 7), 3000);
  IGUAL(paramNum("x=1", "ms", 7), 7);
  IGUAL(paramNum("ms=", "ms", 7), 7);
  IGUAL(paramNum("ms=-5", "ms", 7), -5);
  IGUAL(paramNum("ms=12abc", "ms", 7), 12);
}

// ---- aNumero --------------------------------------------------------------------------

PRUEBA(aNumero_acepta_punto_y_coma) {
  CERCA(aNumero("12.5"), 12.5, 1e-6);
  CERCA(aNumero("-12,5"), -12.5, 1e-6);
  CERCA(aNumero("  7"), 7, 0);
  CERCA(aNumero("+3"), 3, 0);
  CERCA(aNumero("0.001"), 0.001, 1e-6);
}

PRUEBA(aNumero_para_en_lo_que_no_es_numero) {
  CERCA(aNumero("1.2.3"), 1.2, 1e-6);
  CERCA(aNumero("3x"), 3, 0);
  CERCA(aNumero("abc"), 0, 0);
  CERCA(aNumero(""), 0, 0);
}

// ---- decodificar, letraCP437, utf8ACP437 y textoLegible ---------------------------------

PRUEBA(decodificar_espacios_y_porcentajes) {
  char v[32];
  decodificar("a+b%20c%41", v, sizeof(v));
  IGUAL_TEXTO(v, "a b cA");
  decodificar("%C3%B1", v, sizeof(v));
  IGUAL_TEXTO(v, "\xC3\xB1");
}

PRUEBA(decodificar_deja_los_porcentajes_incompletos) {
  char v[32];
  decodificar("50%", v, sizeof(v));
  IGUAL_TEXTO(v, "50%");
  decodificar("%4", v, sizeof(v));
  IGUAL_TEXTO(v, "%4");
  decodificar("%zz", v, sizeof(v));
  IGUAL_TEXTO(v, "%zz");
}

PRUEBA(decodificar_recorta_al_tamano) {
  char v[4];
  decodificar("abcdef", v, sizeof(v));
  IGUAL_TEXTO(v, "abc");
}

PRUEBA(letraCP437_traduce_las_que_tiene_la_fuente) {
  IGUAL(letraCP437(0xC3, 0xA1), 0xA0);  // á
  IGUAL(letraCP437(0xC3, 0xB1), 0xA4);  // ñ
  IGUAL(letraCP437(0xC3, 0x89), 0x90);  // É, la única mayúscula con tilde de la fuente
  IGUAL(letraCP437(0xC3, 0x81), 'A');   // Á: la fuente no la tiene
  IGUAL(letraCP437(0xC2, 0xB0), 0xF8);  // °
  IGUAL(letraCP437(0xC3, 0xBF), 0);     // ÿ: no está
}

PRUEBA(utf8ACP437_tildes_control_y_emojis) {
  char v[32];
  utf8ACP437("\xC3\xB1" "and\xC3\xBA", v, sizeof(v));  // ñandú
  IGUAL_TEXTO(v, "\xA4" "and\xA3");
  utf8ACP437("a\tb\x7F" "c", v, sizeof(v));
  IGUAL_TEXTO(v, "abc");
  utf8ACP437("a\xF0\x9F\x98\x80" "b", v, sizeof(v));  // a😀b
  IGUAL_TEXTO(v, "ab");
  utf8ACP437("a\xC3", v, sizeof(v));  // una letra cortada al final
  IGUAL_TEXTO(v, "a");
}

PRUEBA(utf8ACP437_recorta_al_tamano) {
  char v[3];
  utf8ACP437("\xC3\xA1\xC3\xA9\xC3\xAD", v, sizeof(v));  // áéí
  IGUAL_TEXTO(v, "\xA0\x82");
}

PRUEBA(textoLegible_decodifica_y_traduce) {
  char v[32];
  textoLegible("Hola+%C3%B1and%C3%BA%21", v, sizeof(v));
  IGUAL_TEXTO(v, "Hola \xA4" "and\xA3!");
}

// ---- crc32 ----------------------------------------------------------------------------

PRUEBA(crc32_valor_de_referencia_y_por_partes) {
  const uint8_t *d = (const uint8_t *)"123456789";
  IGUAL(crc32(0, d, 9), 0xCBF43926UL);  // valor de control del CRC-32 estándar
  IGUAL(crc32(crc32(0, d, 4), d + 4, 5), 0xCBF43926UL);
  IGUAL(crc32(0, d, 0), 0);
}

// ---- aDecimal (los números de la pantalla y del JSON) ------------------------------------

static const char *dec(float v, uint8_t d, size_t max = 16) {
  static char b[16];
  aDecimal(b, max, v, d);
  return b;
}

PRUEBA(aDecimal_redondea_con_los_decimales_pedidos) {
  IGUAL_TEXTO(dec(27.14f, 1), "27.1");
  IGUAL_TEXTO(dec(27.15f, 1), "27.2");
  IGUAL_TEXTO(dec(9.95f, 1), "10.0");
  IGUAL_TEXTO(dec(55.5f, 0), "56");
  IGUAL_TEXTO(dec(931.4999f, 0), "931");
  IGUAL_TEXTO(dec(0.98123f, 3), "0.981");
  IGUAL_TEXTO(dec(1234.5f, 2), "1234.50");
}

PRUEBA(aDecimal_rellena_los_decimales_con_ceros) {
  IGUAL_TEXTO(dec(1.005f, 3), "1.005");
  IGUAL_TEXTO(dec(1.05f, 3), "1.050");
  IGUAL_TEXTO(dec(2.0f, 3), "2.000");
  IGUAL_TEXTO(dec(0.0f, 1), "0.0");
}

PRUEBA(aDecimal_negativos_y_el_cero_sin_signo) {
  IGUAL_TEXTO(dec(-12.5f, 1), "-12.5");
  IGUAL_TEXTO(dec(-0.04f, 1), "0.0");    // redondea a cero: sin "-"
  IGUAL_TEXTO(dec(-0.4f, 0), "0");
  IGUAL_TEXTO(dec(-0.6f, 0), "-1");
  IGUAL_TEXTO(dec(-0.0005f, 3), "-0.001");
}

PRUEBA(aDecimal_recorta_al_tamano) {
  IGUAL_TEXTO(dec(12345.6f, 1, 5), "1234");
}
