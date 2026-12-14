// Lector del cuerpo JSON de POST /alerta y /chiste (robotito/Alerta.h).
#include "prueba.h"
#include "../../robotito/Alerta.h"

PRUEBA(alerta_completa) {
  Alerta a;
  VERDAD(leerAlertaJSON(R"({"tipo":"error","mensaje":"Falló","submensaje":"Escenario X",)"
                        R"("origen":"Make","duracion":30})", a));
  IGUAL_TEXTO(a.tipo, "error");
  IGUAL_TEXTO(a.mensaje, "Falló");
  IGUAL_TEXTO(a.submensaje, "Escenario X");
  IGUAL_TEXTO(a.origen, "Make");
  IGUAL(a.duracion, 30);
}

PRUEBA(alerta_vacia_y_con_blancos) {
  Alerta a;
  VERDAD(leerAlertaJSON(" {\n\t} ", a));
  IGUAL_TEXTO(a.mensaje, "");
  IGUAL(a.duracion, -1);
  VERDAD(leerAlertaJSON("{ \"mensaje\" : \"hola\" ,\r\n \"tipo\":\"info\" }", a));
  IGUAL_TEXTO(a.mensaje, "hola");
  IGUAL_TEXTO(a.tipo, "info");
}

PRUEBA(chiste_usa_pregunta_y_remate) {
  Alerta a;
  VERDAD(leerAlertaJSON(R"({"pregunta":"¿Qué hace un robot?","remate":"Nada, descansa"})", a));
  IGUAL_TEXTO(a.mensaje, "¿Qué hace un robot?");
  IGUAL_TEXTO(a.submensaje, "Nada, descansa");
}

PRUEBA(alerta_salta_lo_que_no_conoce) {
  Alerta a;
  VERDAD(leerAlertaJSON(R"({"x":{"a":[1,2,{"b":"}],"}]},"n":-1.5e3,"v":true,"mensaje":"ok"})", a));
  IGUAL_TEXTO(a.mensaje, "ok");
  VERDAD(leerAlertaJSON(R"({"mensaje":5,"tipo":"info"})", a));  // mensaje que no es texto: se salta
  IGUAL_TEXTO(a.mensaje, "");
  IGUAL_TEXTO(a.tipo, "info");
}

PRUEBA(alerta_escapes) {
  Alerta a;
  VERDAD(leerAlertaJSON(R"({"mensaje":"\u00f1 \u20ac \"x\" \\ \/ a\nb\u0001c"})", a));
  IGUAL_TEXTO(a.mensaje, "\xC3\xB1 \xE2\x82\xAC \"x\" \\ / a b c");
}

PRUEBA(alerta_escapes_en_los_bordes_de_utf8) {
  Alerta a;
  VERDAD(leerAlertaJSON(R"({"mensaje":"\u007f|\u0080|\u07ff|\u0800"})", a));
  IGUAL_TEXTO(a.mensaje, "\x7F|\xC2\x80|\xDF\xBF|\xE0\xA0\x80");
}

PRUEBA(alerta_control_crudo_es_espacio) {
  Alerta a;
  VERDAD(leerAlertaJSON("{\"mensaje\":\"a\tb\"}", a));
  IGUAL_TEXTO(a.mensaje, "a b");
}

PRUEBA(alerta_recorta_textos_largos) {
  char json[400];
  char largo[251];
  memset(largo, 'x', 250);
  largo[250] = '\0';
  snprintf(json, sizeof(json), "{\"mensaje\":\"%s\",\"tipo\":\"info\"}", largo);
  Alerta a;
  VERDAD(leerAlertaJSON(json, a));
  IGUAL(strlen(a.mensaje), sizeof(a.mensaje) - 1);
  IGUAL_TEXTO(a.tipo, "info");  // sigue leyendo después del texto recortado
}

PRUEBA(alerta_duracion) {
  Alerta a;
  VERDAD(leerAlertaJSON(R"({"duracion":60.5})", a));
  IGUAL(a.duracion, 60);
  VERDAD(leerAlertaJSON(R"({"duracion":-1})", a));
  IGUAL(a.duracion, -1);
  VERDAD(leerAlertaJSON(R"({"duracion":1e3})", a));
  IGUAL(a.duracion, 1);
  VERDAD(leerAlertaJSON(R"({"duracion":"30"})", a));  // como texto: se salta
  IGUAL(a.duracion, -1);
}

PRUEBA(alerta_json_invalido) {
  Alerta a;
  VERDAD(!leerAlertaJSON("", a));
  VERDAD(!leerAlertaJSON("[]", a));
  VERDAD(!leerAlertaJSON(R"({"mensaje" "hola"})", a));
  VERDAD(!leerAlertaJSON(R"({"mensaje":"hola)", a));
  VERDAD(!leerAlertaJSON(R"({"mensaje":"hola")", a));
  VERDAD(!leerAlertaJSON(R"({"mensaje":"\u00zz"})", a));
  VERDAD(!leerAlertaJSON(R"({mensaje:"hola"})", a));
  VERDAD(!leerAlertaJSON(R"({"x":[1,2)", a));
}
