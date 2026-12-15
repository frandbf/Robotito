// BusI2C.h — Que un bus I2C trabado no congele a Robotito (Arduino Nano 33 IoT / SAMD21)
//
// Lo que pasaba: un ruido en el bus (1 MHz + protoboard) deja a la pantalla o al SAMD21
// en un estado raro. La librería Wire del núcleo SAMD tiene un "while" sin salida
// (SERCOM.cpp, startTransmissionWIRE) y el programa quedaba esperando para siempre ahí
// → el watchdog reiniciaba la placa, pero la pantalla seguía trabada sosteniendo SDA
// en bajo → al arrancar el bus se daba por "bloqueado" y ese ojo quedaba congelado.
//
// Tres defensas:
//   1) liberarBusI2C(): 9 pulsos de reloj + STOP. Una pantalla a medio byte suelta SDA.
//   2) tiempoLimiteI2C(): si alguien sostiene SCL en bajo más de ~25 ms, el SAMD21 aborta.
//   3) Vigía: cada uso de un bus va dentro de conVigia(); si a los 60 ms la operación no
//      terminó, la interrupción de 1 ms (SysTick) fuerza el bus a "libre" y el "while"
//      sin salida puede continuar. Después, el .ino reinicia ese bus y su pantalla.
//   4) WireSeguro (v2.3.4): las escrituras (pantallas, y la primera mitad de cada lectura de
//      los sensores) ya no pasan por ese "while": se hacen aquí, con tiempo límite.
//      El 06-12-2026 el historial mostró un cuelgue en startTransmissionWIRE esperando la
//      bandera MB, que nunca llega; el vigía (3) no la levanta, así que no bastaba.
#pragma once

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_SSD1306.h>

inline bool lineasI2CLibres(uint8_t sda, uint8_t scl) {
  pinMode(sda, INPUT_PULLUP);
  pinMode(scl, INPUT_PULLUP);
  delayMicroseconds(50);
  return digitalRead(sda) == HIGH && digitalRead(scl) == HIGH;
}

// Las líneas I2C solo se tiran a bajo (nunca se fuerzan en alto): "OUTPUT LOW" o "suelta".
inline void bajarLinea(uint8_t pin) { digitalWrite(pin, LOW); pinMode(pin, OUTPUT); digitalWrite(pin, LOW); }
inline void soltarLinea(uint8_t pin) { pinMode(pin, INPUT_PULLUP); }

inline void liberarBusI2C(uint8_t sda, uint8_t scl) {
  soltarLinea(sda);
  soltarLinea(scl);
  delayMicroseconds(10);
  for (int i = 0; i < 9 && digitalRead(sda) == LOW; i++) {
    bajarLinea(scl);  delayMicroseconds(5);
    soltarLinea(scl); delayMicroseconds(5);
  }
  // STOP: SDA sube mientras SCL está en alto
  bajarLinea(sda);  delayMicroseconds(5);
  soltarLinea(sda); delayMicroseconds(5);
}

// begin() y setClock() la borran: los dos reinician el SERCOM (TwoWire::setClock llama a
// initMasterWIRE), y Adafruit_SSD1306 llama a setClock en cada display(). Por eso WireSeguro la
// vuelve a poner después de cada uno (#5).
inline void tiempoLimiteI2C(Sercom *s) {
  SercomI2cm &m = s->I2CM;
  m.CTRLA.bit.ENABLE = 0;
  while (m.SYNCBUSY.bit.ENABLE) {}
  m.CTRLA.bit.LOWTOUTEN = 1;
  m.CTRLA.bit.ENABLE = 1;
  while (m.SYNCBUSY.bit.ENABLE) {}
  m.STATUS.bit.BUSSTATE = 1;  // libre
  while (m.SYNCBUSY.bit.SYSOP) {}
}

// ---- Vigía ------------------------------------------------------------------
static const uint32_t VIGIA_MS = 60;
volatile Sercom *vigiaSercom = nullptr;
volatile uint32_t vigiaDesde = 0;
volatile bool vigiaRescato = false;   // se activa si hubo que rescatar (lo limpia el .ino)
volatile uint16_t rescatesI2C = 0;    // total desde que encendió

inline void vigilarI2C(Sercom *s) {
  vigiaDesde = millis();
  vigiaSercom = s;
}
inline void finVigilarI2C() { vigiaSercom = nullptr; }

// Corre op() con el vigía sobre el bus s. Devuelve true si el vigía tuvo que rescatarlo.
template <typename Op> bool conVigia(Sercom *s, Op op) {
  vigiaRescato = false;
  vigilarI2C(s);
  op();
  finVigilarI2C();
  return vigiaRescato;
}

// El núcleo SAMD llama a esta función cada 1 ms desde la interrupción SysTick.
extern "C" int sysTickHook(void) {
  Sercom *s = (Sercom *)vigiaSercom;
  if (s && millis() - vigiaDesde > VIGIA_MS) {
    SercomI2cm &m = s->I2CM;
    if (m.STATUS.bit.BUSSTATE != 2) {   // no somos dueños del bus: se fuerza a "libre"
      m.STATUS.bit.BUSSTATE = 1;
    } else {                            // somos dueños pero no avanza: STOP
      m.CTRLB.bit.CMD = 3;
    }
    vigiaDesde = millis();
    vigiaRescato = true;
    rescatesI2C++;
  }
  return 0;  // 0 = el SysTick sigue normal (millis() avanza)
}

// ---- WireSeguro: TwoWire con escrituras que no se quedan esperando para siempre --------
// Adafruit_SSD1306, el IMU y el clima usan beginTransmission / write / endTransmission
// a través de un TwoWire*; como son virtuales, estas versiones las reemplazan.
// requestFrom (lecturas) sigue siendo el del núcleo, protegido por el vigía.
class WireSeguro : public TwoWire {
public:
  WireSeguro(SERCOM *s, Sercom *hw, uint8_t sda, uint8_t scl) : TwoWire(s, sda, scl), _hw(hw) {}

  void begin() override { TwoWire::begin(); tiempoLimiteI2C(_hw); }
  void setClock(uint32_t hz) override { TwoWire::setClock(hz); tiempoLimiteI2C(_hw); }

  void beginTransmission(uint8_t dir) override {
    _dir = dir;
    _n = 0;
  }
  size_t write(uint8_t b) override {
    if (_n >= sizeof(_buf)) return 0;
    _buf[_n++] = b;
    return 1;
  }
  size_t write(const uint8_t *d, size_t n) override {
    size_t k = 0;
    while (k < n && write(d[k])) k++;
    return k;
  }
  using Print::write;

  uint8_t endTransmission(bool stop) override {
    SercomI2cm &m = _hw->I2CM;
    uint8_t est = m.STATUS.bit.BUSSTATE;   // 0 desconocido, 1 libre, 2 nuestro, 3 ocupado
    if (est == 0 || est == 3) {
      if (!esperar([&] { return m.STATUS.bit.BUSSTATE == 1 || m.STATUS.bit.BUSSTATE == 2; }, 2000))
        return fallo(4);   // nadie suelta el bus: que lo repare el .ino
    }
    m.ADDR.bit.ADDR = (uint16_t)_dir << 1;
    if (!esperarSync() || !esperar([&] { return m.INTFLAG.bit.MB; }, 3000)) return fallo(5);
    if (m.STATUS.bit.ARBLOST || m.STATUS.bit.BUSERR) return fallo(4);
    if (m.STATUS.bit.RXNACK) { parar(); return 2; }   // nadie con esa dirección
    for (uint16_t i = 0; i < _n; i++) {
      m.DATA.bit.DATA = _buf[i];
      if (!esperarSync() || !esperar([&] { return m.INTFLAG.bit.MB || m.STATUS.bit.BUSERR; }, 3000)) return fallo(5);
      if (m.STATUS.bit.BUSERR) return fallo(4);
      if (m.STATUS.bit.RXNACK) { parar(); return 3; }
    }
    if (stop) parar();
    return 0;
  }
  uint8_t endTransmission() override { return endTransmission(true); }

  uint16_t tiempos() const { return _tiempos; }   // veces que se cortó por tiempo límite

private:
  Sercom *_hw;
  uint8_t _dir = 0;
  uint8_t _buf[260];
  uint16_t _n = 0;
  uint16_t _tiempos = 0;

  template <typename F> static bool esperar(F listo, uint32_t us) {
    uint32_t t0 = micros();
    while (!listo()) if (micros() - t0 > us) return false;
    return true;
  }
  bool esperarSync() { return esperar([&] { return !_hw->I2CM.SYNCBUSY.bit.SYSOP; }, 1000); }
  void parar() {
    _hw->I2CM.CTRLB.bit.CMD = 3;  // STOP
    esperarSync();
  }
  // Algo salió mal: STOP, y se avisa como si el vigía hubiera rescatado (el .ino repara el bus)
  uint8_t fallo(uint8_t codigo) {
    parar();
    _hw->I2CM.STATUS.bit.BUSSTATE = 1;
    esperarSync();
    _tiempos++;
    vigiaRescato = true;
    rescatesI2C++;
    return codigo;
  }
};

// Pantalla de un ojo: como la de Adafruit, pero con la velocidad I2C ajustable en marcha
class PantallaOjo : public Adafruit_SSD1306 {
public:
  PantallaOjo(TwoWire *bus, uint32_t hz, uint32_t hzDespues)
    : Adafruit_SSD1306(128, 64, bus, -1, hz, hzDespues) {}
  void setVelocidad(uint32_t hz) { wireClk = hz; }
  uint32_t velocidad() const { return wireClk; }
};

// ---- Un bus por ojo (la lógica de revisar y reparar está en el .ino) ----------
struct BusOjo {
  const char *nombre;
  TwoWire &bus;
  Sercom *hw;
  uint8_t sda, scl;
  bool muxAlt;            // D6/D5 necesitan el modo SERCOM "alternativo"
  uint32_t hzReposo;      // velocidad tras iniciar (0 = la de siempre)
  PantallaOjo &pantalla;
  uint8_t dir;
  int16_t contraste = -1;  // último contraste enviado (-1 = reenviar)
  bool ok = false;        // bus usable y pantalla respondiendo
  bool iniciado = false;
  uint8_t fallos = 0;
  uint16_t reparaciones = 0;
  uint32_t ultimaRevision = 0;

  BusOjo(const char *n, TwoWire &b, Sercom *s, uint8_t pSda, uint8_t pScl, bool alt, uint32_t hz,
         PantallaOjo &p, uint8_t d)
    : nombre(n), bus(b), hw(s), sda(pSda), scl(pScl), muxAlt(alt), hzReposo(hz), pantalla(p), dir(d) {}
};
