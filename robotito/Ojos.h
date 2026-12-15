// Ojos.h — Motor de animación para dos ojos en pantallas OLED SSD1306 (128x64)
//
// Cada ojo es un rectángulo redondeado (estilo "robot"). La mirada y la forma
// se mueven con física de resorte (salto rápido, leve rebote y acomodo), los
// ojos se estiran al moverse rápido, hay perspectiva al mirar a los lados,
// microsaltos, parpadeo asimétrico, entradas propias por expresión y secuencias.
//
// Convención: "izq" es la pantalla que queda a la IZQUIERDA vista de frente
// (desde quien mira al robot). Su lado "interno" (hacia la nariz) es el derecho.
#pragma once

// PI de Arduino es double: con él cada cálculo de los dibujos usaría doble precisión
#ifndef PI_F
#define PI_F 3.14159265f
#endif

inline float potencia6(float x) { float c = x * x * x; return c * c; }  // más barato que powf(x, 6)

#include "Plazo.h"
#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// Pon en 0 si no te gusta el pequeño reflejo dentro de los ojos.
#ifndef OJOS_BRILLO
#define OJOS_BRILLO 1
#endif

enum Expresion : uint8_t {
  ESPERANDO,
  PENSANDO,
  DURMIENDO,
  FELIZ,
  TRISTE,
  ENOJADO,
  SORPRENDIDO,
  CONFUNDIDO,
  CANSADO,
  GUINO,
  ENAMORADO,
  MAREADO,
  RISA,
  // v2.4: nuevas (estilo "dibujo", basadas en las imágenes de docs/ojos-vista-previa/ref)
  EMOCIONADO,
  KO,
  ABURRIDO,
  CONCENTRADO,
  TIMIDO,
  ESCEPTICO,
  ASUSTADO,
  LLORANDO,
  PREOCUPADO,
  FURIOSO,
  NUM_EXPRESIONES
};

static const char* const NOMBRES_EXPRESION[NUM_EXPRESIONES] = {
  "esperando", "pensando", "durmiendo", "feliz", "triste", "enojado",
  "sorprendido", "confundido", "cansado", "guino", "enamorado", "mareado", "risa",
  "emocionado", "ko", "aburrido", "concentrado", "timido", "esceptico", "asustado",
  "llorando", "preocupado", "furioso"
};

// Estilos de ojos: 0 = el original (bloque redondeado), 1 = "dibujo" (globo, pupila y cejas)
enum EstiloOjos : uint8_t { ESTILO_CLASICO = 0, ESTILO_DIBUJO = 1, NUM_ESTILOS };

// ---- Secuencias: pasos encadenados de expresión (+ mirada opcional) ---------

static const int8_t SIN_MIRADA = -128;

struct PasoSecuencia {
  Expresion expr;
  int8_t x, y;    // mirada en -100..100, o SIN_MIRADA
  uint16_t ms;    // duración; 0 = último paso (se queda ahí)
};

enum Secuencia : uint8_t {
  SEC_IDEA, SEC_DESPERTAR, SEC_ALREDEDOR, SEC_ENAMORARSE,
  NUM_SECUENCIAS,
  SEC_NINGUNA = 255
};

static const char* const NOMBRES_SECUENCIA[NUM_SECUENCIAS] = {
  "idea", "despertar", "alrededor", "enamorarse"
};

static const PasoSecuencia PASOS_IDEA[] = {
  {PENSANDO, SIN_MIRADA, SIN_MIRADA, 2600},
  {SORPRENDIDO, 0, -70, 700},
  {FELIZ, SIN_MIRADA, SIN_MIRADA, 2200},
  {ESPERANDO, SIN_MIRADA, SIN_MIRADA, 0},
};
static const PasoSecuencia PASOS_DESPERTAR[] = {
  {DURMIENDO, SIN_MIRADA, SIN_MIRADA, 2500},
  {SORPRENDIDO, 0, 0, 600},
  {CANSADO, SIN_MIRADA, SIN_MIRADA, 1800},
  {ESPERANDO, SIN_MIRADA, SIN_MIRADA, 0},
};
static const PasoSecuencia PASOS_ALREDEDOR[] = {
  {ESPERANDO, -95, 0, 900},
  {ESPERANDO, 95, 0, 900},
  {ESPERANDO, 90, -90, 700},
  {ESPERANDO, -90, -90, 700},
  {ESPERANDO, 0, 0, 500},
  {CONFUNDIDO, SIN_MIRADA, SIN_MIRADA, 1600},
  {ESPERANDO, SIN_MIRADA, SIN_MIRADA, 0},
};
static const PasoSecuencia PASOS_ENAMORARSE[] = {
  {SORPRENDIDO, 0, 0, 700},
  {ENAMORADO, SIN_MIRADA, SIN_MIRADA, 3200},
  {FELIZ, SIN_MIRADA, SIN_MIRADA, 1500},
  {ESPERANDO, SIN_MIRADA, SIN_MIRADA, 0},
};
static const PasoSecuencia* const SECUENCIAS[NUM_SECUENCIAS] = {
  PASOS_IDEA, PASOS_DESPERTAR, PASOS_ALREDEDOR, PASOS_ENAMORARSE
};

// ---- Avisos: el ícono va en la pantalla de la boca; los ojos lo miran ---------

// INFO..ERROR son alertas (POST /alerta, p. ej. desde Make.com): info, éxito, advertencia, error.
// CHISTE: un chiste que manda el Mac (POST /chiste): pregunta y, un rato después, el remate.
enum Aviso : uint8_t {
  AVISO_NINGUNO, AVISO_EMAIL, AVISO_SLACK, AVISO_MENSAJE, AVISO_CAMPANA, AVISO_CLAUDE,
  AVISO_INFO, AVISO_EXITO, AVISO_ADVERTENCIA, AVISO_ERROR, AVISO_CHISTE,
  NUM_AVISOS
};

static const char* const NOMBRES_AVISO[NUM_AVISOS] = {
  "", "email", "slack", "mensaje", "campana", "claude",
  "info", "success", "warning", "error", "chiste"
};

inline bool esAlerta(Aviso a) { return a >= AVISO_INFO && a <= AVISO_ERROR; }

// Lo que hay ahora en Robotito, de lo que menos manda a lo que más (S2). Algo nuevo entra solo
// si no hay nada de su nivel o más arriba: una reacción espera a cualquier aviso; un chiste,
// solo a otro chiste, a una alerta o a un QR; una reacción pendiente, hasta a la boca hablando.
enum Ocupa : int8_t {
  OCUPA_NADA = -1, OCUPA_HABLANDO, OCUPA_ANIMACION, OCUPA_AVISO, OCUPA_CHISTE, OCUPA_ALERTA, OCUPA_ESPECIAL
};
inline Ocupa queOcupa(bool hablando, bool animacion, Aviso aviso, bool especial) {
  if (especial) return OCUPA_ESPECIAL;   // un QR, un código o una alerta en la boca
  if (esAlerta(aviso)) return OCUPA_ALERTA;
  if (aviso == AVISO_CHISTE) return OCUPA_CHISTE;
  if (aviso != AVISO_NINGUNO) return OCUPA_AVISO;
  if (animacion) return OCUPA_ANIMACION;   // una secuencia o una expresión temporal
  if (hablando) return OCUPA_HABLANDO;
  return OCUPA_NADA;
}

// -----------------------------------------------------------------------------

struct FormaOjo {
  float ancho;
  float alto;
  float radio;
  float parpadoSup;   // píxeles que cubre el párpado superior
  float inclinacion;  // >0 baja el lado interno (enojo), <0 baja el externo (tristeza)
  float parpadoInf;   // corte en arco desde abajo (ojos sonrientes)
  float dy;           // desplazamiento vertical propio del ojo
};

class Ojos {
public:
  static const int ANCHO = 128;
  static const int ALTO = 64;
  static const uint32_t MS_POR_FRAME = 20;  // tope de 50 fps; el bus I2C pone el límite real

  Ojos(Adafruit_SSD1306 &izq, Adafruit_SSD1306 &der) : _pIzq(izq), _pDer(der) {}

  void begin() {
    aplicar(ESPERANDO);
    for (int i = 0; i < 2; i++) {
      _cur[i] = _tgt[i];
      _apCur[i] = _apTgt[i];
      _dCur[i] = _dTgt[i];
    }
    uint32_t now = millis();
    _ultimoFrame = now;
    _inicioFps = now;
    _esperaParpadeo.empezar(now, 1500);
    _mirada.empezar(now, 1000);
  }

  // ---- API pública -------------------------------------------------------

  // Cambia la expresión (y cancela cualquier secuencia en curso).
  void setExpresion(Expresion e) {
    _sec = SEC_NINGUNA;
    _temporal.apagar();
    _aviso = AVISO_NINGUNO;
    aplicar(e);
  }

  // Muestra un aviso durante 'ms' y luego vuelve a la expresión que tenía.
  // (El ícono y el texto los dibuja la pantalla de la boca.)
  // Las alertas ponen cara: contento si salió bien, sorprendido con una advertencia, triste con un error
  static Expresion caraDe(Aviso a) {
    static const Expresion CARA[NUM_AVISOS] = {
      ESPERANDO, ESPERANDO, ESPERANDO, ESPERANDO, ESPERANDO, ESPERANDO,
      ESPERANDO, FELIZ, SORPRENDIDO, TRISTE, FELIZ
    };
    return CARA[a];
  }

  void avisar(Aviso a, uint32_t ms) {
    if (a == AVISO_NINGUNO || a >= NUM_AVISOS) return;
    expresionTemporal(caraDe(a), ms);
    _aviso = a;
    _avisoDura.empezar(millis(), ms);
    // Primero mira bien hacia abajo, al ícono en la pantalla de la boca, y se queda ahí un rato
    _manualX = 0;
    _manualY = ABAJO_AVISO;
    _manual.empezar(millis(), MS_MIRAR_AVISO);
  }

  void quitarAviso() {
    if (_aviso == AVISO_NINGUNO) return;
    _aviso = AVISO_NINGUNO;
    _temporal.terminar();  // vuelve ya a la expresión previa
  }

  Aviso aviso() const { return _aviso; }
  const char* nombreAviso() const { return NOMBRES_AVISO[_aviso]; }

  static Aviso buscarAviso(const String &nombre) {
    for (uint8_t i = 1; i < NUM_AVISOS; i++) {
      if (nombre.equalsIgnoreCase(NOMBRES_AVISO[i])) return (Aviso)i;
    }
    return AVISO_NINGUNO;
  }

  // Muestra una expresión por un rato y luego vuelve a la que tenía.
  void expresionTemporal(Expresion e, uint32_t ms) {
    // Si dormía, lo que lo interrumpe (un aviso, una reacción) lo despierta: no vuelve a dormirse al terminar
    if (!_temporal.activo()) _exprPrevia = (_expr == DURMIENDO) ? ESPERANDO : _expr;
    _sec = SEC_NINGUNA;
    aplicar(e);
    _temporal.empezar(millis(), ms);
  }

  // true mientras corre una secuencia o una expresión temporal
  bool ocupado() const { return _sec != SEC_NINGUNA || _temporal.activo(); }

  // Inicia una secuencia por nombre. Devuelve false si no existe.
  bool iniciarSecuencia(const String &nombre, uint8_t pasoInicial = 0) {
    for (uint8_t i = 0; i < NUM_SECUENCIAS; i++) {
      if (nombre.equalsIgnoreCase(NOMBRES_SECUENCIA[i])) {
        _sec = (Secuencia)i;
        _secPaso = pasoInicial;
        _temporal.apagar();
        _aviso = AVISO_NINGUNO;
        entrarPaso(millis());
        return true;
      }
    }
    return false;
  }

  Expresion expresion() const { return _expr; }
  const char* nombreExpresion() const { return NOMBRES_EXPRESION[_expr]; }
  const char* nombreSecuencia() const { return _sec == SEC_NINGUNA ? "" : NOMBRES_SECUENCIA[_sec]; }
  float fps() const { return _fps; }
  uint16_t cambios() const { return _cambios; }  // aumenta en cada cambio de expresión

  static Expresion buscarExpresion(const String &nombre) {
    for (uint8_t i = 0; i < NUM_EXPRESIONES; i++) {
      if (nombre.equalsIgnoreCase(NOMBRES_EXPRESION[i])) return (Expresion)i;
    }
    return NUM_EXPRESIONES;
  }

  // Mirar hacia (x, y) en rango -1..1 durante 'ms' milisegundos.
  void mirar(float x, float y, uint32_t ms = 4000) {
    _manualX = constrain(x, -1.0f, 1.0f) * RANGO_X;
    _manualY = constrain(y, -1.0f, 1.0f) * RANGO_Y;
    _manual.empezar(millis(), ms);
  }

  // mascara: 1 = ojo izquierdo, 2 = derecho, 3 = ambos (guiño si es solo uno)
  void parpadear(uint8_t mascara = 3) {
    uint32_t now = millis();
    _parpadeando = true;
    _mascaraParpadeo = mascara;
    _inicioParpadeo = now;
    if (mascara == 3 && random(100) < 18) {
      _esperaParpadeo.empezar(now, 300);  // a veces, doble parpadeo
    } else {
      uint32_t factor = (_expr == CANSADO) ? 2 : 1;
      _esperaParpadeo.empezar(now, random(2200, 6000) / factor);
    }
  }

  void habilitar(bool izq, bool der) { _usarIzq = izq; _usarDer = der; }

  void setEstilo(uint8_t e) { _estilo = e < NUM_ESTILOS ? e : ESTILO_DIBUJO; }
  uint8_t estilo() const { return _estilo; }

  void setAuto(bool on) {
    _auto = on;
    _esperaAuto.empezar(millis(), 6000);
  }
  bool autoModo() const { return _auto; }

  // Llamar en cada loop(). Dibuja en memoria solo cuando toca un nuevo cuadro y entonces
  // devuelve true: el .ino lo envía a las pantallas (con el vigía del bus I2C).
  bool actualizar() {
    uint32_t now = millis();
    if (now - _ultimoFrame < MS_POR_FRAME) return false;
    float dt = (now - _ultimoFrame) / 1000.0f;
    if (dt > 0.05f) dt = 0.05f;  // evita saltos si algo bloqueó el loop
    _ultimoFrame = now;
    contarFps(now);

    if (_aviso != AVISO_NINGUNO && !_avisoDura.corre(now)) _aviso = AVISO_NINGUNO;
    if (_temporal.vencio(now)) {
      // Si otra expresión (una sacudida) interrumpió la del aviso, vuelve a la del aviso mientras
      // el ícono siga en la boca; al terminar el aviso, a la de antes. #8
      if (_aviso != AVISO_NINGUNO) {
        if (_expr != caraDe(_aviso)) aplicar(caraDe(_aviso));  // si ya la tiene, no la reinicia ni suena
        _temporal = _avisoDura;
      } else {
        aplicar(_exprPrevia);
      }
    }
    if (_sec != SEC_NINGUNA) {
      avanzarSecuencia(now);
    } else if (!_temporal.activo() && _auto && !_esperaAuto.corre(now)) {
      // Solo las tranquilas (nada de ko, llorando, furioso... sin motivo)
      static const Expresion AUTO[] = {ESPERANDO, PENSANDO, FELIZ, SORPRENDIDO, CONFUNDIDO, GUINO, ENAMORADO,
                                       RISA, EMOCIONADO, TIMIDO, CONCENTRADO, ABURRIDO, ESCEPTICO};
      Expresion e;
      do { e = AUTO[random(sizeof(AUTO) / sizeof(AUTO[0]))]; } while (e == _expr);
      aplicar(e);
      _esperaAuto.empezar(now, random(6000, 12000));
    }

    comportamiento(now);
    microsaltos(now);

    if (parpadeaSolo() && !_esperaParpadeo.corre(now)) {
      bool puedeGuinar = (_expr == ESPERANDO || _expr == FELIZ);
      parpadear(puedeGuinar && random(100) < 6 ? (uint8_t)random(1, 3) : 3);
    }

    // Física: mirada y forma con resorte; párpados y apertura con suavizado
    resorte(_miraX, _vX, _miraTgtX + _microX, 320.0f, 19.0f, dt);
    resorte(_miraY, _vY, _miraTgtY + _microY, 320.0f, 19.0f, dt);
    float kLid = min(1.0f, dt * 11.0f);
    for (int i = 0; i < 2; i++) {
      FormaOjo &c = _cur[i], &v = _vel[i];
      const FormaOjo &t = _tgt[i];
      resorte(c.ancho, v.ancho, t.ancho, 210.0f, 15.0f, dt);
      resorte(c.alto, v.alto, t.alto, 210.0f, 15.0f, dt);
      resorte(c.dy, v.dy, t.dy, 160.0f, 14.0f, dt);
      c.radio += (t.radio - c.radio) * kLid;
      c.parpadoSup += (t.parpadoSup - c.parpadoSup) * kLid;
      c.inclinacion += (t.inclinacion - c.inclinacion) * kLid;
      c.parpadoInf += (t.parpadoInf - c.parpadoInf) * kLid;

      // Estilo dibujo: tamaño con resorte (rebota), lo demás suavizado
      Dibujo &dc = _dCur[i], &dv = _dVel[i];
      const Dibujo &dt2 = _dTgt[i];
      resorte(dc.w, dv.w, dt2.w, 210.0f, 15.0f, dt);
      resorte(dc.h, dv.h, dt2.h, 210.0f, 15.0f, dt);
      dc.pr += (dt2.pr - dc.pr) * kLid;
      dc.lid += (dt2.lid - dc.lid) * kLid;
      dc.tilt += (dt2.tilt - dc.tilt) * kLid;
      dc.low += (dt2.low - dc.low) * kLid;
      dc.bDy += (dt2.bDy - dc.bDy) * kLid;
      dc.bAng += (dt2.bAng - dc.bAng) * kLid;
      dc.bCur += (dt2.bCur - dc.bCur) * kLid;
      dc.bTh += (dt2.bTh - dc.bTh) * kLid;

      bool dormirLento = (_expr == DURMIENDO && !_cabeceo.activo());
      float kAp = min(1.0f, dt * (dormirLento ? 1.2f : 12.0f));
      _apCur[i] += (_apTgt[i] - _apCur[i]) * kAp;
    }

    if (_usarIzq) _pIzq.clearDisplay();
    if (_usarDer) _pDer.clearDisplay();
    // Las pantallas de los ojos solo muestran los ojos (textos e íconos van en la boca)
    if (_estilo == ESTILO_DIBUJO) {
      if (_usarIzq) dibujarDibujo(_pIzq, 0, now);
      if (_usarDer) dibujarDibujo(_pDer, 1, now);
    } else {
      if (_usarIzq) dibujarOjo(_pIzq, 0, now);
      if (_usarDer) dibujarOjo(_pDer, 1, now);
    }
    return true;
  }

  // Prepara un cuadro de inmediato (al arrancar, para no dejar las pantallas vacías)
  void dibujarYa() {
    _ultimoFrame = millis() - MS_POR_FRAME;
    actualizar();
  }

private:
  static constexpr float RANGO_X = 28.0f;
  static constexpr float RANGO_Y = 8.0f;
  static constexpr float ABAJO_AVISO = 15.0f;     // cuánto bajan los ojos para mirar un aviso (px)
  static const uint32_t MS_MIRAR_AVISO = 3500;    // primera mirada al aviso

  Adafruit_SSD1306 &_pIzq;
  Adafruit_SSD1306 &_pDer;
  bool _usarIzq = true, _usarDer = true;

  Expresion _expr = ESPERANDO;
  uint8_t _estilo = ESTILO_DIBUJO;

  // Estilo dibujo: lo que cambia suave entre expresiones (por ojo)
  struct Dibujo {
    float w, h;         // globo (elipse)
    float pr;           // radio de la pupila
    float lid, tilt;    // párpado superior (0..1) e inclinación (>0 baja el lado interno)
    float low;          // párpado inferior (ojo sonriente), 0..1
    float bDy, bAng, bCur, bTh;  // ceja: altura, inclinación, curva, grosor
  };
  enum FormaDib : uint8_t { F_OJO, F_CORAZON, F_FELIZ, F_RISA, F_SUENO, F_LLANTO, F_CRUZ };
  enum ExtraDib : uint8_t { X_SUSTO = 1, X_RUBOR = 2, X_LAGRIMAS = 4, X_ZZZ = 8, X_DESTELLOS = 16, X_PESTANAS = 32 };
  Dibujo _dCur[2] = {}, _dVel[2] = {}, _dTgt[2] = {};
  uint8_t _dForma[2] = {F_OJO, F_OJO}, _dExtra[2] = {0, 0}, _dBrillo[2] = {1, 1};

  FormaOjo _cur[2] = {};
  FormaOjo _vel[2] = {};
  FormaOjo _tgt[2] = {};
  float _apCur[2] = {1, 1}, _apTgt[2] = {1, 1};

  float _miraX = 0, _miraY = 0, _vX = 0, _vY = 0;
  float _miraTgtX = 0, _miraTgtY = 0;
  float _microX = 0, _microY = 0;
  float _offX = 0, _offY = 0;  // sacudidas de entrada (sin resorte)
  float _manualX = 0, _manualY = 0;
  Plazo _manual;

  uint32_t _ultimoFrame = 0;
  uint32_t _inicioExpr = 0;
  Plazo _mirada;  // cuánto sostiene la mirada actual (apagado: toca mirar a otro lado)
  Plazo _esperaMicro;
  Plazo _esperaParpadeo;
  uint32_t _inicioParpadeo = 0;
  bool _parpadeando = false;
  uint8_t _mascaraParpadeo = 3;
  Plazo _esperaCabeceo, _cabeceo;  // cuándo cabecea dormido, y cuánto dura el cabeceo
  bool _auto = false;
  Plazo _esperaAuto;
  int8_t _ladoPensar = 1;

  Expresion _exprPrevia = ESPERANDO;
  Plazo _temporal;  // expresión temporal: al vencer vuelve a _exprPrevia

  Aviso _aviso = AVISO_NINGUNO;
  Plazo _avisoDura;

  Secuencia _sec = SEC_NINGUNA;
  uint8_t _secPaso = 0;
  Plazo _paso;  // cuánto dura el paso actual de la secuencia

  uint16_t _cambios = 0;
  uint16_t _frames = 0;
  uint32_t _inicioFps = 0;
  float _fps = 0;

  // ---- Expresiones -------------------------------------------------------

  void aplicar(Expresion e) {
    if (e >= NUM_EXPRESIONES) return;
    uint32_t now = millis();
    _expr = e;
    _cambios++;
    _inicioExpr = now;
    _mirada.apagar();
    _cabeceo.apagar();

    const FormaOjo base = {64, 48, 12, 0, 0, 0, 0};
    _tgt[0] = base;
    _tgt[1] = base;
    _apTgt[0] = _apTgt[1] = 1.0f;

    aplicarDibujo(e);

    switch (formaClasica(e)) {
      case PENSANDO:
        _tgt[0].ancho = 58; _tgt[0].alto = 40;
        _tgt[1].ancho = 58; _tgt[1].alto = 40;
        _tgt[1].parpadoSup = 10; _tgt[1].inclinacion = -5;  // una "ceja" levantada
        break;
      case DURMIENDO:
        _apTgt[0] = _apTgt[1] = 0.06f;
        _esperaCabeceo.empezar(now, random(5000, 9000));
        break;
      case FELIZ:
        _tgt[0].parpadoInf = _tgt[1].parpadoInf = 26;
        _vY -= 220;  // saltito de alegría
        break;
      case TRISTE:
        for (int i = 0; i < 2; i++) {
          _tgt[i].alto = 44; _tgt[i].parpadoSup = 14; _tgt[i].inclinacion = -10;
        }
        break;
      case ENOJADO:
        for (int i = 0; i < 2; i++) {
          _tgt[i].ancho = 60; _tgt[i].alto = 44;
          _tgt[i].parpadoSup = 14; _tgt[i].inclinacion = 11;
        }
        break;
      case SORPRENDIDO:
        for (int i = 0; i < 2; i++) {
          _tgt[i].ancho = 54; _tgt[i].alto = 58; _tgt[i].radio = 22;
          _vel[i].alto += 520;   // "pop": crece de golpe y se acomoda
          _vel[i].ancho += 260;
        }
        _vY -= 260;
        break;
      case CONFUNDIDO:
        _tgt[1].ancho = 50; _tgt[1].alto = 30; _tgt[1].parpadoSup = 6;
        _tgt[0].alto = 52;
        break;
      case CANSADO:
        for (int i = 0; i < 2; i++) {
          _tgt[i].parpadoSup = 22; _tgt[i].inclinacion = -4;
        }
        break;
      case GUINO:
        _tgt[0].parpadoInf = 24;  // izquierdo sonriente
        _apTgt[1] = 0.07f;        // derecho cerrado
        break;
      case RISA:
        for (int i = 0; i < 2; i++) {
          _tgt[i].ancho = 66; _tgt[i].alto = 44; _tgt[i].parpadoInf = 30;
        }
        _vY -= 250;
        break;
      default:
        break;
    }
  }

  // En el estilo clásico las expresiones nuevas usan la forma más parecida de las originales
  static Expresion formaClasica(Expresion e) {
    switch (e) {
      case EMOCIONADO:  return SORPRENDIDO;
      case KO:          return CONFUNDIDO;
      case ABURRIDO:    return CANSADO;
      case CONCENTRADO: return CANSADO;
      case TIMIDO:      return FELIZ;
      case ESCEPTICO:   return CONFUNDIDO;
      case ASUSTADO:    return SORPRENDIDO;
      case LLORANDO:    return TRISTE;
      case PREOCUPADO:  return TRISTE;
      case FURIOSO:     return ENOJADO;
      default:          return e;
    }
  }

  // Estilo dibujo: forma de cada ojo por expresión (las animaciones van en dibujarDibujo)
  void aplicarDibujo(Expresion e) {
    for (int i = 0; i < 2; i++) {
      _dTgt[i] = {52, 44, 11, 0, 0, 0, 0, 0, 3, 5};
      _dForma[i] = F_OJO;
      _dExtra[i] = 0;
      _dBrillo[i] = 1;
    }
    Dibujo &a = _dTgt[0], &b = _dTgt[1];
    auto ambos = [&](void (*f)(Dibujo &)) { f(a); f(b); };
    switch (e) {
      case PENSANDO:
        a.bDy = -5; a.bCur = 6;
        b.bAng = 3; b.lid = 0.2f; b.tilt = 0.2f;
        break;
      case DURMIENDO:
        ambos([](Dibujo &d) { d.bDy = 4; d.bAng = -1; d.bCur = 2; });
        _dForma[0] = _dForma[1] = F_SUENO;
        _dExtra[1] = X_ZZZ;
        break;
      case FELIZ:
        ambos([](Dibujo &d) { d.bDy = -4; d.bCur = 5; });
        _dForma[0] = _dForma[1] = F_FELIZ;
        break;
      case TRISTE:
        ambos([](Dibujo &d) { d.pr = 12; d.lid = 0.28f; d.tilt = -0.5f; d.bAng = -5; d.bDy = -1; });
        _dBrillo[0] = _dBrillo[1] = 2;
        break;
      case ENOJADO:
        ambos([](Dibujo &d) { d.pr = 10; d.lid = 0.3f; d.tilt = 0.55f; d.bAng = 7; d.bTh = 7; d.bDy = 4; d.bCur = 1; });
        break;
      case SORPRENDIDO:
        ambos([](Dibujo &d) { d.h = 50; d.pr = 6; d.bDy = -8; d.bCur = 6; });
        _dVel[0].h += 400; _dVel[1].h += 400;   // "pop"
        _dExtra[0] = _dExtra[1] = X_SUSTO;
        break;
      case CONFUNDIDO:
        a.bDy = -7; a.bCur = 6;
        b.bAng = 4; b.bDy = 2; b.h = 40; b.lid = 0.22f; b.tilt = 0.3f;
        break;
      case CANSADO:
        ambos([](Dibujo &d) { d.lid = 0.5f; d.tilt = -0.15f; d.bDy = 1; d.bAng = -1; d.bCur = 2; });
        break;
      case GUINO:
        a.bDy = -4; a.bCur = 5; a.pr = 12;
        b.bAng = 2; b.bDy = 2;
        _dForma[1] = F_FELIZ;
        _dExtra[1] = X_PESTANAS;
        break;
      case ENAMORADO:
        ambos([](Dibujo &d) { d.bDy = -4; d.bCur = 5; });
        _dForma[0] = _dForma[1] = F_CORAZON;
        break;
      case MAREADO:
        ambos([](Dibujo &d) { d.pr = 9; });
        break;
      case RISA:
        ambos([](Dibujo &d) { d.bDy = -7; d.bCur = 6; d.bAng = -1; });
        _dForma[0] = _dForma[1] = F_RISA;
        break;
      case EMOCIONADO:
        ambos([](Dibujo &d) { d.pr = 19; d.bDy = -5; d.bCur = 5; });
        _dBrillo[0] = _dBrillo[1] = 0;
        _dExtra[0] = _dExtra[1] = X_DESTELLOS;
        break;
      case KO:
        ambos([](Dibujo &d) { d.bDy = -2; d.bAng = -2; });
        _dForma[0] = _dForma[1] = F_CRUZ;
        break;
      case ABURRIDO:
        ambos([](Dibujo &d) { d.pr = 9; d.lid = 0.5f; d.bDy = 3; d.bCur = 0; });
        break;
      case CONCENTRADO:
        ambos([](Dibujo &d) { d.pr = 7; d.lid = 0.3f; d.tilt = 0.2f; d.bDy = 3; d.bAng = 3; d.bCur = 1; });
        break;
      case TIMIDO:
        ambos([](Dibujo &d) { d.low = 0.15f; d.bAng = -3; d.bDy = -1; });
        _dExtra[0] = _dExtra[1] = X_RUBOR;
        break;
      case ESCEPTICO:
        a.lid = 0.45f; a.tilt = 0.15f; a.bAng = 4; a.bDy = 4; a.bCur = 1;
        b.bDy = -8; b.bCur = 6;
        break;
      case ASUSTADO:
        ambos([](Dibujo &d) { d.w = 40; d.h = 48; d.pr = 5; d.bDy = -7; d.bAng = -3; d.bCur = 5; });
        _dExtra[0] = _dExtra[1] = X_SUSTO;
        break;
      case LLORANDO:
        ambos([](Dibujo &d) { d.bAng = -6; d.bDy = -1; });
        _dForma[0] = _dForma[1] = F_LLANTO;
        _dExtra[0] = _dExtra[1] = X_LAGRIMAS;
        break;
      case PREOCUPADO:
        ambos([](Dibujo &d) { d.pr = 9; d.lid = 0.3f; d.tilt = -0.5f; d.bAng = -5; d.bDy = -3; });
        break;
      case FURIOSO:
        ambos([](Dibujo &d) { d.pr = 4; d.lid = 0.18f; d.tilt = 0.65f; d.bAng = 8; d.bTh = 8; d.bDy = 4; d.bCur = 0; });
        _dBrillo[0] = _dBrillo[1] = 0;
        break;
      default:
        break;
    }
  }

  // ---- Secuencias --------------------------------------------------------

  void entrarPaso(uint32_t now) {
    const PasoSecuencia &p = SECUENCIAS[_sec][_secPaso];
    aplicar(p.expr);
    if (p.x != SIN_MIRADA) mirar(p.x / 100.0f, p.y / 100.0f, p.ms ? p.ms : 1500);
    if (p.ms == 0) {
      _sec = SEC_NINGUNA;  // último paso: la secuencia termina aquí
    } else {
      _paso.empezar(now, p.ms);
    }
  }

  void avanzarSecuencia(uint32_t now) {
    if (_paso.corre(now)) return;
    _secPaso++;
    entrarPaso(now);
  }

  // ---- Física y tiempos --------------------------------------------------

  // Resorte amortiguado: k = rigidez, d = amortiguación (con d bajo, rebota)
  static void resorte(float &x, float &v, float objetivo, float k, float d, float dt) {
    v += (k * (objetivo - x) - d * v) * dt;
    x += v * dt;
  }

  void contarFps(uint32_t now) {
    _frames++;
    if (now - _inicioFps >= 1000) {
      _fps = _frames * 1000.0f / (now - _inicioFps);
      _frames = 0;
      _inicioFps = now;
    }
  }

  bool parpadeaSolo() const {
    return _expr != DURMIENDO && _expr != ENAMORADO && _expr != MAREADO && _expr != GUINO &&
           _expr != KO && _expr != LLORANDO;
  }

  // Parpadeo asimétrico: cierra rápido, se queda un instante, abre más lento.
  float factorParpadeo(int ojo, uint32_t now) {
    if (!_parpadeando || !(_mascaraParpadeo & (1 << ojo))) return 1.0f;
    const uint32_t CIERRE = 60, PAUSA = 30, APERTURA = 130;
    uint32_t t = now - _inicioParpadeo;
    if (t < CIERRE) return 1.0f - (float)t / CIERRE;
    if (t < CIERRE + PAUSA) return 0.0f;
    if (t < CIERRE + PAUSA + APERTURA) {
      float p = (float)(t - CIERRE - PAUSA) / APERTURA;
      return 1.0f - (1.0f - p) * (1.0f - p);
    }
    if (ojo == 1 || !(_mascaraParpadeo & 2)) _parpadeando = false;
    return 1.0f;
  }

  void microsaltos(uint32_t now) {
    if (_esperaMicro.corre(now)) return;
    bool quieto = (_expr == DURMIENDO) || _manual.corre(now);
    _microX = quieto ? 0 : random(-15, 16) / 10.0f;
    _microY = quieto ? 0 : random(-10, 11) / 10.0f;
    _esperaMicro.empezar(now, random(400, 1300));
  }

  void miradaAleatoria(uint32_t now, float rx, float ry, uint32_t minMs, uint32_t maxMs) {
    if (_mirada.corre(now)) return;
    if (random(100) < 40) {
      _miraTgtX = 0; _miraTgtY = 0;
    } else {
      _miraTgtX = random(-100, 101) / 100.0f * rx;
      _miraTgtY = random(-100, 101) / 100.0f * ry;
    }
    _mirada.empezar(now, random(minMs, maxMs));
  }

  // Hacia dónde miran los ojos y efectos propios de cada expresión
  void comportamiento(uint32_t now) {
    float t = segundosAnimacion(now);
    uint32_t enExpr = now - _inicioExpr;
    _offX = _offY = 0;

    bool manual = _expr != DURMIENDO && _manual.corre(now);
    if (manual) {
      _miraTgtX = _manualX;
      _miraTgtY = _manualY;
    }

    switch (_expr) {
      case ESPERANDO:
        if (!manual && _aviso == AVISO_NINGUNO) {
          miradaAleatoria(now, RANGO_X * 0.9f, RANGO_Y, 1200, 4000);
        } else if (!manual && !_mirada.corre(now)) {
          // Con un aviso en la boca: la mayor parte del tiempo lo mira, con vistazos cortos
          if (random(100) < 65) {
            _miraTgtX = random(-6, 7);
            _miraTgtY = ABAJO_AVISO;
            _mirada.empezar(now, random(1500, 3200));
          } else {
            miradaAleatoria(now, RANGO_X * 0.6f, RANGO_Y * 0.5f, 700, 1400);
          }
        }
        {
          // Al mirar hacia abajo el párpado superior baja un poco (así se nota la dirección)
          float baja = constrain(_miraTgtY / ABAJO_AVISO, 0.0f, 1.0f);
          _tgt[0].parpadoSup = _tgt[1].parpadoSup = baja * 12.0f;
        }
        break;
      case PENSANDO:
        if (!manual) {
          if (!_mirada.corre(now)) {
            _ladoPensar = -_ladoPensar;
            _mirada.empezar(now, random(2000, 4500));
          }
          _miraTgtX = _ladoPensar * 20 + sinf(t * 3.0f) * 2.0f;
          _miraTgtY = -RANGO_Y - 1;
        }
        break;
      case DURMIENDO:
        _miraTgtX = 0;
        _miraTgtY = 6 + sinf(t * 1.2f) * 2.0f;  // respiración
        // Cabeceo: abre a medias de golpe, y vuelve a dormirse
        if (!_cabeceo.activo() && !_esperaCabeceo.corre(now)) {
          _cabeceo.empezar(now, 700);
          _apTgt[0] = _apTgt[1] = 0.45f;
          _vY -= 160;
        } else if (_cabeceo.vencio(now)) {
          _apTgt[0] = _apTgt[1] = 0.06f;
          _esperaCabeceo.empezar(now, random(6000, 11000));
        }
        break;
      case FELIZ:
        if (!manual) miradaAleatoria(now, 12, 2, 1500, 3500);
        if (!manual) _miraTgtY = -2 - fabsf(sinf(t * 5.0f)) * 3.0f;
        break;
      case TRISTE:
        if (!manual) { _miraTgtX = sinf(t * 0.5f) * 8.0f; _miraTgtY = _estilo == ESTILO_DIBUJO ? -RANGO_Y * 0.6f : 7; }
        break;
      case ENOJADO:
        if (!manual) miradaAleatoria(now, 10, 2, 800, 2000);
        if (enExpr < 450) _offX = sinf(enExpr * 0.09f) * 3.0f * (1.0f - enExpr / 450.0f);
        break;
      case SORPRENDIDO:
        if (!manual) { _miraTgtX = 0; _miraTgtY = -2; }
        if (enExpr > 500) _offX = sinf(t * 40.0f) * 0.5f;  // leve temblor
        break;
      case CONFUNDIDO:
        if (!manual) { _miraTgtX = sinf(t * 1.4f) * 14.0f; _miraTgtY = 0; }
        _tgt[0].dy = -3 + sinf(t * 1.1f) * 3.0f;  // "cabeza ladeada"
        _tgt[1].dy = 4 - sinf(t * 1.1f) * 3.0f;
        break;
      case CANSADO:
        if (!manual) { _miraTgtX = sinf(t * 0.3f) * 6.0f; _miraTgtY = _estilo == ESTILO_DIBUJO ? -RANGO_Y * 0.35f : 6; }
        break;
      case GUINO:
        if (!manual) { _miraTgtX = 8; _miraTgtY = -2; }
        break;
      case ENAMORADO:
        if (!manual) { _miraTgtX = sinf(t * 1.5f) * 6.0f; _miraTgtY = -2; }
        break;
      case MAREADO:
        _miraTgtX = sinf(t * 2.0f) * 6.0f;
        _miraTgtY = cosf(t * 2.0f) * 3.0f;
        break;
      case RISA:
        _miraTgtX = 0;
        _miraTgtY = -3 - fabsf(sinf(t * 12.0f)) * 4.0f;
        break;
      case EMOCIONADO:
        if (!manual) miradaAleatoria(now, 8, 2, 1200, 3000);
        break;
      case KO:
        _miraTgtX = 0; _miraTgtY = 0;
        break;
      case ABURRIDO:   // de vez en cuando mira de reojo
        if (!manual) { _miraTgtX = ((now / 5000) % 2) ? RANGO_X * 0.55f : -RANGO_X * 0.1f; _miraTgtY = RANGO_Y * 0.1f; }
        break;
      case CONCENTRADO:
        if (!manual) { _miraTgtX = sinf(t * 6.0f) * 1.0f; _miraTgtY = RANGO_Y * 0.15f; }
        break;
      case TIMIDO: {   // te mira un segundo y baja la vista hacia un lado
        bool mira = (enExpr % 4000) < 1000;
        if (!manual || !mira) { _miraTgtX = mira ? 0 : -RANGO_X * 0.7f; _miraTgtY = mira ? -1 : RANGO_Y * 0.7f; }
        break;
      }
      case ESCEPTICO:
        if (!manual) { _miraTgtX = -RANGO_X * 0.6f; _miraTgtY = 0; }
        break;
      case ASUSTADO:
        if (!manual) miradaAleatoria(now, RANGO_X * 0.3f, RANGO_Y * 0.1f, 300, 900);
        _offX = sinf(t * 60.0f) * 1.0f;
        break;
      case LLORANDO:
        _miraTgtX = 0; _miraTgtY = 0;
        _offY = sinf(t * 9.0f) * 0.8f;
        break;
      case PREOCUPADO:
        if (!manual) { _miraTgtX = sinf(t * 0.9f) * RANGO_X * 0.4f; _miraTgtY = RANGO_Y * 0.5f; }
        break;
      case FURIOSO:
        if (!manual) miradaAleatoria(now, RANGO_X * 0.5f, RANGO_Y * 0.2f, 500, 1200);
        _offX = sinf(t * 45.0f) * 1.5f;
        break;
      default:
        break;
    }
  }

  // ---- Dibujo ------------------------------------------------------------

  // baseX = centro horizontal del ojo en la pantalla; esc = escala (1 = tamaño normal)
  void dibujarOjo(Adafruit_SSD1306 &d, int ojo, uint32_t now, float baseX = ANCHO / 2, float esc = 1.0f) {
    const FormaOjo &s = _cur[ojo];
    bool esIzq = (ojo == 0);
    float t = segundosAnimacion(now);

    float parp = factorParpadeo(ojo, now);
    float apertura = _apCur[ojo] * parp;
    float cx = baseX + (_miraX + _offX) * esc;
    float cy = ALTO / 2 + (_miraY + _offY + s.dy + (1.0f - parp) * 2.0f) * esc;  // baja un poco al parpadear

    if (_expr == ENAMORADO) {
      float latido = potencia6(fabsf(sinf(t * 4.5f)));  // pulso corto, como un latido
      dibujarCorazon(d, cx, cy, (14.0f + latido * 2.5f) * esc);
      return;
    }
    if (_expr == MAREADO) {
      dibujarEspiral(d, cx, cy, t * 5.0f * (esIzq ? 1 : -1), esc);
      return;
    }

    // Perspectiva: el ojo del lado hacia donde mira se ve un poco más grande
    float lado = _miraX / RANGO_X;
    float persp = 1.0f + 0.12f * (esIzq ? -lado : lado);

    // Estirar y aplastar según la velocidad de la mirada
    float sx = min(fabsf(_vX) / 250.0f, 1.0f);
    float sy = min(fabsf(_vY) / 250.0f, 1.0f);
    float w = s.ancho * esc * persp * (1.0f + 0.18f * sx - 0.10f * sy);
    float h = s.alto * esc * persp * (1.0f + 0.18f * sy - 0.12f * sx) * apertura;
    if (h < 2) h = 2;

    int iw = (int)w;
    int ih = (int)h;
    int x0 = (int)(cx - w / 2);
    int y0 = (int)(cy - h / 2);

    int r = (int)(s.radio * esc);
    int rMax = min(iw, ih) / 2;
    if (r > rMax) r = rMax;
    if (r < 0) r = 0;
    d.fillRoundRect(x0, y0, iw, ih, r, SSD1306_WHITE);

#if OJOS_BRILLO
    // Reflejo: se mueve menos que el ojo, lo que da sensación de volumen
    if (apertura > 0.6f && ih > 20 * esc) {
      int bx = x0 + (int)(iw * 0.22f - _miraX * 0.15f * esc);
      int by = y0 + (int)(ih * 0.18f - _miraY * 0.15f * esc);
      d.fillRoundRect(bx, by, max(3, (int)(8 * esc)), max(2, (int)(6 * esc)), 2, SSD1306_BLACK);
    }
#endif

    // Párpado superior (con inclinación para enojo / tristeza)
    float sup = s.parpadoSup * apertura * esc;
    float inc = s.inclinacion * apertura * esc;
    float yInterno = max(0.0f, sup + inc);
    float yExterno = max(0.0f, sup - inc);
    if (yInterno > 0.5f || yExterno > 0.5f) {
      int yL = (int)(esIzq ? yExterno : yInterno);
      int yR = (int)(esIzq ? yInterno : yExterno);
      int xl = x0 - 1, xr = x0 + iw;
      int top = y0 - 1;
      d.fillTriangle(xl, top, xr, top, xl, y0 + yL, SSD1306_BLACK);
      d.fillTriangle(xr, top, xr, y0 + yR, xl, y0 + yL, SSD1306_BLACK);
    }

    // Párpado inferior en arco (ojos sonrientes ^ ^)
    float inf = s.parpadoInf * apertura * esc;
    if (inf > 0.5f) {
      int margen = (int)(4 * esc);
      int bw = iw + 2 * margen, bh = ih + (int)(20 * esc);
      int br = min(bw, bh) / 2;
      if (br > (int)(24 * esc)) br = (int)(24 * esc);
      d.fillRoundRect(x0 - margen, y0 + ih - (int)inf, bw, bh, br, SSD1306_BLACK);
    }
  }

  static void dibujarCorazon(Adafruit_SSD1306 &d, float cx, float cy, float r) {
    int ri = (int)r;
    int yc = (int)(cy - r / 3);
    d.fillCircle((int)(cx - r), yc, ri, SSD1306_WHITE);
    d.fillCircle((int)(cx + r), yc, ri, SSD1306_WHITE);
    int yt = (int)(cy - r / 3 + r * 0.35f);
    d.fillTriangle((int)(cx - 1.94f * r), yt, (int)(cx + 1.94f * r), yt,
                   (int)cx, (int)(cy + 1.7f * r), SSD1306_WHITE);
  }

  static void dibujarEspiral(Adafruit_SSD1306 &d, float cx, float cy, float giro, float esc = 1.0f) {
    const float PASO = 0.3f, VUELTAS = 4.0f * PI_F;
    const float K = 2.1f * esc;
    float px = cx, py = cy;
    for (float a = PASO; a <= VUELTAS; a += PASO) {
      float rr = a * K;
      float x = cx + rr * cosf(a + giro);
      float y = cy + rr * sinf(a + giro);
      d.drawLine((int)px, (int)py, (int)x, (int)y, SSD1306_WHITE);
      d.drawLine((int)px + 1, (int)py, (int)x + 1, (int)y, SSD1306_WHITE);  // trazo más grueso
      px = x; py = y;
    }
  }

  // ---- Estilo "dibujo" ---------------------------------------------------
  // Globo blanco (elipse), pupila negra con brillo, ceja gruesa, párpados y extras.
  // Diseño: docs/ojos-vista-previa (basado en las imágenes de docs/ojos-vista-previa/ref).

  static void elipse(Adafruit_SSD1306 &d, float cx, float cy, float rx, float ry, uint16_t col) {
    if (rx < 1 || ry < 1) return;
    for (int y = (int)ceilf(cy - ry); y <= (int)floorf(cy + ry); y++) {
      float k = (y - cy) / ry, hw = rx * sqrtf(max(0.0f, 1.0f - k * k));
      int xa = (int)lroundf(cx - hw), xb = (int)lroundf(cx + hw);
      if (xb >= xa) d.drawFastHLine(xa, y, xb - xa + 1, col);
    }
  }
  // Círculo relleno recortado a una elipse (brillos dentro del globo)
  static void circuloEn(Adafruit_SSD1306 &d, float x, float y, float r, uint16_t col,
                        float ex, float ey, float erx, float ery) {
    for (int yy = (int)ceilf(y - r); yy <= (int)floorf(y + r); yy++) {
      float k = (yy - y) / r, hw = r * sqrtf(max(0.0f, 1.0f - k * k));
      float ke = (yy - ey) / ery;
      if (ke <= -1 || ke >= 1) continue;
      float ehw = erx * sqrtf(1.0f - ke * ke);
      int xa = (int)lroundf(max(x - hw, ex - ehw)), xb = (int)lroundf(min(x + hw, ex + ehw));
      if (xb >= xa) d.drawFastHLine(xa, yy, xb - xa + 1, col);
    }
  }
  // Trazo grueso con puntas redondas (entre dos puntos)
  static void trazo(Adafruit_SSD1306 &d, float x0, float y0, float x1, float y1, float th, uint16_t col) {
    int r = max(0, (int)(th / 2 - 0.25f));
    float L = sqrtf((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0));
    int n = max(1, (int)(L / 1.2f));
    for (int k = 0; k <= n; k++) {
      float f = (float)k / n;
      int x = (int)lroundf(x0 + (x1 - x0) * f), y = (int)lroundf(y0 + (y1 - y0) * f);
      if (r == 0) d.drawPixel(x, y, col); else d.fillCircle(x, y, r, col);
    }
  }
  // Curva cuadrática gruesa: de (x0,y0) a (x1,y1) tirada hacia (cx,cy)
  static void curva(Adafruit_SSD1306 &d, float x0, float y0, float cx, float cy, float x1, float y1,
                    float th, uint16_t col) {
    float px = x0, py = y0;
    for (int k = 1; k <= 10; k++) {
      float f = k / 10.0f, g = 1 - f;
      float x = g * g * x0 + 2 * g * f * cx + f * f * x1, y = g * g * y0 + 2 * g * f * cy + f * f * y1;
      trazo(d, px, py, x, y, th, col);
      px = x; py = y;
    }
  }
  static void corazonDe(Adafruit_SSD1306 &d, float cx, float cy, float r, uint16_t col) {
    int ri = (int)r, yc = (int)(cy - r / 3);
    d.fillCircle((int)(cx - r), yc, ri, col);
    d.fillCircle((int)(cx + r), yc, ri, col);
    int yt = (int)(cy - r / 3 + r * 0.35f);
    d.fillTriangle((int)(cx - 1.94f * r), yt, (int)(cx + 1.94f * r), yt, (int)cx, (int)(cy + 1.7f * r), col);
  }
  static void destello(Adafruit_SSD1306 &d, int x, int y, int r, uint16_t col) {
    if (r < 1) return;
    d.drawFastHLine(x - r, y, 2 * r + 1, col);
    d.drawFastVLine(x, y - r, 2 * r + 1, col);
    d.fillRect(x - 1, y - 1, 3, 3, col);
  }
  static float rebote(float t, float f, float a) { return -fabsf(sinf(t * f)) * a; }

  void dibujarDibujo(Adafruit_SSD1306 &d, int ojo, uint32_t now) {
    const Dibujo &p = _dCur[ojo];
    const int s = (ojo == 0) ? 1 : -1;          // lado interno (hacia la nariz)
    const float t = segundosAnimacion(now);
    float gx = constrain(_miraX / RANGO_X, -1.2f, 1.2f), gy = constrain(_miraY / RANGO_Y, -1.2f, 1.2f);
    float w = p.w, h = p.h, px = constrain(gx, -1.0f, 1.0f), py = constrain(gy, -1.0f, 1.0f);
    float ox = gx * 5 + _offX, oy = gy * 3 + _offY, bAng = p.bAng, bDy = p.bDy;
    uint8_t forma = _dForma[ojo], extra = _dExtra[ojo];

    // Animaciones propias de cada expresión
    switch (_expr) {
      case FELIZ:      ox = gx * 2; oy = 2 + rebote(t, 4, 3); break;
      case RISA:       ox = 0; oy = 3 + rebote(t, 11, 4); break;
      case DURMIENDO:  ox = 0; oy = 4 + sinf(t * 1.3f) * 1.5f; break;
      case GUINO:      if (ojo == 1) { ox = 0; oy = 3; } break;
      case CONFUNDIDO: { float k = sinf(t * 1.1f) * 3; oy += (ojo == 0) ? -k : k; break; }
      case MAREADO: {
        float a = t * 3.2f * s;
        px = cosf(a) * 0.7f; py = sinf(a) * 0.7f; ox = _offX; oy = _offY;
        w += sinf(t * 2.2f + ojo) * 5; h += cosf(t * 2.6f + ojo) * 5;
        bAng += sinf(t * 2 + ojo * 2) * 5; bDy += cosf(t * 1.7f + ojo) * 2;
        break;
      }
      case EMOCIONADO: px *= 0.3f; py *= 0.3f; oy += rebote(t, 3, 2); break;
      case KO:         ox = 0; oy = 2; break;
      case LLORANDO:   ox = 0; oy += 2; break;
      case PREOCUPADO: oy += sinf(t * 1.5f); break;
      default: break;
    }
    // El párpado baja al parpadear
    float lid = max(p.lid, 1.0f - factorParpadeo(ojo, now));
    if (_expr == DURMIENDO && _cabeceo.activo()) forma = F_OJO, lid = 0.55f;   // cabeceo: abre a medias

    const float cx = 64 + ox, cy = 38 + oy;
    const uint16_t B = SSD1306_WHITE, N = SSD1306_BLACK;

    if (forma == F_OJO || forma == F_CORAZON) {
      elipse(d, cx, cy, w / 2, h / 2, B);
      float mx = max(0.0f, w / 2 - p.pr - 4), my = max(0.0f, h / 2 - p.pr - 4);
      float qx = cx + px * mx, qy = cy + py * my;
      if (forma == F_CORAZON) {
        float latido = potencia6(fabsf(sinf(t * 4.5f)));
        corazonDe(d, cx + px * mx * 0.5f, cy + py * my * 0.5f - 2, 6.0f * (1 + latido * 0.2f), N);
      } else {
        d.fillCircle((int)lroundf(qx), (int)lroundf(qy), (int)lroundf(p.pr), N);   // fuera del globo no se ve
        if (_dBrillo[ojo])
          circuloEn(d, qx - p.pr * 0.38f, qy - p.pr * 0.4f, max(2.0f, p.pr * 0.32f), B, cx, cy, w / 2, h / 2);
        if (_dBrillo[ojo] == 2) circuloEn(d, qx + p.pr * 0.4f, qy + p.pr * 0.35f, 1.6f, B, cx, cy, w / 2, h / 2);
        if (extra & X_DESTELLOS) {
          circuloEn(d, qx - 7, qy - 7, 4.5f, B, cx, cy, w / 2, h / 2);
          circuloEn(d, qx + 7, qy + 8, 2.2f, B, cx, cy, w / 2, h / 2);
          destello(d, (int)(qx + 7), (int)(qy - 5), (int)(3.5f + 2.5f * sinf(t * 7 + ojo * 2)), B);
          destello(d, (int)(qx - 6), (int)(qy + 7), (int)(2 + 1.5f * sinf(t * 5 + 1 + ojo)), B);
        }
      }
      if (p.low > 0.01f) elipse(d, cx, cy + h / 2 + h * 0.55f - p.low * h, w * 0.75f, h * 0.6f, N);
      // Párpado superior (con inclinación) y su borde blanco
      lid = min(1.0f, lid);
      if (lid > 0.02f) {
        float k = min(1.0f, lid * 4), yc = cy - h / 2 - 1 + lid * (h + 2);
        float yIn = yc + p.tilt * 12 * k, yOut = yc - p.tilt * 12 * k;
        int xa = (int)floorf(cx - w / 2 - 3), xb = (int)ceilf(cx + w / 2 + 3);
        for (int x = xa; x <= xb; x++) {
          float f = ((x - cx) * s + w / 2) / w;
          float y = yOut + (yIn - yOut) * f;
          int top = max(0, (int)(cy - h / 2 - 30));
          if (y > top) d.drawFastVLine(x, top, (int)y - top, N);
          float a = (x - cx) / (w / 2 + 1.5f), b2 = (y - cy) / (h / 2 + 1.5f);
          if (a * a + b2 * b2 <= 1.0f) d.drawFastVLine(x, (int)y - 1, 3, B);
        }
      }
    } else if (forma == F_FELIZ) {               // ∩ ojo cerrado sonriente
      curva(d, cx - w * 0.42f, cy + 6, cx, cy - 16, cx + w * 0.42f, cy + 6, 5.5f, B);
      if (extra & X_PESTANAS) {
        trazo(d, cx - s * w * 0.40f, cy + 5, cx - s * w * 0.52f, cy + 9, 3, B);
        trazo(d, cx - s * w * 0.32f, cy + 1, cx - s * w * 0.46f, cy + 2, 3, B);
      }
    } else if (forma == F_RISA) {                // > <
      trazo(d, cx - s * 14, cy - 9, cx + s * 10, cy, 5.5f, B);
      trazo(d, cx + s * 10, cy, cx - s * 14, cy + 9, 5.5f, B);
    } else if (forma == F_SUENO) {               // ‿ ojo cerrado con pestañas
      curva(d, cx - w * 0.42f, cy - 2, cx, cy + 14, cx + w * 0.42f, cy - 2, 4, B);
      static const float POS[3] = {0.15f, 0.40f, 0.62f};
      for (float f : POS) {
        float x = cx - s * w * f;
        trazo(d, x, cy + 3, x - s * 2, cy + 8, 2.5f, B);
      }
    } else if (forma == F_LLANTO) {              // apretados
      curva(d, cx - w * 0.38f, cy + 6, cx, cy - 6, cx + w * 0.38f, cy + 6, 5.5f, B);
    } else if (forma == F_CRUZ) {                // X X
      float a = sinf(t * 2 + ojo) * 0.18f, c = cosf(a) * 14, sn = sinf(a) * 14;
      trazo(d, cx - c + sn, cy - sn - c, cx + c - sn, cy + sn + c, 7, B);
      trazo(d, cx + c + sn, cy + sn - c, cx - c - sn, cy - sn + c, 7, B);
    }

    // Ceja
    {
      float half = 15;
      // que no se salga por arriba: la ceja baja lo justo para caber
      float by = max(cy - h / 2 - 9 + bDy, p.bTh / 2 + 1 + max(0.0f, p.bCur) + fabsf(bAng));
      curva(d, cx - s * half, by - bAng, cx, by - p.bCur, cx + s * half, by + bAng, p.bTh, B);
    }

    // Extras
    if (extra & X_SUSTO) {                       // líneas de susto que vibran
      float j = sinf(t * 40) * 1.2f, xo = cx - s * (w / 2 + 7) + j;
      curva(d, xo, cy - 8, xo - s * 3, cy, xo, cy + 8, 2, B);
      curva(d, xo - s * 5, cy - 5, xo - s * 7, cy, xo - s * 5, cy + 5, 2, B);
    }
    if (extra & X_RUBOR) {                       // ///
      for (int k = 0; k < 3; k++) {
        float x = cx - s * (w * 0.12f + k * 6), y = min(cy + h / 2 - 9, 54.0f);
        trazo(d, x, y, x - 3, y + 5, 2, B);
      }
    }
    if (extra & X_LAGRIMAS) {                    // gotas que caen
      for (int k = 0; k < 2; k++) {
        float ph = fmodf(t * 0.7f + k * 0.5f, 1.0f), x = cx - s * w * 0.36f, y = cy + 6 + ph * 18;
        d.fillCircle((int)x, (int)y, 3, B);
        d.fillTriangle((int)x - 3, (int)y, (int)x + 3, (int)y, (int)x, (int)y - 7, B);
      }
    }
    if (extra & X_ZZZ) {                         // Z que suben
      for (int k = 0; k < 3; k++) {
        float ph = fmodf(t * 0.45f + k / 3.0f, 1.0f);
        if (ph > 0.9f) continue;
        d.drawChar((int)(96 + ph * 18 + sinf(ph * 6) * 2), (int)(30 - ph * 28), 'Z', B, B, ph < 0.45f ? 1 : 2);
      }
    }
  }
};
