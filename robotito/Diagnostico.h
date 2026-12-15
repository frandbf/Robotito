// Diagnostico.h — Watchdog + registro de cuelgues (Arduino Nano 33 IoT / SAMD21)
//
// - Watchdog: si el loop() deja de avisar durante ~16 s, la placa se reinicia sola.
//   (16 s porque reconectar el WiFi puede bloquear ~10 s.)
// - A los 8 s sin aviso (alerta temprana) se guarda la dirección de código donde estaba
//   el procesador; también si ocurre un HardFault (error grave del procesador).
// - Todo eso, más el último "paso" del loop, la última dirección web atendida, el tiempo
//   encendido, la hora y la memoria mínima, vive en un bloque de RAM que no se borra al
//   reiniciar. Al arrancar se informa (Monitor Serie, /diag, la boca) y se agrega al
//   historial de reinicios (Historial.h, guardado en el módulo WiFi).
//
// ¿Dónde vive ese bloque? Tras cada reinicio corren antes otros dos programas: el
// cargador de arranque y el SNU (instala actualizaciones), que usan la RAM desde el
// comienzo hasta ~0x200023E0 y la pila desde arriba. Hasta la v2.3.2 el bloque estaba en
// 0x200004FC y el SNU lo pisaba en cada reinicio: por eso salía siempre "Me colgue en: ?".
// Ahora va fijo en DIR_DIAG, y _sbrk (abajo) impide que la memoria dinámica crezca hasta ahí.
//
// Por qué 0x20006800 (medido en el robot, 2026-12-15, #40): el arranque (cargador, SNU y el
// inicio) solo escribe arriba de 0x20007E30, también al instalar una actualización, y la pila
// de Robotito llegó a 0x20007560 (2,7 KB, recibiendo una actualización). Encima del bloque
// quedan 6 KB para la pila. Debajo, la memoria dinámica: en 0x20005800 le quedaban 208 B, y
// cada conexión pide 1.500 B al leerla (WiFiNINA no revisa si malloc falló: se colgaba).
//
// La misma zona sirve para el "doble reset": si se pulsa reset de nuevo mientras la
// ventana está abierta (primeros segundos tras encender), Robotito entra en modo configuración.
#pragma once

#include <Arduino.h>
#include <errno.h>

struct DatosDiag {
  uint32_t magia;
  uint32_t paso;          // último punto de control alcanzado
  uint32_t pc, lr;        // dirección de código al momento de la alerta o del HardFault
  uint32_t fallo;         // 0 = nada, 1 = alerta del watchdog, 2 = HardFault
  uint32_t reinicios;     // cuántas veces se reinició por cuelgue desde que se enchufó
  uint32_t ventanaReset;  // = VENTANA_ABIERTA durante los primeros segundos tras arrancar
  uint32_t motivo;        // reinicio a propósito (MotivoReinicio), 0 = ninguno
  uint32_t encendido;     // segundos encendido
  uint32_t epoch;         // hora (UTC) del último segundo, 0 = aún no se sabía
  uint32_t memMin;        // memoria libre mínima
  uint32_t lentoMs;       // paso más lento de esta sesión (ms) y cuál fue
  uint32_t lentoPaso;
  int32_t rssi;           // señal WiFi (dBm), 0 = sin dato
  uint32_t version;       // 0x00MMmmpp de la versión que corría
  char ruta[16];          // última dirección web atendida
  uint32_t magiaInv;      // = ~magia: el bloque está entero
};

static const uint32_t DIR_DIAG = 0x20006800UL;   // ver arriba
#define DIAG ((volatile DatosDiag *)DIR_DIAG)
static const uint32_t DIAG_MAGIA = 0x524F4203UL;
static const uint32_t VENTANA_ABIERTA = 0x56454E54UL;  // "VENT"

// Memoria dinámica (malloc) sin pasar de DIR_DIAG
extern "C" char __end__;
extern "C" void *_sbrk(ptrdiff_t incr) {
  static char *fin = &__end__;
  if (fin + incr > (char *)DIR_DIAG) { errno = ENOMEM; return (void *)-1; }
  char *antes = fin;
  fin += incr;
  return antes;
}

enum MotivoReinicio : uint32_t {
  M_NINGUNO = 0, M_ACTUALIZACION, M_PEDIDO, M_WIFI_NUEVO, M_FABRICA, M_SIN_MODULO, NUM_MOTIVOS
};
static const char *const NOMBRES_MOTIVO[NUM_MOTIVOS] = {
  "software", "actualizacion", "reinicio pedido", "WiFi nuevo", "fabrica", "modulo WiFi mudo"
};

// Puntos de control (se ven en /diag como número y nombre)
enum PasoDiag : uint32_t {
  P_ARRANQUE = 1, P_MOVIMIENTO, P_CLIMA, P_OJOS, P_SONAR, P_SONIDO, P_BOCA, P_CLIENTE,
  P_MDNS, P_WIFI, P_CLIMA_PEDIR, P_CLIMA_AHT, P_CLIMA_BMP, P_OJOS_ENVIAR, P_VISION,
  P_BUSES, P_SEGUNDO, P_CLIENTE_LEER, P_CLIENTE_RESPONDER, P_MQTT,
  NUM_PASOS
};
static const char *const NOMBRES_PASO[NUM_PASOS] = {
  "?", "arranque", "movimiento (IMU)", "clima", "ojos", "sonar cambios", "sonido", "boca",
  "cliente web", "mdns", "wifi", "clima: pedir AHT20", "clima: leer AHT20", "clima: leer BMP280",
  "ojos: enviar a pantallas", "vision (UDP)", "ojos: revisar buses", "tareas de cada segundo",
  "web: leer peticion", "web: responder", "alertas MQTT"
};
inline const char *nombrePaso(uint32_t p) { return p < NUM_PASOS ? NOMBRES_PASO[p] : "?"; }

// Mide cuánto tardó cada paso: el más lento queda anotado (sesión y último minuto)
static uint32_t diagDesde = 0, diagLentoMinMs = 0, diagLentoMinPaso = 0;
inline void diagPaso(PasoDiag p) {
  uint32_t t = millis(), d = t - diagDesde;
  if (d > diagLentoMinMs) { diagLentoMinMs = d; diagLentoMinPaso = DIAG->paso; }
  diagDesde = t;
  DIAG->paso = p;
}
inline void diagRuta(const char *r) {
  uint8_t i = 0;
  for (; r[i] && i < sizeof(DIAG->ruta) - 1; i++) DIAG->ruta[i] = r[i];
  DIAG->ruta[i] = 0;
}

extern "C" void diagGuardar(uint32_t *marco, uint32_t tipo) {
  DIAG->pc = marco[6];  // PC guardado por el procesador al entrar a la interrupción
  DIAG->lr = marco[5];
  DIAG->fallo = tipo;
}
extern "C" void diagAlertaC(uint32_t *marco) {
  diagGuardar(marco, 1);
  WDT->INTFLAG.reg = WDT_INTFLAG_EW;
}
extern "C" void diagHardFaultC(uint32_t *marco) {
  diagGuardar(marco, 2);
  DIAG->reinicios++;
  NVIC_SystemReset();
}

// Funciones "naked": pasan el puntero de pila (con el marco de la interrupción) a la función en C
extern "C" __attribute__((naked)) void WDT_Handler(void) {
  asm volatile("mrs r0, msp\n ldr r1, =diagAlertaC\n bx r1\n");
}
extern "C" __attribute__((naked)) void HardFault_Handler(void) {
  asm volatile("mrs r0, msp\n ldr r1, =diagHardFaultC\n bx r1\n");
}

// Lo que se sabe de la sesión anterior (copiado al arrancar)
struct SesionPrevia {
  bool valida = false;   // el bloque sobrevivió (si no: se cortó la luz o es el primer arranque)
  uint8_t causa = 0;     // PM->RCAUSE
  uint32_t paso = 0, pc = 0, lr = 0, fallo = 0, motivo = 0, encendido = 0, epoch = 0;
  uint32_t memMin = 0, lentoMs = 0, lentoPaso = 0, version = 0;
  int32_t rssi = 0;
  char ruta[16] = "";
};

class Diagnostico {
public:
  // Llamar al inicio de setup(): lee lo que pasó antes del reinicio
  void begin(const char *version) {
    _prev.causa = PM->RCAUSE.reg;
    _prev.valida = DIAG->magia == DIAG_MAGIA && DIAG->magiaInv == ~DIAG_MAGIA;
    if (!_prev.valida) {  // primer arranque tras enchufar: RAM con basura
      memset((void *)DIAG, 0, sizeof(DatosDiag));
      DIAG->magia = DIAG_MAGIA;
      DIAG->magiaInv = ~DIAG_MAGIA;
    }
    // Doble reset: el botón (reset externo) con la ventana todavía abierta
    _dobleReset = (_prev.causa & PM_RCAUSE_EXT) && DIAG->ventanaReset == VENTANA_ABIERTA;
    DIAG->ventanaReset = VENTANA_ABIERTA;
    _prev.paso = DIAG->paso;
    _prev.pc = DIAG->pc;
    _prev.lr = DIAG->lr;
    _prev.fallo = DIAG->fallo;
    _prev.motivo = DIAG->motivo;
    _prev.encendido = DIAG->encendido;
    _prev.epoch = DIAG->epoch;
    _prev.memMin = DIAG->memMin;
    _prev.lentoMs = DIAG->lentoMs;
    _prev.lentoPaso = DIAG->lentoPaso;
    _prev.rssi = DIAG->rssi;
    _prev.version = DIAG->version;
    for (uint8_t i = 0; i < sizeof(_prev.ruta); i++) _prev.ruta[i] = DIAG->ruta[i];
    _prev.ruta[sizeof(_prev.ruta) - 1] = 0;
    _porWatchdog = _prev.causa & PM_RCAUSE_WDT;
    if (_porWatchdog) DIAG->reinicios++;
    _reinicios = DIAG->reinicios;
    // Empieza la sesión nueva
    DIAG->fallo = 0;
    DIAG->pc = DIAG->lr = 0;
    DIAG->motivo = M_NINGUNO;
    DIAG->encendido = 0;
    DIAG->epoch = 0;
    DIAG->memMin = 0xFFFFFFFFUL;
    DIAG->lentoMs = DIAG->lentoPaso = 0;
    DIAG->rssi = 0;
    DIAG->ruta[0] = 0;
    DIAG->version = versionNum(version);
    DIAG->paso = P_ARRANQUE;
  }

  static uint32_t versionNum(const char *v) {
    uint32_t a = 0, b = 0, c = 0;
    sscanf(v, "%lu.%lu.%lu", &a, &b, &c);
    return (a << 16) | (b << 8) | c;
  }

  // Una vez por segundo: tiempo encendido, hora, memoria; cada minuto se renueva el
  // "más lento del último minuto"
  void tic(uint32_t epochAhora, int memLibre) {
    DIAG->encendido++;
    DIAG->epoch = epochAhora;
    if ((uint32_t)memLibre < DIAG->memMin) DIAG->memMin = memLibre;
    if (diagLentoMinMs > DIAG->lentoMs) { DIAG->lentoMs = diagLentoMinMs; DIAG->lentoPaso = diagLentoMinPaso; }
    if (DIAG->encendido % 60 == 0) {
      _lentoMinutoMs = diagLentoMinMs;
      _lentoMinutoPaso = diagLentoMinPaso;
      diagLentoMinMs = 0;
    }
  }
  void anotarRssi(int32_t r) { DIAG->rssi = r; }

  uint32_t encendido() const { return DIAG->encendido; }
  uint32_t memMin() const { return DIAG->memMin; }
  uint32_t lentoMs() const { return DIAG->lentoMs; }
  const char *lentoPaso() const { return nombrePaso(DIAG->lentoPaso); }
  uint32_t lentoMinutoMs() const { return max(_lentoMinutoMs, diagLentoMinMs); }
  const char *lentoMinutoPaso() const { return nombrePaso(diagLentoMinMs > _lentoMinutoMs ? diagLentoMinPaso : _lentoMinutoPaso); }
  const SesionPrevia &previa() const { return _prev; }

  // Activa el watchdog (al final de setup(), que puede tardar mucho conectando el WiFi)
  void activarWatchdog() {
    // Reloj del watchdog: oscilador interno de 32 kHz / 32 = 1024 Hz, en el generador 2
    GCLK->GENDIV.reg = GCLK_GENDIV_ID(2) | GCLK_GENDIV_DIV(4);  // 2^(4+1) = 32
    GCLK->GENCTRL.reg = GCLK_GENCTRL_ID(2) | GCLK_GENCTRL_GENEN |
                        GCLK_GENCTRL_SRC_OSCULP32K | GCLK_GENCTRL_DIVSEL;
    while (GCLK->STATUS.bit.SYNCBUSY) {}
    GCLK->CLKCTRL.reg = GCLK_CLKCTRL_ID_WDT | GCLK_CLKCTRL_CLKEN | GCLK_CLKCTRL_GEN_GCLK2;
    WDT->CTRL.reg = 0;
    while (WDT->STATUS.bit.SYNCBUSY) {}
    WDT->CONFIG.reg = WDT_CONFIG_PER_16K;        // 16384 / 1024 Hz = 16 s
    WDT->EWCTRL.reg = WDT_EWCTRL_EWOFFSET_8K;    // alerta temprana a los 8 s
    WDT->INTFLAG.reg = WDT_INTFLAG_EW;
    WDT->INTENSET.reg = WDT_INTENSET_EW;
    NVIC_SetPriority(WDT_IRQn, 0);
    NVIC_EnableIRQ(WDT_IRQn);
    WDT->CTRL.reg = WDT_CTRL_ENABLE;
    while (WDT->STATUS.bit.SYNCBUSY) {}
    _activo = true;
  }

  // El watchdog del SAMD21 sigue andando tras un reinicio por software (NVIC_SystemReset).
  // Antes de reiniciar para instalar una actualización hay que apagarlo: copiar el programa
  // nuevo toma más de 16 s y el watchdog cortaría la instalación a la mitad, una y otra vez.
  void desactivarWatchdog() {
    NVIC_DisableIRQ(WDT_IRQn);
    WDT->CTRL.reg = 0;
    while (WDT->STATUS.bit.SYNCBUSY) {}
    _activo = false;
  }

  // Reinicio limpio (sin watchdog): úsalo en vez de NVIC_SystemReset()
  void reiniciar(MotivoReinicio m) {
    DIAG->motivo = m;
    desactivarWatchdog();
    NVIC_SystemReset();
  }

  // Llamar en cada vuelta del loop(): "sigo vivo"
  void alimentar() {
    if (_activo && !WDT->STATUS.bit.SYNCBUSY) WDT->CLEAR.reg = WDT_CLEAR_CLEAR_KEY;
  }

  bool dobleReset() const { return _dobleReset; }
  void cerrarVentana() { DIAG->ventanaReset = 0; }

  // ¿El arranque anterior terminó en cuelgue?
  bool huboCuelgue() const { return _porWatchdog || _prev.fallo == 2; }
  uint32_t reinicios() const { return _reinicios; }
  const char *nombrePasoPrevio() const { return nombrePaso(_prev.paso); }

  // Causa del último reinicio, en palabras
  static const char *causaDe(uint8_t rcause, uint32_t fallo, uint32_t motivo) {
    if (fallo == 2) return "error grave";
    if (rcause & PM_RCAUSE_WDT) return "watchdog";
    if (rcause & PM_RCAUSE_SYST) return motivo < NUM_MOTIVOS ? NOMBRES_MOTIVO[motivo] : "software";
    if (rcause & PM_RCAUSE_EXT) return "boton reset";
    if (rcause & (PM_RCAUSE_BOD12 | PM_RCAUSE_BOD33)) return "bajo voltaje";
    if (rcause & PM_RCAUSE_POR) return "encendido";
    return "?";
  }
  const char *causa() const { return causaDe(_prev.causa, _prev.fallo, _prev.motivo); }

  // Mensaje para la boca (CP437: \xA0 á, \x82 é): "Me reinicié: me trabé en wifi"
  void mensajeCuelgue(char *b, size_t n) const {
    if (_prev.fallo == 2)
      snprintf(b, n, "Me reinici\x82: error grave en %s", nombrePasoPrevio());
    else if (_prev.paso == P_CLIENTE_RESPONDER && _prev.ruta[0])
      snprintf(b, n, "Me reinici\x82: me trab\x82 respondiendo %s", _prev.ruta);
    else
      snprintf(b, n, "Me reinici\x82: me trab\x82 en %s", nombrePasoPrevio());
  }

  void imprimir(Print &p) const {
    p.print(F("Ultimo reinicio: "));
    p.print(causa());
    if (huboCuelgue()) {
      p.print(F(" | cuelgue en: "));
      p.print(nombrePasoPrevio());
      p.print(F(" | ruta: "));
      p.print(_prev.ruta);
      p.print(F(" | pc=0x"));
      p.print(_prev.pc, HEX);
      p.print(F(" lr=0x"));
      p.print(_prev.lr, HEX);
    }
    p.print(F(" | encendido antes: "));
    p.print(_prev.encendido);
    p.print(F(" s | reinicios por cuelgue: "));
    p.println(_reinicios);
  }

  void imprimirJSON(Print &p) const {
    p.print(F("{\"causa\":\""));
    p.print(causa());
    p.print(F("\",\"cuelgue\":"));
    p.print(huboCuelgue() ? F("true") : F("false"));
    p.print(F(",\"datos_previos\":"));
    p.print(_prev.valida ? F("true") : F("false"));
    p.print(F(",\"paso\":\""));
    p.print(nombrePasoPrevio());
    p.print(F("\",\"ruta\":\""));
    p.print(_prev.ruta);
    p.print(F("\",\"pc\":\"0x"));
    p.print(_prev.pc, HEX);
    p.print(F("\",\"lr\":\"0x"));
    p.print(_prev.lr, HEX);
    p.print(F("\",\"encendido_antes_s\":"));
    p.print(_prev.encendido);
    p.print(F(",\"reinicios\":"));
    p.print(_reinicios);
    p.print(F(",\"paso_actual\":\""));
    p.print(nombrePaso(DIAG->paso));
    p.print(F("\",\"encendido_s\":"));
    p.print(DIAG->encendido);
    p.print(F(",\"memoria_min\":"));
    p.print(DIAG->memMin);
    p.print(F(",\"lento_ms\":"));
    p.print(DIAG->lentoMs);
    p.print(F(",\"lento_paso\":\""));
    p.print(nombrePaso(DIAG->lentoPaso));
    p.print(F("\"}"));
  }

private:
  SesionPrevia _prev;
  uint32_t _reinicios = 0, _lentoMinutoMs = 0, _lentoMinutoPaso = 0;
  bool _porWatchdog = false, _activo = false, _dobleReset = false;
};
