// Boca.h — Boca robótica + mensajes y métricas en la TFT de 2" (GMT020-02, ST7789, 240x320, SPI)
//
// La pantalla se usa en horizontal (320x240):
//   arriba:  línea de estado (robotito.local / IP)
//   centro:  la boca. Estilo "dibujo" (v2.4): matriz fina de 80x32 puntos de color (contorno,
//            interior, dientes y lengua), diseñada con docs/ojos-vista-previa. Estilo "clásico":
//            matriz de 30x12 "LEDs" de un color. Cambia con la expresión de los ojos
//            y se mueve cuando el zumbador suena (parece que habla).
//            Durante un aviso (email, Slack...) aquí se dibuja su ícono en colores.
//   abajo:   un mensaje de hasta 2 líneas y 4 casillas de métricas. Una alerta (POST /alerta)
//            usa las 2 líneas para título y detalle; si no caben, avanzan como letrero.
//            Un chiste (POST /chiste) muestra la pregunta y, cuando terminó de pasar, el remate.
//
// El Nano 33 IoT tiene 32 KB de RAM y la pantalla completa ocuparía 150 KB, así que
// no hay búfer: cada cuadro solo se repintan los "LEDs" que cambiaron (pocos ms).
#pragma once

#ifndef PI_F
#define PI_F 3.14159265f  // PI de Arduino es double (ver Ojos.h)
#endif

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <Client.h>
#include <qrcode.h>
#include "Ojos.h"

#ifndef BOCA_ROTACION
#define BOCA_ROTACION 1            // 1 = horizontal; 3 = horizontal girada 180°
#endif
#ifndef BOCA_INVERTIR_COLORES
#define BOCA_INVERTIR_COLORES 0    // 1 si ves los colores al revés (fondo blanco en vez de negro)
#endif
#ifndef BOCA_SPI_HZ
#define BOCA_SPI_HZ 24000000UL     // bájalo a 12000000 si ves rayas o basura (cables largos)
#endif
#ifndef BOCA_BL_INVERTIDO
#define BOCA_BL_INVERTIDO 0        // 1 si la luz de fondo se apaga al subir el brillo
#endif

static constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

static const uint16_t BOCA_NEGRO   = 0x0000;
static const uint16_t BOCA_BLANCO  = 0xFFFF;
static const uint16_t BOCA_GRIS    = rgb565(120, 130, 135);
static const uint16_t BOCA_LINEA   = rgb565(40, 46, 50);
static const uint16_t BOCA_APAGADO = rgb565(22, 26, 30);   // "LED" apagado: deja ver la matriz
static const uint16_t BOCA_ALERTA  = rgb565(255, 170, 60); // estado con problema (línea de arriba)

// Forma de la boca, en unidades de "LED" (12 filas; la fila 6.0 es el centro).
//   ancho: media anchura en columnas · cy: altura del centro · curva: >0 sonríe, <0 triste
//   incl: inclina la línea · grosor: grosor de la línea · aSup/aInf: apertura hacia arriba/abajo
//   onda/ondaK: ondulación (amplitud y nº de ondas) · desp: corre la boca hacia un lado
struct FormaBoca {
  float ancho, cy, curva, incl, grosor, aSup, aInf, onda, ondaK, desp;
};
static const int CAMPOS_FORMA = sizeof(FormaBoca) / sizeof(float);

static const FormaBoca FORMAS_BOCA[NUM_EXPRESIONES] = {
  //  ancho   cy  curva  incl grosor aSup aInf onda ondaK desp
  {    9.0, 6.0,  1.0,  0.0,  1.0, 0.0, 0.0, 0.0, 0.0, 0.0},   // esperando
  {    5.0, 6.5, -0.5, -0.6,  1.0, 0.0, 0.0, 0.0, 0.0, 5.0},   // pensando
  {    4.0, 6.5,  0.0,  0.0,  1.0, 0.3, 0.3, 0.0, 0.0, 0.0},   // durmiendo
  {   12.0, 5.0,  3.0,  0.0,  1.0, 0.0, 1.2, 0.0, 0.0, 0.0},   // feliz
  {    9.0, 7.5, -2.5,  0.0,  1.0, 0.0, 0.0, 0.0, 0.0, 0.0},   // triste
  {   10.0, 6.5,  0.0,  0.0,  5.0, 0.0, 0.0, 0.0, 0.0, 0.0},   // enojado (dientes apretados)
  {    4.0, 6.0,  0.0,  0.0,  0.0, 3.5, 3.5, 0.0, 0.0, 0.0},   // sorprendido (una "O")
  {   10.0, 6.0,  0.0,  0.8,  1.0, 0.0, 0.0, 0.9, 2.0, 0.0},   // confundido (ondulada)
  {    8.0, 7.0, -0.4,  0.0,  1.0, 0.0, 0.0, 0.0, 0.0, 0.0},   // cansado (bosteza)
  {    9.0, 6.0,  1.5, -1.6,  1.0, 0.0, 0.4, 0.0, 0.0, 0.0},   // guino (media sonrisa)
  {   10.0, 5.0,  3.0,  0.0,  1.0, 0.0, 1.5, 0.0, 0.0, 0.0},   // enamorado (late)
  {   12.0, 6.0,  0.0,  0.0,  1.0, 0.0, 0.0, 1.3, 2.5, 0.0},   // mareado (ola que avanza)
  {   12.0, 4.0,  2.5,  0.0,  1.0, 0.0, 4.0, 0.0, 0.0, 0.0},   // risa (boca en "D")
  {   12.0, 4.5,  3.0,  0.0,  1.0, 0.0, 2.5, 0.0, 0.0, 0.0},   // emocionado (sonrisa abierta)
  {    6.0, 6.5,  0.0,  0.0,  1.0, 0.0, 0.0, 1.0, 3.0, 0.0},   // ko (ondulada)
  {    7.0, 6.5,  0.0,  0.3,  1.0, 0.0, 0.0, 0.0, 0.0, 2.0},   // aburrido (plana, de lado)
  {    5.0, 6.5, -0.3,  0.0,  1.0, 0.0, 0.0, 0.0, 0.0, 0.0},   // concentrado (chiquita)
  {    6.0, 6.3,  1.5,  0.0,  1.0, 0.0, 0.0, 0.0, 0.0,-2.0},   // timido (sonrisita de lado)
  {    7.0, 6.3,  0.0,  1.2,  1.0, 0.0, 0.0, 0.0, 0.0, 2.0},   // esceptico (torcida)
  {    5.0, 6.5, -1.0,  0.0,  1.0, 1.0, 2.0, 0.4, 4.0, 0.0},   // asustado (abierta, temblorosa)
  {   10.0, 7.5, -3.0,  0.0,  1.0, 0.0, 1.0, 0.5, 3.0, 0.0},   // llorando
  {    8.0, 7.0, -1.2,  0.0,  1.0, 0.0, 0.0, 0.4, 2.0, 0.0},   // preocupado
  {   11.0, 6.5, -1.0,  0.0,  5.0, 0.0, 0.0, 0.0, 0.0, 0.0},   // furioso (dientes)
};

static const uint16_t COLORES_BOCA[NUM_EXPRESIONES] = {
  rgb565( 80, 220, 255),  // esperando
  rgb565(120, 160, 255),  // pensando
  rgb565( 60,  90, 200),  // durmiendo
  rgb565( 90, 255, 160),  // feliz
  rgb565( 90, 140, 255),  // triste
  rgb565(255,  60,  40),  // enojado
  rgb565(255, 220,  60),  // sorprendido
  rgb565(255, 150,  40),  // confundido
  rgb565(160, 130, 220),  // cansado
  rgb565( 80, 220, 255),  // guino
  rgb565(255,  90, 170),  // enamorado
  rgb565(170, 255,  60),  // mareado
  rgb565(255, 230,  80),  // risa
  rgb565(255, 200,  60),  // emocionado
  rgb565(200, 200, 210),  // ko
  rgb565(140, 150, 160),  // aburrido
  rgb565( 90, 180, 255),  // concentrado
  rgb565(255, 140, 180),  // timido
  rgb565(200, 170,  90),  // esceptico
  rgb565(220, 240, 255),  // asustado
  rgb565( 70, 130, 255),  // llorando
  rgb565(150, 140, 230),  // preocupado
  rgb565(255,  30,  20),  // furioso
};

// Frase que aparece abajo cuando no hay ningún mensaje (\x03 = corazón)
static const char* const FRASES_BOCA[NUM_EXPRESIONES] = {
  "Listo para ayudarte", "Mmm... d\x82jame pensar", "Zzz...", "\xADQu\x82 buen d\xA1" "a!", "Snif...",
  "Grrr!", "Wow!", "\xA8" "Eh? No entiendo", "Qu\x82 sue\xA4o...", "Ya sabes ;)",
  "\x03 \x03 \x03", "Todo da vueltas...", "Ja ja ja ja!",
  "\xAD" "Qu\x82 emoci\xA2n!", "K.O.", "Qu\x82 aburrido...", "Concentrado...", "Ay, me da verg\x81" "enza",
  "Mmm... \xA8" "en serio?", "\xAD" "Ay! \xA8Qu\x82 fue eso?", "Buaaa...", "Mmm, me preocupa...", "\xAD" "GRRR!"
};

// Texto y color del mensaje de cada aviso (índice = Aviso de Ojos.h)
static const char* const PREFIJO_AVISO[NUM_AVISOS] = {
  "", "Email de ", "Slack: ", "Mensaje de ", "Aviso: ", "Claude: ", "", "", "", "", ""
};
static const char* const SIN_TEXTO_AVISO[NUM_AVISOS] = {
  "", "Nuevo email", "Nuevo Slack", "Nuevo mensaje", "Aviso", "Claude te llama",
  "Info", "Listo", "Atenci\xA2n", "Error", "\xADUn chiste!"
};
static const uint16_t COLOR_AVISO[NUM_AVISOS] = {
  BOCA_BLANCO, rgb565(255, 210, 60), rgb565(200, 120, 255), rgb565(90, 230, 120),
  rgb565(255, 160, 60), rgb565(230, 130, 90),
  rgb565(80, 170, 255), rgb565(90, 230, 120), rgb565(255, 190, 40), rgb565(255, 70, 60),
  rgb565(255, 220, 60)
};

class Boca {
public:
  static const int NUM_DATOS = 4;

  Boca(Adafruit_ST7789 &tft, int8_t pinLuz) : _tft(tft), _pinLuz(pinLuz) {}

  void begin() {
    if (_pinLuz >= 0) {
      pinMode(_pinLuz, OUTPUT);
      escribirLuz(0);  // apagada mientras arranca (evita el destello blanco)
    }
    _tft.init(240, 320);
    _tft.setSPISpeed(BOCA_SPI_HZ);
    _tft.setRotation(BOCA_ROTACION);
#if BOCA_INVERTIR_COLORES
    _tft.invertDisplay(false);
#endif
    _tft.setTextWrap(false);
    _tft.cp437(true);
    _tft.fillScreen(BOCA_NEGRO);
    dibujarMarco();
    for (int r = 0; r < FILAS; r++)
      for (int c = 0; c < COLS; c++) _celdas[r][c] = 1;  // fuerza a pintar todo el primer cuadro
    _repintarDib = true;
    _f = FORMAS_BOCA[ESPERANDO];
    _ultimoFrame = millis() - MS_POR_FRAME;  // el primer actualizar() dibuja al tiro
    _brilloAplicado = 255;  // fuerza a aplicar el brillo en el primer cuadro
  }

  // Llamar en cada loop(). 'voz' = el zumbador está sonando en este instante.
  // 'aviso' != AVISO_NINGUNO: en vez de la boca se muestra el ícono de ese aviso.
  void actualizar(Expresion e, bool voz, Aviso aviso = AVISO_NINGUNO) {
    uint32_t now = millis();
    if (now - _ultimoFrame < MS_POR_FRAME) return;
    float dt = min((now - _ultimoFrame) / 1000.0f, 0.1f);
    _ultimoFrame = now;

    if (e != _expr) { _expr = e; _inicioExpr = now; }

    // Se acerca suavemente a la forma de la expresión
    float k = 1.0f - expf(-dt * 10.0f);
    float *act = (float *)&_f;
    const float *obj = (const float *)&FORMAS_BOCA[e];
    for (int i = 0; i < CAMPOS_FORMA; i++) act[i] += (obj[i] - act[i]) * k;

    // Abre la boca al ritmo del zumbador
    _boqueo += ((voz ? 1.0f : 0.0f) - _boqueo) * (voz ? 0.7f : 0.35f);

    FormaBoca f = _f;
    comportamiento(f, now, dt);
    calcularZzz(now);
    f.aInf += _boqueo * 2.6f;
    f.aSup += _boqueo * 1.0f;
    f.ancho -= _boqueo * f.ancho * 0.25f;

    if (_especial != ESP_NADA) {
      // QR o código: tapan la boca y los íconos hasta que se quiten
    } else {
      if (aviso != _avisoMostrado) cambiarAviso(aviso, now);
      if (aviso != AVISO_NINGUNO) animarIcono(now);
      else if (_estilo == 1) dibujarBocaDib(now);
      else dibujarBoca(f, COLORES_BOCA[e]);
    }
    dibujarTextos(now);
    aplicarBrillo();
  }

  // Muestra un mensaje abajo. ms = 0: queda hasta que llegue otro. Texto vacío: lo borra.
  void mensaje(const char *txt, uint16_t color = BOCA_BLANCO, uint32_t ms = 10000) {
    strncpy(_msg, txt ? txt : "", sizeof(_msg) - 1);
    _msg[sizeof(_msg) - 1] = '\0';
    _detalle[0] = '\0';
    _modoLetrero = false;
    _revelar.apagar();
    _risaDesde = 0;
    _remateListo = false;
    _msgColor = color;
    _msgActivo = _msg[0] != '\0';
    if (ms) _msgDura.empezar(millis(), ms);
    else _msgDura.apagar();
    if (_frasesPausadas) dibujarTextos(millis());  // durante el arranque se pinta al tiro
  }

  // app: nombre de la aplicación (p. ej. "Cursor"); si viene, reemplaza al prefijo del tipo.
  void aviso(Aviso a, const char *texto, uint32_t ms, const char *app = nullptr) {
    if (a == AVISO_NINGUNO || a >= NUM_AVISOS) return;
    char b[sizeof(_msg)];
    bool hayTexto = texto && texto[0], hayApp = app && app[0];
    if (hayApp && hayTexto) snprintf(b, sizeof(b), "%s: %s", app, texto);
    else if (hayApp) snprintf(b, sizeof(b), "%s", app);
    else if (hayTexto) snprintf(b, sizeof(b), "%s%s", PREFIJO_AVISO[a], texto);
    else snprintf(b, sizeof(b), "%s", SIN_TEXTO_AVISO[a]);
    mensaje(b, COLOR_AVISO[a], ms);
    // Si había un ícono propio de otra app, en el próximo cuadro se dibuja el normal
    if (_iconoPropio) _avisoMostrado = NUM_AVISOS;
  }

  // Alerta: título arriba (con el origen delante, p. ej. "Make: ...") y detalle abajo, en gris.
  // Una línea que no cabe en 26 letras avanza como letrero. Los textos ya vienen en CP437.
  void alerta(Aviso a, const char *titulo, const char *detalle, uint32_t ms, const char *origen = nullptr) {
    if (a == AVISO_NINGUNO || a >= NUM_AVISOS) return;
    char b[sizeof(_msg)];
    if (origen && origen[0]) snprintf(b, sizeof(b), "%s: %s", origen, titulo);
    else snprintf(b, sizeof(b), "%s", titulo && titulo[0] ? titulo : SIN_TEXTO_AVISO[a]);
    mensaje(b, COLOR_AVISO[a], ms);
    if (detalle && detalle[0]) empezarLetrero(detalle);  // sin detalle: un mensaje normal
  }

  // Chiste: la pregunta va arriba (avanza si no cabe) y, cuando terminó de pasar, aparece el
  // remate abajo y tomarRemate() avisa una vez (para que los ojos se rían). Textos en CP437.
  // Devuelve cuántos ms dura todo (lo que dura el aviso).
  uint32_t chiste(const char *pregunta, const char *remate) {
    uint32_t revelar = msLeer(strlen(pregunta), 3500);
    uint32_t total = revelar + msLeer(strlen(remate), 5000) + 3000;
    mensaje(pregunta, COLOR_AVISO[AVISO_CHISTE], total);
    empezarLetrero(remate);
    _revelar.empezar(_letreroInicio, revelar);
    return total;
  }

  // true una sola vez, cuando aparece el remate del chiste
  bool tomarRemate() {
    bool r = _remateListo;
    _remateListo = false;
    return r;
  }

  // Ícono propio de la app (lo manda el Mac): lado x lado píxeles RGB565, 2 bytes c/u en
  // orden little-endian, fila por fila. Se dibuja directo a la pantalla mientras llega
  // (no cabe en la RAM). Llamar justo después de aviso(). Si falla, queda el ícono normal.
  static const int MAX_ICONO = 112;
  bool iconoPropio(Aviso a, Client &c, int lado) {
    if (a == AVISO_NINGUNO || a >= NUM_AVISOS || lado < 16 || lado > MAX_ICONO) return false;
    _tft.fillRect(0, ZONA_Y, 320, ZONA_H, BOCA_NEGRO);
    _avisoMostrado = a;
    _avisoInicio = millis();
    _pasoIcono = -1;
    _iconoPropio = true;
    const int x0 = ICONO_X - lado / 2, y0 = ICONO_Y - lado / 2;
    uint16_t fila[MAX_ICONO];
    // Plazo total, no solo entre bytes: un cliente que manda gota a gota dejaría a Robotito
    // congelado hasta que el watchdog lo reinicie (#6).
    Plazo total;
    total.empezar(millis(), 3000);
    for (int y = 0; y < lado; y++) {
      uint8_t *p = (uint8_t *)fila;
      int falta = lado * 2;
      uint32_t t0 = millis();
      while (falta > 0) {
        int n = c.available() ? c.read(p, falta) : 0;
        if (n > 0) { p += n; falta -= n; t0 = millis(); }
        bool callado = n <= 0 && (!c.connected() || millis() - t0 > 2000);
        if (callado || total.vencio(millis())) {
          cambiarAviso(a, millis());  // no llegó completo: ícono normal
          return false;
        }
      }
      _tft.startWrite();
      _tft.setAddrWindow(x0, y0 + y, lado, 1);
      _tft.writePixels(fila, lado, true, false);
      _tft.endWrite();
    }
    return true;
  }

  // Durante 'ms' la boca habla (si el sonido está apagado, el .ino simula la voz)
  void hablar(uint32_t ms) { _habla.empezar(millis(), ms); }
  bool hablando() const { return _habla.corre(millis()); }

  // Línea pequeña de arriba (p. ej. "robotito.local  192.168.1.50"). Con un problema, en naranjo.
  void setEstado(const char *txt, uint16_t color = BOCA_GRIS) {
    if (strncmp(_estado, txt, sizeof(_estado) - 1) == 0 && color == _estadoColor) return;
    strncpy(_estado, txt, sizeof(_estado) - 1);
    _estado[sizeof(_estado) - 1] = '\0';
    _estadoColor = color;
    _estadoSucio = true;
    if (_frasesPausadas) dibujarTextos(millis());
  }

  // Barras de señal WiFi arriba a la derecha (0 = sin barras). parpadea: señal muy mala.
  void setSenal(uint8_t barras, uint16_t color, bool parpadea) {
    barras = min(barras, (uint8_t)4);
    if (barras == _senal && color == _senalColor && parpadea == _senalParpadea) return;
    _senal = barras; _senalColor = color; _senalParpadea = parpadea; _senalSucia = true;
  }

  // ---- Pantallas especiales en la zona de la boca ------------------------
  // Código QR (p. ej. para unirse al WiFi de Robotito o abrir su página)
  void mostrarQR(const char *texto) {
    QRCode qr;
    uint8_t datos[qrcode_getBufferSize(QR_VERSION)];
    if (qrcode_initText(&qr, datos, QR_VERSION, ECC_LOW, texto) != 0) return;
    _especial = ESP_QR;
    _tft.fillRect(0, ZONA_Y, 320, ZONA_H, BOCA_NEGRO);
    const int E = 3, M = 3;                     // 3 px por módulo y 3 módulos de margen blanco
    int lado = (qr.size + 2 * M) * E;
    int x0 = ICONO_X - lado / 2, y0 = ICONO_Y - lado / 2;
    _tft.fillRect(x0, y0, lado, lado, BOCA_BLANCO);
    for (uint8_t y = 0; y < qr.size; y++)
      for (uint8_t x = 0; x < qr.size; x++)
        if (qrcode_getModule(&qr, x, y)) _tft.fillRect(x0 + (M + x) * E, y0 + (M + y) * E, E, E, BOCA_NEGRO);
  }

  // Código de emparejamiento en grande ("482 913")
  void mostrarCodigo(const char *t, const char *codigo) {  // t: "Codigo para emparejar:"...
    _especial = ESP_CODIGO;
    _tft.fillRect(0, ZONA_Y, 320, ZONA_H, BOCA_NEGRO);
    _tft.setTextSize(2);
    _tft.setTextColor(BOCA_GRIS, BOCA_NEGRO);
    _tft.setCursor(160 - (int)strlen(t) * 6, 30);
    _tft.print(t);
    _tft.setTextSize(6);
    _tft.setTextColor(rgb565(80, 220, 255), BOCA_NEGRO);
    _tft.setCursor(160 - (int)strlen(codigo) * 18, 66);
    _tft.print(codigo);
  }

  void quitarEspecial() {
    if (_especial == ESP_NADA) return;
    _especial = ESP_NADA;
    _tft.fillRect(0, ZONA_Y, 320, ZONA_H, BOCA_NEGRO);
    for (int r = 0; r < FILAS; r++)
      for (int c = 0; c < COLS; c++) _celdas[r][c] = 1;  // repinta la boca completa
    _repintarDib = true;
    _avisoMostrado = NUM_AVISOS;                         // y el ícono, si hay un aviso
  }
  bool hayEspecial() const { return _especial != ESP_NADA; }

  // Estilo de la boca: 0 = clásico (30x12 LEDs), 1 = dibujo (80x32 puntos de color)
  void setEstilo(uint8_t e) {
    e = e ? 1 : 0;
    if (e == _estilo) return;
    _estilo = e;
    if (_especial == ESP_NADA && _avisoMostrado == AVISO_NINGUNO) _tft.fillRect(0, ZONA_Y, 320, ZONA_H, BOCA_NEGRO);
    for (int r = 0; r < FILAS; r++)
      for (int c = 0; c < COLS; c++) _celdas[r][c] = 1;
    _repintarDib = true;
  }

  // De noche la pantalla queda a un cuarto del brillo elegido
  void setNoche(bool n) { _noche = n; }

  // Casillas de métricas (k = 0..3). Un dato "propio" (puesto por la web) tapa al interno.
  void setDato(uint8_t k, const char *nombre, const char *valor) {
    if (k >= NUM_DATOS) return;
    _datos[k].propio = true;
    copiarDato(_datos[k], nombre, valor);
  }
  void borrarDato(uint8_t k) {
    if (k < NUM_DATOS) _datos[k].propio = false;  // el .ino vuelve a poner el interno
  }
  void datoInterno(uint8_t k, const char *nombre, const char *valor) {
    if (k < NUM_DATOS && !_datos[k].propio) copiarDato(_datos[k], nombre, valor);
  }

  void setBrillo(uint8_t pct) { _brillo = min(pct, (uint8_t)100); }
  // Ajuste por la luz de la pieza: no se guarda (vuelve a 100 si la cámara deja de mandar)
  void setAmbiente(uint8_t pct) { _ambiente = min(pct, (uint8_t)100); }
  uint8_t brillo() const { return _brillo; }

  // Mientras arranca (antes del loop) no hay expresión: no se muestran las frases
  void pausarFrases(bool p) { _frasesPausadas = p; }

private:
  static const int COLS = 30, FILAS = 12;
  static const int PASO = 10, LADO = 8;         // cada "LED": 8x8 px con 2 px de separación
  static const int X0 = (320 - COLS * PASO) / 2 + 1;
  static const int Y0 = 14;
  static const int Y_SEP1 = 140, Y_MSG = 148, Y_SEP2 = 190, Y_DATOS = 198;
  static const int CHARS_MSG = 26;              // 26 letras de 12 px por línea (tamaño 2)
  static const uint32_t MS_POR_FRAME = 33;

  struct Dato {
    char nombre[14] = "";
    char valor[7] = "";
    bool propio = false;
    bool sucio = true;
  };

  Adafruit_ST7789 &_tft;
  int8_t _pinLuz;
  uint16_t _celdas[FILAS][COLS];
  FormaBoca _f;
  Expresion _expr = ESPERANDO;
  uint32_t _inicioExpr = 0, _ultimoFrame = 0;
  Plazo _habla;
  float _boqueo = 0, _fase = 0;

  char _msg[53] = "";
  char _detalle[81] = "";       // segunda línea de una alerta, o el remate de un chiste
  bool _modoLetrero = false;    // título + detalle en dos líneas que avanzan (alerta o chiste)
  uint32_t _letreroInicio = 0, _inicio2 = 0;  // cuándo empezó a avanzar cada línea
  int _paso1 = -1, _paso2 = -1;  // posición del letrero ya dibujada en cada línea
  Plazo _revelar;               // chiste: cuándo aparece el remate (apagado: ya apareció o no hay)
  uint32_t _risaDesde = 0;      // chiste: cuándo apareció el remate (la carita se ríe)
  bool _remateListo = false;
  uint16_t _msgColor = BOCA_BLANCO;
  bool _msgActivo = false;
  Plazo _msgDura;               // apagado: el mensaje queda hasta que llegue otro
  char _msgMostrado[53] = "\x01";  // distinto de cualquier texto: fuerza el primer dibujo
  uint16_t _msgColorMostrado = 0;
  bool _frasesPausadas = true;

  char _estado[54] = "";
  uint16_t _estadoColor = BOCA_GRIS;
  bool _estadoSucio = true;
  uint8_t _senal = 0;
  uint16_t _senalColor = BOCA_GRIS;
  bool _senalParpadea = false, _senalSucia = true, _senalApagada = false;
  static const int X_SENAL = 299;   // 4 barras de 3 px (separadas 2 px) en x 299..316, y 1..11

  void dibujarSenal(uint32_t now) {
    bool apagada = _senalParpadea && (now / 500) % 2;
    if (!_senalSucia && apagada == _senalApagada) return;
    _senalSucia = false;
    _senalApagada = apagada;
    for (int k = 0; k < 4; k++) {
      int alto = 3 + k * 3, x = X_SENAL + k * 5;
      uint16_t col = (_senal == 0) ? BOCA_NEGRO : (k < _senal && !apagada ? _senalColor : BOCA_LINEA);
      _tft.fillRect(x, 1, 3, 11 - alto, BOCA_NEGRO);
      _tft.fillRect(x, 12 - alto, 3, alto, col);
    }
  }
  bool _noche = false;
  enum Especial : uint8_t { ESP_NADA, ESP_QR, ESP_CODIGO };
  Especial _especial = ESP_NADA;
  static const uint8_t QR_VERSION = 4;  // 33x33 módulos: hasta 78 letras (WIFI:... cabe)
  Dato _datos[NUM_DATOS];

  uint8_t _brillo = 80, _brilloAplicado = 255;
  uint8_t _ambiente = 100;  // % según la luz de la pieza (lo manda el Mac con la cámara)

  Aviso _avisoMostrado = AVISO_NINGUNO;
  uint32_t _avisoInicio = 0;
  int _pasoIcono = -1;  // último cuadro de animación dibujado
  bool _iconoPropio = false;  // el ícono en pantalla es el de la app (sin animación)

  void escribirLuz(uint8_t v) {
    analogWrite(_pinLuz, BOCA_BL_INVERTIDO ? 255 - v : v);
  }

  void aplicarBrillo() {
    if (_pinLuz < 0) return;
    uint8_t pct = (uint16_t)_brillo * _ambiente / 100;          // luz de la pieza (cámara)
    if (_expr == DURMIENDO) pct /= 5;                             // se atenúa al dormir
    if (_noche) pct = max(pct / 4, 2);
    if (pct == _brilloAplicado) return;
    _brilloAplicado = pct;
    escribirLuz((uint16_t)pct * 255 / 100);
  }

  // ---- "Zzz" al dormir: tres letras Z hechas de LEDs que suben a la derecha de la boca ----
  static const uint16_t COLOR_ZZZ = rgb565(150, 185, 255);
  struct LetraZ { int8_t x, y, n; };   // esquina superior izquierda y tamaño (LEDs)
  LetraZ _z[3];
  uint8_t _numZ = 0;

  void calcularZzz(uint32_t now) {
    _numZ = 0;
    if (_expr != DURMIENDO || now - _inicioExpr < 1500) return;
    float t = (now - _inicioExpr) / 1000.0f;
    for (int i = 0; i < 3; i++) {
      float fase = fmodf(t / 3.6f + i / 3.0f, 1.0f);   // 0 = recién nace, 1 = se va
      LetraZ &z = _z[_numZ++];
      z.n = 3 + (int)(fase * 2.99f);                    // crece de 3x3 a 5x5
      z.x = 20 + (int)(fase * 5.0f);
      z.y = 8 - (int)(fase * 10.0f);                    // sube y sale por arriba
    }
  }

  bool esZ(int r, int c) const {
    for (int i = 0; i < _numZ; i++) {
      const LetraZ &z = _z[i];
      int dx = c - z.x, dy = r - z.y;
      if (dx < 0 || dy < 0 || dx >= z.n || dy >= z.n) continue;
      if (dy == 0 || dy == z.n - 1 || dx == z.n - 1 - dy) return true;  // arriba, abajo, diagonal
    }
    return false;
  }

  // Animación propia de cada expresión (se suma a la forma base)
  void comportamiento(FormaBoca &f, uint32_t now, float dt) {
    float t = (now - _inicioExpr) / 1000.0f;
    float velOnda = 0;
    switch (_expr) {
      case PENSANDO:    f.desp += sinf(t * 0.8f) * 1.5f; break;
      case DURMIENDO: { float b = (sinf(t * 1.6f) + 1) * 0.5f; f.aSup += b * 0.7f; f.aInf += b * 0.7f; } break;
      case ENOJADO:     f.cy += ((now / 60) % 2) ? 0.25f : -0.25f; break;  // tiembla
      case SORPRENDIDO: { float p = sinf(t * 3.0f) * 0.4f; f.aSup += p; f.aInf += p; } break;
      case CONFUNDIDO:  f.incl += sinf(t * 0.7f) * 0.6f; velOnda = 0.8f; break;
      case CANSADO: {                                                      // bostezo cada 7 s
        float c = fmodf(t, 7.0f);
        if (c > 4.5f && c < 6.5f) {
          float s = sinf((c - 4.5f) / 2.0f * PI_F);
          f.aSup += 2.5f * s; f.aInf += 2.5f * s; f.ancho -= 3.0f * s; f.curva += 0.4f * s;
        }
      } break;
      case ENAMORADO: {                                                    // pum-pum
        float c = fmodf(t, 1.2f);
        if (c < 0.12f || (c > 0.25f && c < 0.37f)) { f.ancho += 1.0f; f.aInf += 0.6f; }
      } break;
      case MAREADO:     f.cy += sinf(t * 2.1f) * 0.6f; velOnda = 5.0f; break;
      case RISA:        f.aInf += fabsf(sinf(t * 9.0f)) * 1.5f - 0.8f; break;  // ja-ja
      default: break;
    }
    _fase += dt * velOnda;
    if (_fase > 2 * PI_F) _fase -= 2 * PI_F;
  }

  void dibujarBoca(const FormaBoca &f, uint16_t color) {
    uint16_t oscuro = (color >> 2) & 0x39E7;  // el interior de una boca abierta va más oscuro
    float top[COLS], bot[COLS];
    bool hay[COLS];
    for (int c = 0; c < COLS; c++) {
      float x = (c + 0.5f - COLS / 2.0f - f.desp) / max(f.ancho, 0.3f);
      hay[c] = f.ancho > 0.3f && fabsf(x) <= 1.0f;
      if (!hay[c]) continue;
      float e = sqrtf(1.0f - x * x);
      float yc = f.cy - f.curva * x * x + f.incl * x + f.onda * sinf(f.ondaK * PI_F * x + _fase);
      top[c] = yc - f.grosor / 2 - f.aSup * e;
      bot[c] = yc + f.grosor / 2 + f.aInf * e;
      if (bot[c] - top[c] < 1.0f) { float m = (top[c] + bot[c]) / 2; top[c] = m - 0.5f; bot[c] = m + 0.5f; }
    }
    for (int c = 0; c < COLS; c++) {
      float t = 0, b = 0;
      if (hay[c]) {
        // Se estira hasta la mitad del camino a cada vecina: las líneas empinadas no quedan cortadas
        t = top[c]; b = bot[c];
        for (int v = c - 1; v <= c + 1; v += 2) {
          if (v < 0 || v >= COLS || !hay[v]) continue;
          t = min(t, (top[c] + top[v]) / 2);
          b = max(b, (bot[c] + bot[v]) / 2);
        }
      }
      bool abierta = hay[c] && bot[c] - top[c] > 3.2f;
      for (int r = 0; r < FILAS; r++) {
        uint16_t col = BOCA_APAGADO;
        if (hay[c] && min((float)r + 1, b) - max((float)r, t) > 0.4f) {
          col = (abierta && r >= top[c] + 1 && r + 1 <= bot[c] - 1) ? oscuro : color;
          // Enojado: rejilla de dientes (separación cada 3 columnas y entre las dos filas)
          if (_expr == ENOJADO && bot[c] - top[c] > 2.5f) {
            int mitad = (int)floorf((top[c] + bot[c]) / 2);
            bool borde = r < top[c] + 0.6f || r + 1 > bot[c] - 0.6f;
            if (!borde && (c % 3 == 1 || r == mitad)) col = oscuro;
          }
        }
        if (_numZ && esZ(r, c)) col = COLOR_ZZZ;
        if (col != _celdas[r][c]) {
          _tft.fillRect(X0 + c * PASO, Y0 + r * PASO, LADO, LADO, col);
          _celdas[r][c] = col;
        }
      }
    }
  }


  // ---- Boca estilo "dibujo": 80x32 puntos de 4 px, 4 colores ------------------
  // Igual que docs/ojos-vista-previa (las bocas de las imágenes #26–41 de docs/ojos-vista-previa/ref).
  // Cada cuadro se arma en _dNuevo (2 bits por punto) y solo se pintan los puntos que cambiaron.
  // Se dibuja por columnas (intervalos de filas), así alcanza el tiempo sin coma flotante por punto.
  static const int DW = 80, DH = 32, DPASO = 4, DLADO = 3, DY0 = 13;
  enum { D_OFF = 0, D_BLANCO = 1, D_ROJO = 2, D_ROSA = 3 };
  uint8_t _estilo = 1;
  bool _repintarDib = true;
  uint8_t _dVisto[DH][DW / 4];   // lo que hay en pantalla
  uint8_t _dNuevo[DH][DW / 4];   // el cuadro que se está armando

  static uint16_t colorDib(uint8_t v) {
    static const uint16_t C[4] = {BOCA_APAGADO, rgb565(233, 246, 255), rgb565(138, 20, 40), rgb565(255, 122, 150)};
    return C[v & 3];
  }
  void ponPunto(int r, int c, uint8_t v) {
    if (r < 0 || r >= DH || c < 0 || c >= DW) return;
    uint8_t &b = _dNuevo[r][c >> 2], sh = (c & 3) * 2;
    b = (b & ~(3 << sh)) | (v << sh);
  }
  // Pinta en la columna c las filas cuyo centro cae entre lo y hi
  void ponCol(int c, float lo, float hi, uint8_t v) {
    if (c < 0 || c >= DW || hi < lo) return;
    int r0 = max(0, (int)ceilf(lo - 0.5f)), r1 = min(DH - 1, (int)floorf(hi - 0.5f));
    for (int r = r0; r <= r1; r++) ponPunto(r, c, v);
  }
  // Círculo relleno (puntas redondas de los trazos)
  void ponDisco(float x, float y, float rad, uint8_t v) {
    for (int c = (int)floorf(x - rad); c <= (int)ceilf(x + rad); c++) {
      float dx = c + 0.5f - x;
      if (fabsf(dx) > rad) continue;
      float hh = sqrtf(rad * rad - dx * dx);
      ponCol(c, y - hh, y + hh, v);
    }
  }
  // Elipse rellena, recortada a [lo, hi] por columna si se pide
  void ponElipse(float x, float y, float rx, float ry, uint8_t v) {
    if (rx <= 0 || ry <= 0) return;
    for (int c = (int)floorf(x - rx); c <= (int)ceilf(x + rx); c++) {
      float dx = (c + 0.5f - x) / rx;
      if (fabsf(dx) >= 1) continue;
      float hh = ry * sqrtf(1 - dx * dx);
      ponCol(c, y - hh, y + hh, v);
    }
  }
  // Trazo recto grueso (para piezas chicas: hoyuelo, raya de la lengua). Prueba punto a punto.
  void ponTrazo(float x0, float y0, float x1, float y1, float th, uint8_t v) {
    float h = th / 2, dx = x1 - x0, dy = y1 - y0, L2 = max(dx * dx + dy * dy, 0.0001f);
    for (int r = (int)floorf(min(y0, y1) - h); r <= (int)ceilf(max(y0, y1) + h); r++)
      for (int c = (int)floorf(min(x0, x1) - h); c <= (int)ceilf(max(x0, x1) + h); c++) {
        float px = c + 0.5f - x0, py = r + 0.5f - y0, u = constrain((px * dx + py * dy) / L2, 0.0f, 1.0f);
        float ex = px - u * dx, ey = py - u * dy;
        if (ex * ex + ey * ey <= h * h) ponPunto(r, c, v);
      }
  }

  struct OB {   // boca abierta genérica (ver boca() en la vista previa)
    float x = 40, y = 16, w = 20, lt = 0, rt = 0, top = 0, bot = 0, th = 2.4f;
    float teethT = 0, teethB = 0, tongue = 0, tx = 0;
    int8_t dimple = 0;
    const float *gaps = nullptr; uint8_t nGaps = 0;
  };
  static float cuad(float u, float a, float b, float c) { float g = 1 - u; return g * g * a + 2 * u * g * b + u * u * c; }
  static float cuadD(float u, float a, float b, float c) { return 2 * (1 - u) * (b - a) + 2 * u * (c - b); }

  // Esquinas (x±w/2, y+lt / y+rt). Borde de arriba tirado hacia (x, y+top), de abajo hacia (x, y+bot).
  // Si top ≈ bot es una línea (sonrisa cerrada); al hablar, bot baja y se abre.
  void boca(const OB &o) {
    float xl = o.x - o.w / 2, xr = o.x + o.w / 2, yl = o.y + o.lt, yr = o.y + o.rt, h = o.th / 2;
    bool linea = o.bot - o.top < 1.5f;
    float yTopM = o.y + (o.lt + o.rt) / 4 + o.top / 2, yBotM = o.y + (o.lt + o.rt) / 4 + o.bot / 2;
    float rxT = o.w * 0.32f * o.tongue, ryT = 2 + 6 * o.tongue;
    for (int c = (int)floorf(xl); c <= (int)ceilf(xr); c++) {
      float px = c + 0.5f;
      if (px < xl || px > xr) continue;
      float u = (px - xl) / o.w;
      float yT = cuad(u, yl, o.y + o.top, yr), sT = cuadD(u, yl, o.y + o.top, yr) / o.w;
      float yB = cuad(u, yl, o.y + o.bot, yr), sB = cuadD(u, yl, o.y + o.bot, yr) / o.w;
      if (!linea) {
        float lo = min(yT, yB), hi = max(yT, yB);
        ponCol(c, lo, hi, D_ROJO);
        bool hueco = false;
        for (uint8_t k = 0; k < o.nGaps; k++) if (fabsf(px - (o.x + o.gaps[k] * o.w / 2)) < 0.6f) hueco = true;
        if (o.teethT > 0 && !hueco) ponCol(c, lo, min(hi, yTopM + o.teethT), D_BLANCO);
        if (o.teethB > 0 && !hueco) ponCol(c, max(lo, yBotM - o.teethB), hi, D_BLANCO);
        if (rxT > 0) {
          float dx = (px - o.x - o.tx) / rxT;
          if (fabsf(dx) < 1) { float hh = ryT * sqrtf(1 - dx * dx), cy = yBotM + 1; ponCol(c, max(lo, cy - hh), min(hi, cy + hh), D_ROSA); }
        }
        float hb = min(h * sqrtf(1 + sB * sB), 3.0f * h);
        ponCol(c, yB - hb, yB + hb, D_BLANCO);
      }
      float ht = min(h * sqrtf(1 + sT * sT), 3.0f * h);
      ponCol(c, yT - ht, yT + ht, D_BLANCO);
    }
    ponDisco(xl, yl, h, D_BLANCO);
    ponDisco(xr, yr, h, D_BLANCO);
    if (o.dimple) {
      float d = o.dimple > 0 ? 1 : -1, sx = o.dimple > 0 ? xr : xl, sy = o.dimple > 0 ? yr : yl;
      ponTrazo(sx - d, sy - 3, sx + d * 1.2f, sy, 1.6f, D_BLANCO);
      ponTrazo(sx + d * 1.2f, sy, sx - d * 0.5f, sy + 3, 1.6f, D_BLANCO);
    }
  }
  // Zigzag (zig) o línea ondulada
  void onda(float x, float y, float w, float n, float a, float ph, bool zig, float th = 2.4f) {
    float xl = x - w / 2, h = th / 2, k = n * 2 * PI_F;
    for (int c = (int)floorf(xl); c <= (int)ceilf(xl + w); c++) {
      float f = (c + 0.5f - xl) / w;
      if (f < 0 || f > 1) continue;
      float u = f * k + ph, v, dv;
      if (zig) { v = (2 / PI_F) * asinf(sinf(u)); dv = cosf(u) >= 0 ? 2 / PI_F : -2 / PI_F; }
      else { v = sinf(u); dv = cosf(u); }
      float yy = y + v * a, s = a * dv * k / w, hh = min(h * sqrtf(1 + s * s), 3.0f * h);
      ponCol(c, yy - hh, yy + hh, D_BLANCO);
    }
    ponDisco(xl, y + a * (zig ? (2 / PI_F) * asinf(sinf(ph)) : sinf(ph)), h, D_BLANCO);
    ponDisco(xl + w, y + a * (zig ? (2 / PI_F) * asinf(sinf(k + ph)) : sinf(k + ph)), h, D_BLANCO);
  }
  // "o"
  void bocaO(float x, float y, float rx, float ry, bool lengua) {
    ponElipse(x, y, rx + 1.1f, ry + 1.1f, D_BLANCO);
    ponElipse(x, y, rx - 1.1f, ry - 1.1f, D_ROJO);
    if (lengua) {   // lengua: parte de abajo, dentro del interior
      float ri = rx - 1.1f, qi = ry - 1.1f, lx = rx * 0.8f, ly = ry * 0.6f;
      for (int c = (int)floorf(x - lx); c <= (int)ceilf(x + lx); c++) {
        float dx = c + 0.5f - x;
        if (fabsf(dx) >= lx || fabsf(dx) >= ri) continue;
        float hl = ly * sqrtf(1 - dx * dx / (lx * lx)), hi = qi * sqrtf(1 - dx * dx / (ri * ri));
        ponCol(c, max(y + ry - hl, y - hi), min(y + ry + hl, y + hi), D_ROSA);
      }
    }
  }
  static float rebote(float t, float f, float a) { return -fabsf(sinf(t * f)) * a; }

  void dibujarBocaDib(uint32_t now) {
    memset(_dNuevo, 0, sizeof(_dNuevo));
    const float t = segundosAnimacion(now), te = (now - _inicioExpr) / 1000.0f, tk = constrain(_boqueo, 0.0f, 1.0f);
    OB o;
    switch (_expr) {
      case ESPERANDO: o.w = 24; o.y = 13 + sinf(t * 1.5f) * 0.5f; o.top = 8; o.bot = 8 + tk * 12; o.tongue = tk * 0.5f; boca(o); break;
      case PENSANDO: {
        float side = sinf(t * 0.75f) > 0 ? -1 : 1;
        o.x = 40 + side * 8 + sinf(t * 3) * 0.8f; o.y = 17; o.w = 12; o.lt = side; o.rt = -side; o.bot = tk * 8; boca(o); break;
      }
      case DURMIENDO: { float b = (sinf(t * 1.3f) + 1) / 2; bocaO(40, 18, 2.6f + b * 1.6f, 2.4f + b * 2.4f + tk * 3, false); break; }
      case FELIZ: o.w = 38; o.y = 11 + (2 + rebote(t, 4, 3)) * 0.5f; o.top = 13; o.bot = 13 + tk * 12; o.th = 3; o.tongue = tk * 0.6f; boca(o); break;
      case TRISTE: o.w = 26; o.y = 21; o.top = -12 + sinf(t * 22) * 0.7f; o.bot = -12 + tk * 10; boca(o); break;
      case ENOJADO: {
        float q = fmodf(t, 4), sh = q < 0.5f ? sinf(t * 55) * 1.5f * (1 - q / 0.5f) : 0;
        o.x = 40 + sh; o.y = 20; o.w = 26; o.top = -14; o.bot = -2 + tk * 6; o.tongue = 0.6f; boca(o); break;
      }
      case SORPRENDIDO: { float q = fmodf(t, 3), pop = q < 0.25f ? sinf(q / 0.25f * PI_F) : 0; bocaO(40, 16, 5 + pop * 1.5f, 6 + pop * 2 + tk * 2, true); break; }
      case CONFUNDIDO: onda(40, 16, 46, 5, 3 + tk * 2, t * 4, true); break;
      case CANSADO: {
        float l = fmodf(te, 5), y = l < 1.6f ? sinf(l / 1.6f * PI_F) : 0;
        o.w = 20 + y * 6; o.y = 20 - y * 2; o.top = -12 - y * 8; o.bot = y * 2 + tk * 3; o.tongue = 0.7f; boca(o); break;
      }
      case GUINO: o.x = 41; o.y = 14; o.w = 26; o.lt = -1; o.rt = -4; o.top = 8; o.bot = 8 + tk * 10; o.dimple = 1; boca(o); break;
      case ENAMORADO: { float b = potencia6(fabsf(sinf(t * 4.5f))); o.w = 34 + b * 3; o.y = 9; o.top = 2; o.bot = 24 + b * 2 + tk * 3; o.tongue = 0.6f; boca(o); break; }
      case MAREADO: { float q = sinf(t * 2.2f); o.x = 40 + q * 5; o.y = 17; o.w = 22; o.lt = q * 3; o.rt = -q * 3; o.top = -3; o.bot = 10 + tk * 4; o.tongue = 0.6f; boca(o); break; }
      case RISA: {
        static const float G[5] = {-0.55f, -0.25f, 0.08f, 0.2f, 0.5f};
        float j = fabsf(sinf(t * 11));
        o.w = 46; o.y = 7 + (3 + rebote(t, 11, 4)) * 0.4f; o.top = -1; o.bot = 16 + j * 9; o.teethT = 5; o.gaps = G; o.nGaps = 5; o.tongue = 0.6f; boca(o); break;
      }
      case EMOCIONADO: o.w = 38; o.y = 7 + rebote(t, 3, 2); o.top = 0; o.bot = 24 + tk * 3; o.teethT = 4; o.tongue = 0.8f; boca(o); break;
      case KO: {
        o.w = 26; o.y = 14; o.top = -8; o.bot = 10 + tk * 3; o.lt = 2; o.rt = 2; boca(o);
        // lengua afuera que se balancea: cápsula girada alrededor de (46, 18)
        float a = sinf(t * 2) * 0.25f, ca = cosf(a), sa = sinf(a);
        for (int rr = 16; rr <= 32; rr++)
          for (int cc = 37; cc <= 56; cc++) {
            float dx = cc + 0.5f - 46, dy = rr + 0.5f - 18, lx = dx * ca + dy * sa, ly = -dx * sa + dy * ca;
            float qy = constrain(ly, 3.8f, 8.2f), ex = lx - 0.25f, ey = ly - qy;
            if (ex * ex + ey * ey <= 3.75f * 3.75f) ponPunto(rr, cc, fabsf(lx - 0.3f) < 0.6f && ly > 2 && ly < 8 ? D_ROJO : D_ROSA);
          }
        break;
      }
      case ABURRIDO: { float l = fmodf(te, 6), sus = l < 1.2f ? sinf(l / 1.2f * PI_F) : 0; o.x = 42; o.y = 17; o.w = 20; o.rt = -1; o.top = -0.5f; o.bot = -0.5f + sus * 6 + tk * 6; boca(o); break; }
      case CONCENTRADO: {
        float x = 45 + sinf(t * 6);
        for (int c = (int)floorf(x - 2.6f); c <= (int)ceilf(x + 2.6f); c++) {   // puntita de la lengua
          float dx = (c + 0.5f - x) / 2.6f;
          if (fabsf(dx) < 1) ponCol(c, 17.5f, 17.5f + 2.8f * sqrtf(1 - dx * dx), D_ROSA);
        }
        o.y = 16; o.w = 16; o.top = 0.5f; o.bot = 0.5f + tk * 6; boca(o); break;
      }
      case TIMIDO: { bool lejos = fmodf(te, 4) >= 1; o.x = lejos ? 34 + sinf(t * 30) * 0.5f : 38; o.y = 15; o.w = 12; o.lt = -1; o.top = 5; o.bot = 5 + tk * 6; boca(o); break; }
      case ESCEPTICO: { float k = (sinf(t * 1.2f) + 1) / 2; o.x = 46; o.y = 17; o.w = 16; o.lt = 1.5f + k; o.rt = -1 - k; o.top = -8; o.bot = 5 + tk * 3; o.tongue = 0.5f; boca(o); break; }
      case ASUSTADO: {
        static const float G[5] = {-0.6f, -0.3f, 0, 0.3f, 0.6f};
        float ch = fabsf(sinf(t * 30)) * 1.5f;
        o.w = 44; o.y = 16; o.lt = 3; o.rt = 3; o.top = -9; o.bot = 9 + ch + tk * 3; o.teethT = 3.5f; o.teethB = 3.5f; o.gaps = G; o.nGaps = 5; boca(o); break;
      }
      case LLORANDO: { float b = (sinf(t * 2) + 1) / 2; o.w = 28 + b * 4; o.y = 21 + sinf(t * 9) * 0.6f; o.lt = 2; o.rt = 2; o.top = -14 - b * 4; o.bot = -1 + b * 2; o.tongue = 0.6f; boca(o); break; }
      case PREOCUPADO: onda(40 + sinf(t * 0.9f) * 2, 18, 40, 2, 2 + tk * 2, t * 2.5f, false); break;
      case FURIOSO: {
        static const float G[3] = {-0.4f, 0, 0.4f};
        o.x = 40 + sinf(t * 45); o.w = 34; o.y = 10; o.top = -5; o.bot = 20 + fabsf(sinf(t * 6)) * 2 + tk * 3;
        o.teethT = 4; o.teethB = 4; o.gaps = G; o.nGaps = 3; o.tongue = 0.5f; boca(o); break;
      }
      default: o.w = 24; o.y = 13; o.top = 8; o.bot = 8 + tk * 12; boca(o); break;
    }
    // Pinta solo lo que cambió
    for (int r = 0; r < DH; r++)
      for (int b = 0; b < DW / 4; b++) {
        uint8_t n = _dNuevo[r][b];
        if (!_repintarDib && n == _dVisto[r][b]) continue;
        uint8_t v = _dVisto[r][b];
        for (int k = 0; k < 4; k++) {
          uint8_t a = (n >> (k * 2)) & 3;
          if (_repintarDib || a != ((v >> (k * 2)) & 3)) {
            int c = b * 4 + k;
            _tft.fillRect(c * DPASO, DY0 + r * DPASO, DLADO, DLADO, colorDib(a));
          }
        }
        _dVisto[r][b] = n;
      }
    _repintarDib = false;
  }

  // ---- Íconos de aviso (en la zona de la boca) ---------------------------
  static const int ICONO_X = 160, ICONO_Y = 76;          // centro del ícono
  static const int ZONA_Y = 13, ZONA_H = Y_SEP1 - 13;    // zona de la boca a borrar

  void cambiarAviso(Aviso a, uint32_t now) {
    _tft.fillRect(0, ZONA_Y, 320, ZONA_H, BOCA_NEGRO);
    _avisoMostrado = a;
    _avisoInicio = now;
    _pasoIcono = -1;
    _iconoPropio = false;
    if (a != AVISO_NINGUNO) {
      dibujarIcono(a);
    } else {
      for (int r = 0; r < FILAS; r++)
        for (int c = 0; c < COLS; c++) _celdas[r][c] = 1;  // repinta la boca completa
    _repintarDib = true;
    }
  }

  // Línea gruesa: varias líneas corridas en vertical y horizontal
  void linea(int x0, int y0, int x1, int y1, int g, uint16_t col) {
    for (int k = -g / 2; k <= g / 2; k++) {
      _tft.drawLine(x0 + k, y0, x1 + k, y1, col);
      _tft.drawLine(x0, y0 + k, x1, y1 + k, col);
    }
  }

  void pastilla(int x, int y, int w, int h, uint16_t col) {
    _tft.fillRoundRect(x - 3, y - 3, w + 6, h + 6, min(w, h) / 2 + 3, BOCA_NEGRO);
    _tft.fillRoundRect(x, y, w, h, min(w, h) / 2, col);
  }

  // Parte fija de cada ícono (se dibuja una vez al llegar el aviso)
  void dibujarIcono(Aviso a) {
    const int cx = ICONO_X, cy = ICONO_Y;
    uint16_t col = COLOR_AVISO[a];
    if (a == AVISO_EMAIL) {                     // sobre con solapa en V
      const int W = 130, H = 86, x0 = cx - W / 2, y0 = cy - H / 2;
      for (int k = 0; k < 4; k++) _tft.drawRoundRect(x0 + k, y0 + k, W - 2 * k, H - 2 * k, 8 - k, col);
      int vy = y0 + H * 6 / 10;
      linea(x0 + 5, y0 + 5, cx, vy, 4, col);
      linea(x0 + W - 6, y0 + 5, cx, vy, 4, col);
      linea(x0 + 5, y0 + H - 6, x0 + W * 2 / 5, vy - 8, 3, col);
      linea(x0 + W - 6, y0 + H - 6, x0 + W * 3 / 5, vy - 8, 3, col);
    } else if (a == AVISO_SLACK) {              // "#" de cuatro barras redondeadas
      const int G = 18, L = 96, S = 21;
      int ax = cx - S - G / 2, bx = cx + S - G / 2, cy1 = cy - S - G / 2, ey = cy + S - G / 2;
      pastilla(ax, cy - L / 2, G, L, col);
      pastilla(cx - L / 2, cy1, L, G, col);
      pastilla(bx, cy - L / 2, G, L, col);
      pastilla(cx - L / 2, ey, L, G, col);
      // la vertical izquierda pasa por encima de la horizontal de abajo
      _tft.fillRect(ax - 3, cy + 6, G + 6, L / 2 - 2, BOCA_NEGRO);
      _tft.fillRect(ax, cy, G, L / 2 - G / 2, col);
      _tft.fillRoundRect(ax, cy + L / 2 - G, G, G, G / 2, col);
    } else if (a == AVISO_MENSAJE) {            // globo de chat
      const int W = 136, H = 70, x0 = cx - W / 2, y0 = cy - H / 2 - 6;
      _tft.fillRoundRect(x0, y0, W, H, 26, col);
      _tft.fillTriangle(x0 + 20, y0 + H - 4, x0 + 48, y0 + H - 4, x0 + 12, y0 + H + 18, col);
    } else if (a == AVISO_CLAUDE) {             // chispa de rayos
      const int RAYOS = 10;
      for (int i = 0; i < RAYOS; i++) {
        float ang = i * 2 * PI_F / RAYOS - PI_F / 2;
        float largo = i % 2 ? 36.0f : 50.0f;
        float ca = cosf(ang), sa = sinf(ang);
        int x0 = cx + (int)(ca * 19), y0 = cy + (int)(sa * 19);
        int x1 = cx + (int)(ca * largo), y1 = cy + (int)(sa * largo);
        linea(x0, y0, x1, y1, 5, col);
        _tft.fillCircle(x1, y1, 4, col);
      }
    } else if (a == AVISO_INFO) {               // círculo con una "i"
      _tft.fillCircle(cx, cy, 46, col);
      _tft.fillCircle(cx, cy - 24, 7, BOCA_NEGRO);
      _tft.fillRoundRect(cx - 6, cy - 10, 13, 40, 4, BOCA_NEGRO);
    } else if (a == AVISO_EXITO) {              // círculo; el visto se dibuja animado
      _tft.fillCircle(cx, cy, 46, col);
    } else if (a == AVISO_ADVERTENCIA) {        // triángulo; el "!" parpadea
      _tft.fillTriangle(cx, cy - 52, cx - 60, cy + 46, cx + 60, cy + 46, col);
    } else if (a == AVISO_ERROR) {              // círculo con una X; parpadea
      iconoError(col);
    } else if (a == AVISO_CHISTE) {             // carita con ojos "^ ^"; la boca se ríe
      _tft.fillCircle(cx, cy, 46, col);
      for (int s = -1; s <= 1; s += 2) {
        linea(cx + s * 27, cy - 10, cx + s * 17, cy - 20, 5, BOCA_NEGRO);
        linea(cx + s * 17, cy - 20, cx + s * 7, cy - 10, 5, BOCA_NEGRO);
      }
      bocaChiste(0);
    } else {                                    // campana
      _tft.fillCircle(cx, cy - 44, 6, col);                    // argolla
      _tft.fillCircle(cx, cy - 16, 26, col);                   // cúpula
      _tft.fillRect(cx - 26, cy - 16, 53, 26, col);            // cuerpo
      _tft.fillRoundRect(cx - 38, cy + 8, 77, 14, 6, col);     // borde
      _tft.fillCircle(cx, cy + 30, 8, col);                    // badajo
    }
  }

  // Parte animada (pocos píxeles por cuadro)
  void animarIcono(uint32_t now) {
    if (_iconoPropio) return;
    uint32_t t = now - _avisoInicio;
    const int cx = ICONO_X, cy = ICONO_Y;
    uint16_t col = COLOR_AVISO[_avisoMostrado];
    int paso;
    switch (_avisoMostrado) {
      case AVISO_EMAIL: {                       // punto rojo de "nuevo" que late
        paso = (int)(2.5f * (1 + sinf(now / 160.0f)));
        if (paso == _pasoIcono) return;
        int px = cx + 65 - 2, py = cy - 43 + 1;
        _tft.fillCircle(px, py, 19, BOCA_NEGRO);
        _tft.fillCircle(px, py, 11 + paso, rgb565(255, 70, 60));
      } break;
      case AVISO_MENSAJE: {                     // tres puntitos "escribiendo..."
        paso = (now / 220) % 4;
        if (paso == _pasoIcono) return;
        int y0 = cy - 35 - 6;
        _tft.fillRect(cx - 50, y0 + 18, 100, 34, col);
        for (int i = 0; i < 3; i++)
          _tft.fillCircle(cx - 30 + i * 30, y0 + 35 - (i == paso ? 6 : 0), 9, BOCA_NEGRO);
      } break;
      case AVISO_CLAUDE: {                      // el centro "respira"
        paso = (int)(3 * (1 + sinf(t / 260.0f)));
        if (paso == _pasoIcono) return;
        _tft.fillCircle(cx, cy, 16, BOCA_NEGRO);
        _tft.fillCircle(cx, cy, 9 + paso, col);
      } break;
      case AVISO_CAMPANA: {                     // ondas que suenan los primeros segundos
        paso = (t < 2500 || (t % 6000) < 900) ? (int)((t / 150) % 2) + 1 : 0;
        if (paso == _pasoIcono) return;
        _tft.fillRect(cx - 80, cy - 40, 34, 50, BOCA_NEGRO);
        _tft.fillRect(cx + 47, cy - 40, 34, 50, BOCA_NEGRO);
        for (int k = 0; k < paso; k++) {
          int o = 50 + k * 13;
          linea(cx - o, cy - 30, cx - o - 7, cy - 14, 3, col);
          linea(cx - o - 7, cy - 14, cx - o, cy + 2, 3, col);
          linea(cx + o, cy - 30, cx + o + 7, cy - 14, 3, col);
          linea(cx + o + 7, cy - 14, cx + o, cy + 2, 3, col);
        }
      } break;
      case AVISO_INFO: {                        // un anillo que se expande, como un radar
        paso = (t / 260) % 4;
        if (paso == _pasoIcono) return;
        for (int r = 50; r <= 62; r++) _tft.drawCircle(cx, cy, r, BOCA_NEGRO);
        if (paso < 3) for (int k = 0; k < 2; k++) _tft.drawCircle(cx, cy, 51 + paso * 4 + k, col);
      } break;
      case AVISO_EXITO: {                       // el visto se traza solo en medio segundo
        paso = min((int)(t / 45), 12);
        if (paso == _pasoIcono) return;
        // dos tramos: de (−24,+2) a (−7,+20) y de ahí a (+26,−18)
        float f = paso / 12.0f;
        float f1 = min(f / 0.35f, 1.0f), f2 = f > 0.35f ? (f - 0.35f) / 0.65f : 0;
        linea(cx - 24, cy + 2, cx - 24 + (int)(17 * f1), cy + 2 + (int)(18 * f1), 9, BOCA_NEGRO);
        if (f2 > 0) linea(cx - 7, cy + 20, cx - 7 + (int)(33 * f2), cy + 20 - (int)(38 * f2), 9, BOCA_NEGRO);
      } break;
      case AVISO_ADVERTENCIA: {                 // el "!" se prende y se apaga
        paso = (t / 420) % 2;
        if (paso == _pasoIcono) return;
        uint16_t c2 = paso ? col : BOCA_NEGRO;
        _tft.fillRoundRect(cx - 7, cy - 24, 14, 44, 5, c2);
        _tft.fillCircle(cx, cy + 32, 7, c2);
      } break;
      case AVISO_ERROR: {                       // parpadea 4 s y luego cada 3 s
        paso = (t < 4000 || t % 3000 < 1000) ? (int)((t / 250) % 2) : 0;
        if (paso == _pasoIcono) return;
        iconoError(paso ? (col >> 1) & 0x7BEF : col);
      } break;
      case AVISO_CHISTE: {                      // ríe al llegar y, con ganas, con el remate
        uint32_t r = now - _risaDesde;
        bool riendo = t < 1200 || (_risaDesde && (r < 3500 || r % 5000 < 1000));
        paso = riendo ? (int)((t / 150) % 2) + 1 : 0;
        if (paso == _pasoIcono) return;
        bocaChiste(paso);
      } break;
      default: return;
    }
    _pasoIcono = paso;
  }

  void iconoError(uint16_t col) {
    const int cx = ICONO_X, cy = ICONO_Y;
    _tft.fillCircle(cx, cy, 46, col);
    linea(cx - 21, cy - 21, cx + 21, cy + 21, 9, BOCA_NEGRO);
    linea(cx + 21, cy - 21, cx - 21, cy + 21, 9, BOCA_NEGRO);
  }

  // Media luna rellena hacia abajo (centro arriba)
  void semicirculo(int cx, int cy, int r, uint16_t col) {
    for (int dy = 0; dy <= r; dy++) {
      int w = (int)sqrtf((float)(r * r - dy * dy));
      _tft.drawFastHLine(cx - w, cy + dy, 2 * w + 1, col);
    }
  }

  // Boca de la carita del chiste: 0 = sonrisa cerrada, 1 = abierta (ja), 2 = medio abierta
  void bocaChiste(int forma) {
    const int cx = ICONO_X, cy = ICONO_Y + 4;
    const uint16_t col = COLOR_AVISO[AVISO_CHISTE];
    _tft.fillRect(cx - 29, cy - 8, 59, 38, col);
    if (forma == 0) {                           // sonrisa: media luna negra menos otra amarilla
      semicirculo(cx, cy, 24, BOCA_NEGRO);
      semicirculo(cx, cy - 8, 24, col);
      return;
    }
    int r = forma == 1 ? 28 : 22;
    semicirculo(cx, cy, r, BOCA_NEGRO);
    _tft.fillCircle(cx, cy + r * 6 / 10, r / 4 + 1, rgb565(255, 90, 90));  // lengua
  }

  void dibujarMarco() {
    _tft.drawFastHLine(0, Y_SEP1, 320, BOCA_LINEA);
    _tft.drawFastHLine(0, Y_SEP2, 320, BOCA_LINEA);
    for (int k = 1; k < NUM_DATOS; k++) _tft.drawFastVLine(k * 80, Y_SEP2 + 4, 240 - Y_SEP2 - 8, BOCA_LINEA);
  }

  // Escribe 'txt' centrado en 'ancho' letras, rellenando con espacios (borra lo anterior)
  void imprimirCentrado(int x, int y, const char *txt, int ancho, uint8_t tam, uint16_t color) {
    char b[60];
    int n = min((int)strlen(txt), ancho);
    int izq = (ancho - n) / 2;
    memset(b, ' ', ancho);
    memcpy(b + izq, txt, n);
    b[ancho] = '\0';
    _tft.setTextSize(tam);
    _tft.setTextColor(color, BOCA_NEGRO);
    _tft.setCursor(x, y);
    _tft.print(b);
  }

  void imprimirIzq(int x, int y, const char *txt, int ancho, uint8_t tam, uint16_t color) {
    char b[60];
    int n = min((int)strlen(txt), ancho);
    memset(b, ' ', ancho);
    memcpy(b, txt, n);
    b[ancho] = '\0';
    _tft.setTextSize(tam);
    _tft.setTextColor(color, BOCA_NEGRO);
    _tft.setCursor(x, y);
    _tft.print(b);
  }

  // Corta el mensaje en dos líneas, de preferencia en un espacio
  static void partir(const char *s, char *l1, char *l2) {
    size_t n = strlen(s);
    if (n <= CHARS_MSG) { strcpy(l1, s); l2[0] = '\0'; return; }
    int corte = CHARS_MSG;
    for (int i = CHARS_MSG; i > 10; i--) if (s[i] == ' ') { corte = i; break; }
    memcpy(l1, s, corte);
    l1[corte] = '\0';
    const char *resto = s + corte;
    while (*resto == ' ') resto++;
    strncpy(l2, resto, CHARS_MSG);
    l2[CHARS_MSG] = '\0';
  }

  // Una línea de 26 letras: centrada si cabe; si no, una ventana que avanza una letra cada
  // MS_LETRERO tras una pausa (vuelve a empezar después de 4 espacios). -1 = texto vacío.
  static const uint32_t MS_LETRERO = 220, PAUSA_LETRERO = 1500;
  void lineaLetrero(int y, const char *s, int &pasoDibujado, uint32_t now, uint16_t color, uint32_t inicio) {
    int n = strlen(s);
    int paso = 0;
    if (n > CHARS_MSG) {
      uint32_t t = now - inicio;
      paso = t > PAUSA_LETRERO ? (int)((t - PAUSA_LETRERO) / MS_LETRERO) % (n + 4) : 0;
    }
    if (paso == pasoDibujado) return;
    pasoDibujado = paso;
    if (n <= CHARS_MSG) { imprimirCentrado(4, y, s, CHARS_MSG, 2, color); return; }
    char v[CHARS_MSG + 1];
    for (int i = 0; i < CHARS_MSG; i++) {
      int k = (paso + i) % (n + 4);
      v[i] = k < n ? s[k] : ' ';
    }
    v[CHARS_MSG] = '\0';
    imprimirIzq(4, y, v, CHARS_MSG, 2, color);
  }

  // Tiempo hasta que un texto de n letras se leyó entero (si avanza, hasta que pasó la última)
  static uint32_t msLeer(size_t n, uint32_t minimo) {
    return n <= CHARS_MSG ? minimo : PAUSA_LETRERO + (n - CHARS_MSG) * MS_LETRERO + 1500;
  }

  // Pasa a dos líneas que avanzan: _msg arriba y 'detalle' abajo
  void empezarLetrero(const char *detalle) {
    strncpy(_detalle, detalle, sizeof(_detalle) - 1);
    _detalle[sizeof(_detalle) - 1] = '\0';
    _modoLetrero = true;
    _letreroInicio = _inicio2 = millis();
    _paso1 = _paso2 = -1;
    _msgMostrado[0] = '\x01';  // al terminar, se repinta el texto normal
    _tft.fillRect(0, Y_MSG, 320, Y_SEP2 - Y_MSG - 1, BOCA_NEGRO);
    if (_iconoPropio) _avisoMostrado = NUM_AVISOS;
  }

  void dibujarTextos(uint32_t now) {
    if (_msgActivo && _msgDura.vencio(now)) {
      _msgActivo = _modoLetrero = false;
      _detalle[0] = '\0';
      _revelar.apagar();
      _risaDesde = 0;
    }
    if (_revelar.vencio(now)) {  // chiste: ahora el remate
      _risaDesde = now;
      _inicio2 = now;
      _paso2 = -1;
      _remateListo = true;
    }

    if (_msgActivo && _modoLetrero) {            // alerta o chiste: dos líneas
      lineaLetrero(Y_MSG, _msg, _paso1, now, _msgColor, _letreroInicio);
      lineaLetrero(Y_MSG + 20, _revelar.activo() ? "" : _detalle, _paso2, now, BOCA_BLANCO, _inicio2);
    } else {
      dibujarMensaje(now);
    }
    dibujarEstadoYDatos();
  }

  void dibujarMensaje(uint32_t now) {
    const char *txt = _msgActivo ? _msg : (_frasesPausadas ? "" : FRASES_BOCA[_expr]);
    uint16_t color = _msgActivo ? _msgColor : COLORES_BOCA[_expr];
    if (strcmp(txt, _msgMostrado) != 0 || color != _msgColorMostrado) {
      char l1[CHARS_MSG + 1], l2[CHARS_MSG + 1];
      partir(txt, l1, l2);
      int y = l2[0] ? Y_MSG : Y_MSG + 10;  // una sola línea: centrada en vertical
      if (!l2[0]) _tft.fillRect(0, Y_MSG, 320, Y_SEP2 - Y_MSG - 1, BOCA_NEGRO);
      imprimirCentrado(4, y, l1, CHARS_MSG, 2, color);
      if (l2[0]) imprimirCentrado(4, Y_MSG + 20, l2, CHARS_MSG, 2, color);
      strncpy(_msgMostrado, txt, sizeof(_msgMostrado) - 1);
      _msgMostrado[sizeof(_msgMostrado) - 1] = '\0';
      _msgColorMostrado = color;
    }
  }

  void dibujarEstadoYDatos() {
    if (_estadoSucio) {
      imprimirCentrado(1, 3, _estado, 49, 1, _estadoColor);   // 49 letras: deja lugar a las barras
      _estadoSucio = false;
    }
    dibujarSenal(millis());

    for (int k = 0; k < NUM_DATOS; k++) {
      Dato &d = _datos[k];
      if (!d.sucio) continue;
      int x = k * 80 + 4;
      imprimirIzq(x, Y_DATOS, d.nombre, 12, 1, BOCA_GRIS);
      imprimirIzq(x, Y_DATOS + 16, d.valor, 6, 2, BOCA_BLANCO);
      d.sucio = false;
    }
  }

  static void copiarDato(Dato &d, const char *nombre, const char *valor) {
    if (strncmp(d.nombre, nombre, sizeof(d.nombre) - 1) == 0 &&
        strncmp(d.valor, valor, sizeof(d.valor) - 1) == 0) return;
    strncpy(d.nombre, nombre, sizeof(d.nombre) - 1);
    d.nombre[sizeof(d.nombre) - 1] = '\0';
    strncpy(d.valor, valor, sizeof(d.valor) - 1);
    d.valor[sizeof(d.valor) - 1] = '\0';
    d.sucio = true;
  }
};
