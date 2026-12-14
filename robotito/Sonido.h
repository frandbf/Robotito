// Sonido.h — "Voz" para el zumbador activo: un patrón rítmico por expresión
//
// Un zumbador activo solo puede encenderse o apagarse (tono fijo), así que cada
// expresión se distingue por su ritmo. Los patrones son duraciones en ms que
// alternan encendido, apagado, encendido... y terminan en 0. No bloquea el loop.
#pragma once

#include <Arduino.h>
#include "wiring_private.h"
#include "Ojos.h"

// Volumen: mientras suena, el pin se enciende/apaga ~23 mil veces por segundo
// (inaudible) con el timer TC5. A menor porcentaje encendido, menos volumen.
// Funciona en D2 (PB10 = TC5/WO[0]) del Nano 33 IoT.

// Pon en 1 si tu módulo suena cuando el pin está en LOW (suena sin parar al encender).
#ifndef BUZZER_ACTIVO_EN_BAJO
#define BUZZER_ACTIVO_EN_BAJO 0
#endif

static const uint16_t SND_ESPERANDO[]   = {30, 0};                                  // blip
static const uint16_t SND_PENSANDO[]    = {40, 310, 40, 310, 40, 0};                // bip... bip... bip (como los "...")
static const uint16_t SND_DURMIENDO[]   = {350, 450, 120, 0};                       // largo y lento
static const uint16_t SND_FELIZ[]       = {35, 35, 35, 35, 35, 35, 140, 0};         // trino + final largo
static const uint16_t SND_TRISTE[]      = {450, 200, 700, 0};                       // dos largos, cayendo
static const uint16_t SND_ENOJADO[]     = {110, 35, 110, 35, 110, 35, 320, 0};      // golpes secos
static const uint16_t SND_SORPRENDIDO[] = {25, 25, 220, 0};                         // ¡bi-iip!
static const uint16_t SND_CONFUNDIDO[]  = {70, 220, 35, 70, 35, 0};                 // irregular: ¿eh?
static const uint16_t SND_CANSADO[]     = {600, 0};                                 // bostezo largo
static const uint16_t SND_GUINO[]       = {25, 70, 110, 0};                         // bi-bip
static const uint16_t SND_ENAMORADO[]   = {55, 90, 55, 480, 55, 90, 55, 0};         // latido: pum-pum, pum-pum
static const uint16_t SND_MAREADO[]     = {25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 0};  // zumbido
static const uint16_t SND_RISA[]        = {45, 55, 45, 55, 45, 55, 45, 55, 45, 0};  // ja-ja-ja-ja-ja
static const uint16_t SND_EMOCIONADO[] = {30, 30, 30, 30, 30, 30, 30, 30, 200, 0};  // tirititi-tiiin
static const uint16_t SND_KO[]          = {500, 100, 250, 0};                       // buuu-bu
static const uint16_t SND_ABURRIDO[]    = {250, 300, 250, 0};                       // meh... meh
static const uint16_t SND_CONCENTRADO[] = {20, 0};                                  // tic
static const uint16_t SND_TIMIDO[]      = {30, 120, 30, 0};                         // bip... bip
static const uint16_t SND_ESCEPTICO[]   = {80, 150, 200, 0};                        // ¿mm-hmm?
static const uint16_t SND_ASUSTADO[]    = {20, 20, 20, 20, 20, 20, 300, 0};         // ¡ti-ti-ti-iiii!
static const uint16_t SND_LLORANDO[]    = {300, 150, 300, 150, 600, 0};             // buaa-buaa-buaaa
static const uint16_t SND_PREOCUPADO[]  = {200, 250, 350, 0};                       // uuh-uuuh
static const uint16_t SND_FURIOSO[]     = {90, 25, 90, 25, 90, 25, 90, 25, 400, 0}; // ¡ra-ta-ta-ta!
static const uint16_t SND_HOLA[]        = {35, 60, 35, 60, 90, 0};                  // al encender

// Avisos (índice = Aviso de Ojos.h; el 0 no suena)
static const uint16_t SND_AVISO_EMAIL[]   = {150, 110, 150, 0};                     // tuu-tuu
static const uint16_t SND_AVISO_SLACK[]   = {20, 45, 20, 45, 20, 160, 200, 0};      // tri-tri-tri... tuu
static const uint16_t SND_AVISO_MENSAJE[] = {40, 90, 40, 0};                        // bip-bip
static const uint16_t SND_AVISO_CAMPANA[] = {70, 50, 70, 50, 70, 0};                // din-din-din
static const uint16_t SND_AVISO_CLAUDE[]  = {25, 60, 25, 60, 260, 0};              // bi-bi-tuuu
static const uint16_t SND_ALERTA_INFO[]  = {60, 0};                                  // bip suave
static const uint16_t SND_ALERTA_EXITO[] = {30, 40, 30, 40, 140, 0};                  // ti-ti-tuuu
static const uint16_t SND_ALERTA_ADV[]   = {120, 90, 120, 90, 120, 0};                // tuu-tuu-tuu
static const uint16_t SND_ALERTA_ERROR[] = {320, 120, 320, 120, 320, 120, 650, 0};    // alarma larga
static const uint16_t SND_CHISTE[]       = {25, 35, 25, 35, 25, 35, 60, 90, 60, 90, 160, 0};  // tiri-tiri-ti... ta-ta-taan
static const uint16_t* const SONIDOS_AVISO[NUM_AVISOS] = {
  nullptr, SND_AVISO_EMAIL, SND_AVISO_SLACK, SND_AVISO_MENSAJE, SND_AVISO_CAMPANA, SND_AVISO_CLAUDE,
  SND_ALERTA_INFO, SND_ALERTA_EXITO, SND_ALERTA_ADV, SND_ALERTA_ERROR, SND_CHISTE
};

static const uint16_t* const SONIDOS_EXPRESION[NUM_EXPRESIONES] = {
  SND_ESPERANDO, SND_PENSANDO, SND_DURMIENDO, SND_FELIZ, SND_TRISTE, SND_ENOJADO,
  SND_SORPRENDIDO, SND_CONFUNDIDO, SND_CANSADO, SND_GUINO, SND_ENAMORADO, SND_MAREADO, SND_RISA,
  SND_EMOCIONADO, SND_KO, SND_ABURRIDO, SND_CONCENTRADO, SND_TIMIDO, SND_ESCEPTICO, SND_ASUSTADO,
  SND_LLORANDO, SND_PREOCUPADO, SND_FURIOSO
};

class Sonido {
public:
  void begin(uint8_t pin) {
    _pin = pin;
    configurarTimer();
    escribir(false);
  }

  // 0..100 (%). 100 = volumen máximo del zumbador.
  void setVolumen(uint8_t v) {
    _volumen = v > 100 ? 100 : v;
    if (_patron != nullptr && (_paso % 2 == 0)) escribir(true);
  }
  uint8_t volumen() const { return _volumen; }

  void reproducir(const uint16_t *patron) {
    if (!_activo || _silencio || patron == nullptr || patron[0] == 0) return;
    _patron = patron;
    _paso = 0;
    _inicio = millis();
    escribir(true);
  }

  void detener() {
    _patron = nullptr;
    escribir(false);
  }

  void setActivo(bool on) {
    _activo = on;
    if (!on) detener();
  }
  bool activo() const { return _activo; }
  // Silencio temporal (modo noche): no cambia la preferencia del usuario
  void setSilencio(bool s) {
    _silencio = s;
    if (s) detener();
  }
  bool silencio() const { return _silencio; }
  // true justo mientras el zumbador suena (la boca se abre al mismo ritmo)
  bool sonandoAhora() const { return _patron != nullptr && (_paso % 2 == 0); }

  // Llamar en cada loop()
  void actualizar() {
    if (_patron == nullptr) return;
    uint32_t now = millis();
    if (now - _inicio < _patron[_paso]) return;
    _inicio = now;
    _paso++;
    if (_patron[_paso] == 0) { detener(); return; }
    escribir(_paso % 2 == 0);  // pasos pares suenan, impares son silencio
  }

private:
  uint8_t _pin = 2;
  bool _activo = true;
  bool _silencio = false;
  uint8_t _volumen = 30;
  const uint16_t *_patron = nullptr;
  uint8_t _paso = 0;
  uint32_t _inicio = 0;

  void configurarTimer() {
    // Reloj de 48 MHz para TC4/TC5, TC5 en modo 8 bits, PWM normal, divisor 8:
    // 48 MHz / 8 / 256 ≈ 23,4 kHz
    GCLK->CLKCTRL.reg = GCLK_CLKCTRL_CLKEN | GCLK_CLKCTRL_GEN_GCLK0 | GCLK_CLKCTRL_ID(GCM_TC4_TC5);
    while (GCLK->STATUS.bit.SYNCBUSY) {}
    TC5->COUNT8.CTRLA.bit.ENABLE = 0;
    while (TC5->COUNT8.STATUS.bit.SYNCBUSY) {}
    TC5->COUNT8.CTRLA.reg = TC_CTRLA_MODE_COUNT8 | TC_CTRLA_WAVEGEN_NPWM | TC_CTRLA_PRESCALER_DIV8;
    while (TC5->COUNT8.STATUS.bit.SYNCBUSY) {}
    TC5->COUNT8.PER.reg = 255;
    TC5->COUNT8.CC[0].reg = 0;
    while (TC5->COUNT8.STATUS.bit.SYNCBUSY) {}
    TC5->COUNT8.CTRLA.bit.ENABLE = 1;
    while (TC5->COUNT8.STATUS.bit.SYNCBUSY) {}
  }

  void escribir(bool sonar) {
    bool alto = BUZZER_ACTIVO_EN_BAJO ? !sonar : sonar;
    if (!sonar || _volumen >= 100) {
      // Nivel fijo: apagado, o volumen máximo
      pinMode(_pin, OUTPUT);
      digitalWrite(_pin, alto ? HIGH : LOW);
      return;
    }
    uint8_t duty = (uint8_t)((uint16_t)_volumen * 255 / 100);
    if (BUZZER_ACTIVO_EN_BAJO) duty = 255 - duty;
    TC5->COUNT8.CC[0].reg = duty;
    while (TC5->COUNT8.STATUS.bit.SYNCBUSY) {}
    pinPeripheral(_pin, PIO_TIMER);  // el pin pasa a ser la salida del timer
  }
};
