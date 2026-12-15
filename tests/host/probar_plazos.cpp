// Plazos con millis() en los ojos y la boca (#3): siguen bien pasados los 24,8 días (2^31 ms)
// y cuando millis() da la vuelta a los 49,7 días (2^32 ms). Usa solo la API de Ojos y Boca;
// los campos privados se leen para ver hacia dónde miran los ojos.
// Avisos que da el código de la placa y que aquí no importan.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#ifdef __clang__
#pragma clang diagnostic ignored "-Wvla-cxx-extension"
#else
#pragma GCC diagnostic ignored "-Wextra"  // g++: "enumerated and non-enumerated type" en Ojos.h
#endif
#define private public
#include "../../robotito/Boca.h"
#undef private
#pragma GCC diagnostic pop
#include "prueba.h"

static const uint32_t DIA_1 = 86400000UL;             // un día encendido: todo andaba bien
static const uint32_t DIA_25 = 0x80000000UL + 60000;  // pasado 2^31 ms (24,8 días)
static const uint32_t ANTES_DE_LA_VUELTA = 0xFFFFFFFFUL - 30000;  // 49,7 días

// Corre los ojos `ms` milisegundos y cuenta cuántas veces cambió el punto al que miran.
static int cambiosDeMirada(Ojos &o, uint32_t ms) {
  int cambios = 0;
  float x = o._miraTgtX, y = o._miraTgtY;
  for (uint32_t t = 0; t < ms; t += 20) {
    falso::ms += 20;
    o.actualizar();
    if (o._miraTgtX != x || o._miraTgtY != y) { cambios++; x = o._miraTgtX; y = o._miraTgtY; }
  }
  return cambios;
}

static int miradaTrasEncender(uint32_t desde) {
  static Adafruit_SSD1306 izq, der;
  falso::ms = desde;
  srand(7);
  Ojos o(izq, der);
  o.setExpresion(ESPERANDO);
  return cambiosDeMirada(o, 30000);
}

PRUEBA(ojos_miran_alrededor_el_primer_dia) { VERDAD(miradaTrasEncender(DIA_1) >= 5); }
PRUEBA(ojos_miran_alrededor_pasados_24_dias) { VERDAD(miradaTrasEncender(DIA_25) >= 5); }
PRUEBA(ojos_miran_alrededor_cuando_millis_da_la_vuelta) { VERDAD(miradaTrasEncender(ANTES_DE_LA_VUELTA) >= 5); }

static bool hablaSinQueLePidan(uint32_t desde) {
  static Adafruit_ST7789 tft;
  falso::ms = desde;
  Boca b(tft, -1);
  return b.hablando();
}

PRUEBA(boca_callada_al_encender_el_primer_dia) { VERDAD(!hablaSinQueLePidan(DIA_1)); }
PRUEBA(boca_callada_al_encender_pasados_24_dias) { VERDAD(!hablaSinQueLePidan(DIA_25)); }

PRUEBA(boca_habla_lo_pedido_aunque_millis_de_la_vuelta) {
  static Adafruit_ST7789 tft;
  falso::ms = 0xFFFFFFFFUL - 500;  // el plazo cruza el 0
  Boca b(tft, -1);
  b.hablar(1000);
  falso::ms += 999;
  VERDAD(b.hablando());
  falso::ms += 2;
  VERDAD(!b.hablando());
}

PRUEBA(boca_deja_de_hablar_aunque_nadie_pregunte_en_25_dias) {
  static Adafruit_ST7789 tft;
  falso::ms = DIA_1;
  Boca b(tft, -1);
  b.hablar(1000);
  falso::ms += 1000 + 0x80000000UL;  // 24,8 días sin preguntar
  VERDAD(!b.hablando());
}

// ---- Plazo -----------------------------------------------------------------

PRUEBA(plazo_nuevo_no_corre_ni_vence) {
  Plazo p;
  VERDAD(!p.activo());
  VERDAD(!p.corre(0));
  VERDAD(!p.corre(0x80000001UL));
  VERDAD(!p.vencio(123));
}

PRUEBA(plazo_corre_justo_hasta_cumplirse) {
  Plazo p;
  p.empezar(1000, 100);
  VERDAD(p.activo());
  VERDAD(p.corre(1000));
  VERDAD(p.corre(1099));
  VERDAD(!p.corre(1100));
  VERDAD(p.activo());  // corre() solo mira: no lo apaga
}

PRUEBA(plazo_vence_una_sola_vez_y_se_apaga) {
  Plazo p;
  p.empezar(0xFFFFFF00UL, 0x200);  // cruza la vuelta de millis()
  VERDAD(!p.vencio(0xFFFFFFFFUL));
  VERDAD(!p.vencio(0x000000FFUL));
  VERDAD(p.vencio(0x00000100UL));
  VERDAD(!p.activo());
  VERDAD(!p.vencio(0x00000101UL));
}

PRUEBA(plazo_apagado_deja_de_correr) {
  Plazo p;
  p.empezar(500, 1000);
  p.apagar();
  VERDAD(!p.activo());
  VERDAD(!p.corre(600));
  VERDAD(!p.vencio(5000));
}

// ---- Ojos: lo que usa los plazos de la mirada ------------------------------

static Adafruit_SSD1306 ojoIzq, ojoDer;

static void correr(Ojos &o, uint32_t ms) {
  for (uint32_t t = 0; t < ms; t += 20) { falso::ms += 20; o.actualizar(); }
}

PRUEBA(ojos_esperando_sostienen_cada_mirada_entre_1_2_y_4_s) {
  for (uint32_t desde : {DIA_1, DIA_25}) {
    falso::ms = desde;
    srand(3);
    Ojos o(ojoIzq, ojoDer);
    o.setExpresion(ESPERANDO);
    int cambios = cambiosDeMirada(o, 60000);
    VERDAD(cambios >= 60000 / 4000 / 2);  // algunas miradas repiten el centro
    VERDAD(cambios <= 60000 / 1200 + 1);
  }
}

PRUEBA(ojos_cambiar_de_expresion_suelta_la_mirada_al_tiro) {
  falso::ms = DIA_25;
  Ojos o(ojoIzq, ojoDer);
  o.setExpresion(ESPERANDO);
  correr(o, 100);
  o._mirada.empezar(falso::ms, 600000);  // como si acabara de elegir mirar 10 min
  o.setExpresion(FELIZ);
  VERDAD(!o._mirada.corre(falso::ms));
}

PRUEBA(ojos_miran_donde_les_piden_y_luego_se_sueltan) {
  for (uint32_t desde : {DIA_1, DIA_25}) {
    falso::ms = desde;
    srand(5);
    Ojos o(ojoIzq, ojoDer);
    o.setExpresion(ESPERANDO);
    o.mirar(1.0f, 0.0f, 2000);
    correr(o, 1900);
    IGUAL(o._miraTgtX, Ojos::RANGO_X);
    IGUAL(o._microX, 0);  // quieto mientras mira lo pedido
    correr(o, 30000);
    VERDAD(cambiosDeMirada(o, 20000) >= 3);
  }
}

// Al día 1: _proxMicro se reprograma en cada microsalto, así que en el robot nunca queda viejo
// (una cara recién creada en el día 25, como en estas pruebas, no los haría nunca).
static int conMicrosaltos(Ojos &o, int cuadros) {
  int n = 0;
  for (int i = 0; i < cuadros; i++) { correr(o, 20); if (o._microX != 0 || o._microY != 0) n++; }
  return n;
}

PRUEBA(ojos_hacen_microsaltos_solo_si_estan_libres_y_despiertos) {
  falso::ms = DIA_1;
  srand(11);
  Ojos o(ojoIzq, ojoDer);
  o.setExpresion(ESPERANDO);
  VERDAD(conMicrosaltos(o, 300) > 100);
  o.mirar(0.5f, 0.5f, 10000);
  correr(o, 1500);
  IGUAL(conMicrosaltos(o, 300), 0);  // mirando lo pedido
  correr(o, 5000);
  VERDAD(conMicrosaltos(o, 300) > 100);
  o.setExpresion(DURMIENDO);
  correr(o, 1500);
  IGUAL(conMicrosaltos(o, 300), 0);
}

PRUEBA(ojos_con_aviso_miran_abajo_y_echan_vistazos) {
  for (unsigned semilla = 13; semilla < 18; semilla++)
  for (uint32_t desde : {DIA_1, DIA_25}) {
    falso::ms = desde;
    srand(semilla);
    Ojos o(ojoIzq, ojoDer);
    o.setExpresion(ESPERANDO);
    o.avisar(AVISO_EMAIL, 120000);
    bool fijo = true;  // primero, fijo en el ícono: ni un vistazo
    for (uint32_t t = 0; t < Ojos::MS_MIRAR_AVISO - 100; t += 20) {
      correr(o, 20);
      fijo = fijo && o._miraTgtX == 0 && o._miraTgtY == Ojos::ABAJO_AVISO;
    }
    VERDAD(fijo);
    correr(o, 200);
    int cambios = cambiosDeMirada(o, 60000);
    VERDAD(cambios >= 60000 / 3200 / 2);
    VERDAD(cambios <= 60000 / 700 + 1);
  }
}

PRUEBA(ojos_pensando_van_de_un_lado_a_otro_cada_2_a_4_5_s) {
  for (uint32_t desde : {DIA_1, DIA_25}) {
    falso::ms = desde;
    srand(17);
    Ojos o(ojoIzq, ojoDer);
    o.setExpresion(PENSANDO);
    int lado = o._ladoPensar, vueltas = 0;
    for (uint32_t t = 0; t < 60000; t += 20) {
      correr(o, 20);
      if (o._ladoPensar != lado) { vueltas++; lado = o._ladoPensar; }
    }
    VERDAD(vueltas >= 60000 / 4500);
    VERDAD(vueltas <= 60000 / 2000 + 1);
  }
}
