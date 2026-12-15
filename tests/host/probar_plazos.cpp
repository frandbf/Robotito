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
#include <math.h>
// sinf, cosf y expf propios, solo con sumas y multiplicaciones en float: cada libm redondea a su
// manera y la huella tiene que dar lo mismo en el Mac, en Linux y con Mull. (sqrtf, floorf, fmodf,
// fabsf y lroundf son exactos en todas.)
static float huellaSin(float x) {
  const float DOS_PI = 6.28318530718f;
  x -= floorf(x / DOS_PI + 0.5f) * DOS_PI;  // -pi..pi
  float x2 = x * x;
  return x * (1 + x2 * (-1 / 6.0f + x2 * (1 / 120.0f + x2 * (-1 / 5040.0f + x2 * (1 / 362880.0f + x2 * (-1 / 39916800.0f))))));
}
static float huellaCos(float x) { return huellaSin(x + 1.57079632679f); }
static float huellaExp(float x) {
  float n = floorf(x * 1.44269504089f + 0.5f), r = x - n * 0.69314718056f;
  float p = 1 + r * (1 + r * (0.5f + r * (1 / 6.0f + r * (1 / 24.0f + r * (1 / 120.0f + r / 720.0f)))));
  return ldexpf(p, (int)n);
}
#define sinf huellaSin
#define cosf huellaCos
#define expf huellaExp
#define private public
#include "../../robotito/Boca.h"
#undef private
#pragma GCC diagnostic pop
#include "prueba.h"

// Huellas del guion del final del archivo. Las de #29 son iguales a las de main salvo por el
// remate del chiste, que ahora aparece hasta 1 ms antes (main sumaba "| 1" al plazo). Las de #8
// cambian solo donde otra cara interrumpe la de un aviso (el guiño a los 281 s y la risa del
// chiste): sin esas dos escenas, la huella de la rama es igual a la de main. Las de #8 punto 1
// cambian porque la animación usa segundosAnimacion() (millis módulo 2^23): con la fórmula de
// antes (millis / 1000) dentro de esa función, la huella es igual a la anterior.
static const uint64_t HUELLA_DIA_1 = 0x6a390e22d750ed7fULL;
static const uint64_t HUELLA_2_31 = 0x1cadca7f049f5597ULL;
static const uint64_t HUELLA_CLASICO = 0x5d0acc66d8975d45ULL;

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
  randomSeed(7);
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

PRUEBA(plazo_terminado_vence_en_la_proxima_consulta) {
  Plazo p;
  p.empezar(500, 100000);
  p.terminar();
  VERDAD(!p.corre(500));
  VERDAD(p.cumplido(500));
  VERDAD(!p.corre(501));
  VERDAD(p.cumplido(501));
  VERDAD(p.vencio(501));
  Plazo q;
  q.terminar();  // si no estaba activo, sigue sin estarlo
  VERDAD(!q.vencio(1));
}

PRUEBA(plazo_cumplido_no_lo_apaga_y_falta_cuenta_hacia_atras) {
  Plazo p;
  p.empezar(0xFFFFFF00UL, 0x200);
  IGUAL(p.falta(0xFFFFFF00UL), 0x200);
  IGUAL(p.falta(0x00000050UL), 0xB0);
  VERDAD(!p.cumplido(0x000000FFUL));
  VERDAD(p.cumplido(0x00000100UL));
  VERDAD(p.cumplido(0x00000100UL));
  IGUAL(p.falta(0x00000100UL), 0);
  IGUAL(p.falta(0x00000300UL), 0);
  p.apagar();
  VERDAD(!p.cumplido(0x00000200UL));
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
    randomSeed(3);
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
    randomSeed(5);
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
  randomSeed(11);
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
    randomSeed(semilla);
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

// Una sacudida (MAREADO 3,5 s) en medio de un aviso de error de 30 s: al terminar, la cara vuelve
// a la del aviso (TRISTE) mientras el ícono siga en la boca, no a la de antes del aviso. #8
PRUEBA(ojos_la_cara_del_aviso_sobrevive_a_una_sacudida) {
  for (uint32_t desde : {DIA_1, DIA_25}) {
    falso::ms = desde;
    Ojos o(ojoIzq, ojoDer);
    o.setExpresion(ESPERANDO);
    o.avisar(AVISO_ERROR, 30000);
    correr(o, 1000);
    IGUAL(o.expresion(), TRISTE);
    o.expresionTemporal(MAREADO, 3500);
    correr(o, 1000);
    IGUAL(o.expresion(), MAREADO);
    correr(o, 3000);
    IGUAL(o.aviso(), AVISO_ERROR);
    IGUAL(o.expresion(), TRISTE);
    correr(o, 25100);  // 30,1 s desde el aviso
    IGUAL(o.aviso(), AVISO_NINGUNO);
    IGUAL(o.expresion(), ESPERANDO);
  }
}

// Si la cara que interrumpe es la misma del aviso, al vencer se queda: sin volver a la de antes,
// sin reiniciarla y sin contar un cambio (que en el robot suena).
PRUEBA(ojos_la_misma_cara_del_aviso_no_se_pierde_ni_se_repite) {
  falso::ms = DIA_1;
  Ojos o(ojoIzq, ojoDer);
  o.setExpresion(ESPERANDO);
  o.avisar(AVISO_ERROR, 30000);
  correr(o, 1000);
  o.expresionTemporal(TRISTE, 2000);
  correr(o, 1000);
  uint32_t cambios = o.cambios();
  correr(o, 2000);  // venció la temporal; el aviso sigue
  IGUAL(o.expresion(), TRISTE);
  IGUAL(o.cambios(), cambios);
  correr(o, 26100);
  IGUAL(o.expresion(), ESPERANDO);
}

PRUEBA(ojos_quitar_el_aviso_en_plena_sacudida_vuelve_a_la_cara_de_antes) {
  falso::ms = DIA_1;
  Ojos o(ojoIzq, ojoDer);
  o.setExpresion(FELIZ);
  o.avisar(AVISO_ERROR, 30000);
  correr(o, 1000);
  o.expresionTemporal(MAREADO, 3500);
  correr(o, 500);
  o.quitarAviso();
  correr(o, 100);
  IGUAL(o.expresion(), FELIZ);
  correr(o, 5000);
  IGUAL(o.expresion(), FELIZ);
}

// Un aviso fuera de la tabla (un número que llegó mal) no cambia nada: ni la cara ni el aviso.
PRUEBA(ojos_un_aviso_fuera_de_la_tabla_no_hace_nada) {
  falso::ms = DIA_1;
  Ojos o(ojoIzq, ojoDer);
  o.setExpresion(FELIZ);
  correr(o, 1000);
  uint32_t cambios = o.cambios();
  o.avisar((Aviso)NUM_AVISOS, 30000);
  o.avisar(AVISO_NINGUNO, 30000);
  correr(o, 1000);
  IGUAL(o.aviso(), AVISO_NINGUNO);
  IGUAL(o.expresion(), FELIZ);
  IGUAL(o.cambios(), cambios);
}

// Cuántos de N cuadros seguidos (cada 20 ms) dibujan algo distinto del anterior, con la mirada
// fija (sin microsaltos): lo que cambia es la animación, que depende de t = segundos encendido.
static int cuadrosDistintos(uint32_t desde, Expresion e, int n, uint8_t estilo = ESTILO_DIBUJO) {
  falso::ms = desde;
  randomSeed(7);
  Ojos o(ojoIzq, ojoDer);
  o.setEstilo(estilo);
  o.setExpresion(e);
  o.mirar(0.0f, 0.0f, 600000);
  correr(o, 3000);  // que termine la transición
  uint64_t antes = 0;
  int distintos = 0;
  for (int i = 0; i <= n; i++) {
    falso::huella = 14695981039346656037ULL;
    falso::ms += 20;
    o.actualizar();
    if (i > 0 && falso::huella != antes) distintos++;
    antes = falso::huella;
  }
  return distintos;
}

PRUEBA(ojos_animan_igual_de_suave_el_dia_20) {
  static const uint32_t DIA_20 = 20UL * 86400000UL;
  for (Expresion e : {DURMIENDO, LLORANDO}) {  // las que más se mueven (Zzz y lágrimas)
    int dia1 = cuadrosDistintos(DIA_1, e, 50), dia20 = cuadrosDistintos(DIA_20, e, 50);
    VERDAD(dia1 >= 40);
    VERDAD(dia20 * 4 >= dia1 * 3);  // en main: 6 de 50 (t solo avanzaba cada 125 ms)
  }
}

static int cuadrosDistintosBoca(uint32_t desde, Expresion e, int n) {
  falso::ms = desde;
  randomSeed(7);
  static Adafruit_ST7789 tft;
  Boca b(tft, -1);
  b.begin();
  b.setEstilo(ESTILO_DIBUJO);
  for (int i = 0; i < 150; i++) { falso::ms += 20; b.actualizar(e, false, AVISO_NINGUNO); }
  uint64_t antes = 0;
  int distintos = 0;
  for (int i = 0; i <= n; i++) {
    falso::huella = 14695981039346656037ULL;
    falso::ms += 20;
    b.actualizar(e, false, AVISO_NINGUNO);
    if (i > 0 && falso::huella != antes) distintos++;
    antes = falso::huella;
  }
  return distintos;
}

// Ojos clásicos: el corazón late (enamorado) y la espiral gira (mareado).
PRUEBA(ojos_clasicos_animan_igual_de_suave_el_dia_20) {
  static const uint32_t DIA_20 = 20UL * 86400000UL;
  for (Expresion e : {ENAMORADO, MAREADO}) {
    int dia1 = cuadrosDistintos(DIA_1, e, 50, ESTILO_CLASICO);
    int dia20 = cuadrosDistintos(DIA_20, e, 50, ESTILO_CLASICO);
    VERDAD(dia1 >= 25);  // el latido tiene pausas: cambian ~28 de 50
    VERDAD(dia20 * 4 >= dia1 * 3);
  }
}

PRUEBA(boca_anima_igual_de_suave_el_dia_20) {
  static const uint32_t DIA_20 = 20UL * 86400000UL;
  // Llorando: la boca tiembla todo el rato. Las otras se mueven poco, y cuántos cuadros cambian
  // depende más de la fase del seno que de la precisión.
  int dia1 = cuadrosDistintosBoca(DIA_1, LLORANDO, 50), dia20 = cuadrosDistintosBoca(DIA_20, LLORANDO, 50);
  VERDAD(dia1 >= 40);
  VERDAD(dia20 * 4 >= dia1 * 3);  // en main: 15 de 50
}

PRUEBA(ojos_pensando_van_de_un_lado_a_otro_cada_2_a_4_5_s) {
  for (uint32_t desde : {DIA_1, DIA_25}) {
    falso::ms = desde;
    randomSeed(17);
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

// ---- Huella: lo que dibujan ojos y boca en 200 s de uso -----------------------
// Corre un guion fijo (misma semilla) y mezcla cada llamada de dibujo. Si una unión o un arreglo
// cambia lo que hace Robotito, cambia la huella. Para actualizarla a propósito: correr las pruebas y
// copiar el valor que imprime esta prueba al fallar.

static uint64_t huellaDelGuion(uint32_t desde, uint8_t estilo) {
  static Adafruit_SSD1306 izq, der;
  static Adafruit_ST7789 tft;
  falso::ms = desde;
  randomSeed(2024);
  falso::huella = 14695981039346656037ULL;
  Ojos o(izq, der);
  Boca b(tft, -1);
  o.begin();
  b.begin();
  o.setEstilo(estilo);
  b.setEstilo(estilo);
  o.setExpresion(ESPERANDO);
  uint32_t t = 0;
  bool bocaQuieta = false;  // la boca deja de actualizarse (como con las frases en pausa)
  auto hastaMs = [&](uint32_t fin) {
    for (; t < fin; t += 20) {
      falso::ms += 20;
      if (o.actualizar()) { izq.display(); der.display(); }
      if (!bocaQuieta) b.actualizar(o.expresion(), b.hablando(), o.aviso());
      if (b.tomarRemate()) o.expresionTemporal(RISA, 2000);
      falso::mezclar(o.expresion());
      falso::mezclar(o.ocupado());
      falso::mezclar(o.aviso());
      falso::mezclar(b.hablando());
    }
  };
  auto hasta = [&](uint32_t s) { hastaMs(s * 1000); };
  hasta(2);   b.mensaje("Hola", BOCA_BLANCO, 3000); b.hablar(1500);
  hasta(6);   o.avisar(AVISO_EMAIL, 8000); b.aviso(AVISO_EMAIL, "Correo nuevo", 8000);
  hasta(10);  o.quitarAviso();
  hasta(16);  o.expresionTemporal(FELIZ, 3000);
  hasta(17);  o.expresionTemporal(SORPRENDIDO, 2000);
  hasta(25);  o.iniciarSecuencia("idea");
  hasta(40);  o.setExpresion(DURMIENDO);
  hasta(80);  o.expresionTemporal(SORPRENDIDO, 2000);
  hasta(85);  o.setAuto(true);
  hasta(145); o.setAuto(false); o.expresionTemporal(FELIZ, 5000);
  hasta(146); o.setExpresion(TRISTE);
  hasta(150); o.avisar(AVISO_CHISTE, b.chiste("Que hace una abeja en el gimnasio?", "Zumba"));
  hasta(170); b.mensaje("Sin fin", BOCA_BLANCO, 0);
  hasta(175); o.setExpresion(PENSANDO);
  hasta(176); o.mirar(0.5f, -0.5f, 1500);
  hasta(185); o.setExpresion(CANSADO);
  hasta(200); o.avisar(AVISO_ERROR, 6000); b.aviso(AVISO_ERROR, "Fallo", 6000);
  hasta(202); o.quitarAviso();                        // vuelve ya a la cara de antes
  hasta(204); o.expresionTemporal(FELIZ, 4000);
  hasta(205); o.iniciarSecuencia("despertar");        // la secuencia anula la temporal
  hasta(220); o.setAuto(true); o.expresionTemporal(SORPRENDIDO, 10000);  // sin cambios automáticos
  hasta(240); o.setAuto(false);
  b.mensaje("Largo", BOCA_BLANCO, 20000);
  hasta(242); b.mensaje("Sin plazo", BOCA_BLANCO, 0); // ya no vence a los 20 s
  hasta(265); b.chiste("Pregunta muy larga para que tarde en pasar por la pantalla", "Remate");
  hasta(266); b.mensaje("Otro", BOCA_BLANCO, 0);      // el remate pendiente ya no aparece
  hasta(280); o.avisar(AVISO_EXITO, 10000); b.aviso(AVISO_EXITO, "Listo", 10000);
  hasta(281); o.expresionTemporal(GUINO, 1000);       // una cara más corta que el aviso
  hasta(283); o.quitarAviso();                        // con la temporal ya terminada
  { uint32_t d = b.chiste("Corto?", "Si"); o.avisar(AVISO_CHISTE, d + 8000);  // la carita sigue después
    hastaMs(t + d + 6000); }
  { uint32_t d = b.chiste("Y si la boca se queda quieta?", "Nada"); bocaQuieta = true;
    hastaMs(t + d + 500); bocaQuieta = false; hastaMs(t + 3000); }  // al volver, el remate ya no
  hasta(t / 1000 + 1); o.setExpresion(DURMIENDO);
  while (t < 400000 && o._apTgt[0] < 0.4f) hastaMs(t + 20);  // espera un cabeceo
  o.expresionTemporal(SORPRENDIDO, 1500);             // despierta a medio cabeceo
  uint32_t s = t / 1000 + 3;
  hasta(s); o.setExpresion(DURMIENDO);
  hasta(s + 25);
  return falso::huella;
}

static void comparar(uint64_t h, uint64_t esperada, const char *cuando) {
  if (h == esperada) return;
  char m[160];
  snprintf(m, sizeof(m), "huella %s: 0x%016llxULL, se esperaba 0x%016llxULL", cuando, (unsigned long long)h,
           (unsigned long long)esperada);
  falla(__FILE__, __LINE__, m);
}

PRUEBA(ojos_y_boca_hacen_lo_mismo_que_antes) {
  comparar(huellaDelGuion(DIA_1, ESTILO_DIBUJO), HUELLA_DIA_1, "día 1");
  comparar(huellaDelGuion(DIA_1, ESTILO_CLASICO), HUELLA_CLASICO, "día 1, ojos clásicos");
  comparar(huellaDelGuion(0x80000000UL - 150000, ESTILO_DIBUJO), HUELLA_2_31, "al pasar 2^31");
}

// ---- Clientes lentos (#6): leer de la red tiene un plazo total, no solo uno entre bytes ----

// Tiene "datos" bytes listos, de a "trozo" por lectura y 10 ms cada una. Después se queda callado
// (cada consulta avanza 100 ms) o se desconecta.
struct ClienteDe : Client {
  int datos, trozo; bool sigueConectado;
  ClienteDe(int d, int t, bool s) : datos(d), trozo(t), sigueConectado(s) {}
  int available() override { if (!datos) falso::ms += 100; return datos; }
  int read(uint8_t *b, size_t n) override {
    int k = min(min((int)n, trozo), datos);
    memset(b, 0, k); datos -= k; falso::ms += 10;
    return k;
  }
  uint8_t connected() override { return datos > 0 || sigueConectado; }
};

static const uint32_t ENCENDIDO = 100000;  // lejos del 0, para que el plazo tenga que medirse

PRUEBA(icono_completo_se_dibuja) {
  static Adafruit_ST7789 tft;
  falso::ms = ENCENDIDO;
  Boca b(tft, -1);
  ClienteDe c(16 * 16 * 2, 100, false);
  VERDAD(b.iconoPropio(AVISO_SLACK, c, 16));
  IGUAL(c.datos, 0);
}

PRUEBA(icono_cortado_a_la_mitad_se_rinde_al_tiro) {
  static Adafruit_ST7789 tft;
  falso::ms = ENCENDIDO;
  Boca b(tft, -1);
  ClienteDe c(200, 100, false);
  VERDAD(!b.iconoPropio(AVISO_SLACK, c, 16));
  VERDAD(falso::ms - ENCENDIDO < 500);
}

PRUEBA(icono_que_se_calla_espera_2_s) {
  static Adafruit_ST7789 tft;
  falso::ms = ENCENDIDO;
  Boca b(tft, -1);
  ClienteDe c(200, 100, true);
  VERDAD(!b.iconoPropio(AVISO_SLACK, c, 16));
  // 7 lecturas de 10 ms (filas de 32 bytes) y luego consultas de 100 ms hasta pasar (no solo
  // llegar a) los 2 s callado
  IGUAL(falso::ms - ENCENDIDO, 70 + 2100);
}

// Manda un byte cada 1,9 s: nunca pasa 2 s callado, pero tampoco termina nunca de llegar.
struct ClienteGotaAGota : Client {
  int available() override { return 1; }
  int read(uint8_t *b, size_t) override { falso::ms += 1900; b[0] = 0; return 1; }
  uint8_t connected() override { return 1; }
};

// Un ícono de 16×16 son 512 bytes: gota a gota tardaría 16 minutos, y en la placa el watchdog
// la reiniciaba a los 16 s. Tiene que rendirse en unos pocos segundos.
PRUEBA(icono_gota_a_gota_se_corta_a_tiempo) {
  static Adafruit_ST7789 tft;
  falso::ms = ENCENDIDO;
  Boca b(tft, -1);
  ClienteGotaAGota c;
  VERDAD(!b.iconoPropio(AVISO_SLACK, c, 16));
  uint32_t espero = falso::ms - ENCENDIDO;
  VERDAD(espero >= 3000 && espero < 3000 + 1900);
}

// ---- El código en grande muestra el título que se le pide (#4) ----------------------
static uint64_t huellaCodigo(const char *titulo) {
  static Adafruit_ST7789 tft;
  falso::ms = DIA_1;
  Boca b(tft, -1);
  falso::huella = 14695981039346656037ULL;
  b.mostrarCodigo(titulo, "123 456");
  return falso::huella;
}

PRUEBA(boca_muestra_el_titulo_del_codigo_que_se_le_pide) {
  IGUAL(huellaCodigo("Codigo para confirmar:"), huellaCodigo("Codigo para confirmar:"));
  VERDAD(huellaCodigo("Codigo para confirmar:") != huellaCodigo("Codigo para emparejar:"));
  VERDAD(huellaCodigo("Codigo:") != huellaCodigo("Codigo para emparejar:"));
}

// ---- S2: una sola regla de "está ocupado" -------------------------------------------------
// Las cuatro reglas que había en main, escritas tal cual, contra queOcupa en todas las
// combinaciones (boca hablando, ojos animados, cada aviso, algo especial en la boca).
static int distintasDeMain() {
  int malas = 0;
  for (int h = 0; h < 2; h++) for (int an = 0; an < 2; an++) for (int es = 0; es < 2; es++)
    for (int a = 0; a < NUM_AVISOS; a++) {
      Aviso av = (Aviso)a;
      Ocupa o = queOcupa(h, an, av, es);
      bool reaccion = av != AVISO_NINGUNO || es;                                   // Vision.ino
      bool chiste = es || esAlerta(av) || av == AVISO_CHISTE;                       // Web.ino
      bool pendiente = an || av != AVISO_NINGUNO || es || h;                        // Reacciones.ino
      bool aburrido = an || av != AVISO_NINGUNO || es;                              // robotito.ino
      malas += (o >= OCUPA_AVISO) != reaccion;
      malas += (o >= OCUPA_CHISTE) != chiste;
      malas += (o >= OCUPA_HABLANDO) != pendiente;
      malas += (o >= OCUPA_ANIMACION) != aburrido;
    }
  return malas;
}
PRUEBA(ocupado_las_cuatro_reglas_de_main_en_una) { IGUAL(distintasDeMain(), 0); }
PRUEBA(ocupado_nada_si_no_hay_nada) { IGUAL((int)queOcupa(false, false, AVISO_NINGUNO, false), (int)OCUPA_NADA); }
PRUEBA(ocupado_un_chiste_entra_sobre_un_aviso_pero_no_sobre_una_alerta) {
  VERDAD(queOcupa(false, false, AVISO_EMAIL, false) < OCUPA_CHISTE);
  VERDAD(queOcupa(false, false, AVISO_ERROR, false) >= OCUPA_CHISTE);
  VERDAD(queOcupa(false, false, AVISO_INFO, false) >= OCUPA_CHISTE);
}
