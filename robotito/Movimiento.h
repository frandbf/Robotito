// Movimiento.h — Lectura del acelerómetro/giroscopio LSM6DS3 que trae el Nano 33 IoT
//
// Detecta sacudidas, inclinación (relativa a la posición al encender) y quietud.
// El sensor está en el bus I2C principal (A4/A5), dirección 0x6A.
#pragma once

#include <Arduino.h>
#include <Wire.h>

// Qué eje del sensor mueve la mirada y con qué signo depende de cómo esté montada la
// placa. Se ajusta con el asistente de la página (Ajustes → Calibrar movimiento), que
// pide inclinar a Robotito hacia la derecha y hacia adelante, y lo guarda.

class Movimiento {
public:
  // La placa debe estar quieta al llamar a begin(): ahí se toma la posición de referencia.
  bool begin(TwoWire &bus, uint8_t dir = 0x6A) {
    _bus = &bus;
    _dir = dir;
    uint8_t id = leer(0x0F);  // WHO_AM_I
    if (id != 0x69 && id != 0x6A) return false;
    escribir(0x10, 0x40);  // CTRL1_XL: acelerómetro 104 Hz, ±2 g
    escribir(0x11, 0x4C);  // CTRL2_G: giroscopio 104 Hz, ±2000 °/s
    delay(60);
    calibrar();
    _ok = true;
    return true;
  }

  // Toma la posición actual como "derecha" y mide el error del giroscopio.
  void calibrar() {
    float sa[3] = {0, 0, 0}, sg[3] = {0, 0, 0};
    for (int i = 0; i < 3; i++) _bias[i] = 0;
    const int N = 40;
    for (int n = 0; n < N; n++) {
      leerTodo();
      for (int i = 0; i < 3; i++) { sa[i] += _a[i]; sg[i] += _g[i]; }
      delay(10);
    }
    for (int i = 0; i < 3; i++) {
      _g0[i] = _gF[i] = sa[i] / N;
      _bias[i] = sg[i] / N;
    }
    _ultimoMov = millis();
  }

  void actualizar() {
    if (!_ok) return;
    uint32_t now = millis();
    if (now - _ultima < 20) return;  // 50 lecturas por segundo
    _ultima = now;
    leerTodo();

    float mag = sqrtf(_a[0] * _a[0] + _a[1] * _a[1] + _a[2] * _a[2]);
    float dev = fabsf(mag - 1.0f);                // cuánto se aleja de "solo gravedad"
    float giro = sqrtf(_g[0] * _g[0] + _g[1] * _g[1] + _g[2] * _g[2]);
    for (int i = 0; i < 3; i++) _gF[i] += (_a[i] - _gF[i]) * 0.15f;  // gravedad suavizada

    if (giro > 12.0f || dev > 0.06f) _ultimoMov = now;

    // Caída libre: casi sin gravedad varias lecturas seguidas (lo botaron o se cayó)
    if (mag < 0.35f) { if (++_sinPeso >= 3 && now - _ultimaCaida > 3000) { _caida = true; _ultimaCaida = now; } }
    else _sinPeso = 0;
    // Golpe: un salto brusco de una sola lectura, sin venir sacudiéndose (un manotazo a la mesa)
    if (dev > 0.9f && _energia < 1.0f && now - _ultimoGolpe > 2000 && now - _ultimaCaida > 2000) {
      _golpe = true;
      _ultimoGolpe = now;
    }

    _energia = _energia * 0.92f + dev;
    if (_energia > 3.0f && now - _ultimaSacudida > 4000) {
      _sacudida = true;
      _ultimaSacudida = now;
      _energia = 0;
    }
  }

  bool ok() const { return _ok; }

  // true una sola vez por cada sacudida detectada
  bool sacudida() {
    bool s = _sacudida;
    _sacudida = false;
    return s;
  }

  // true una sola vez por cada caída libre / golpe detectado
  bool caida() { bool c = _caida; _caida = false; return c; }
  bool golpe() { bool g = _golpe; _golpe = false; return g; }

  // Inclinación respecto a la posición inicial, en g (≈ seno del ángulo).
  // inclX > 0: inclinado hacia la derecha de quien lo mira · inclY > 0: hacia adelante
  float inclX() const { return (_gF[_ejeX] - _g0[_ejeX]) * _signoX; }
  float inclY() const { return (_gF[_ejeY] - _g0[_ejeY]) * _signoY; }

  void setEjes(int8_t ejeX, int8_t signoX, int8_t ejeY, int8_t signoY) {
    _ejeX = constrain(ejeX, 0, 2); _signoX = signoX < 0 ? -1 : 1;
    _ejeY = constrain(ejeY, 0, 2); _signoY = signoY < 0 ? -1 : 1;
  }
  int8_t ejeX() const { return _ejeX; }
  int8_t signoX() const { return _signoX; }
  int8_t ejeY() const { return _ejeY; }
  int8_t signoY() const { return _signoY; }

  // Asistente: con Robotito inclinado (>15°) hacia la derecha (paso X) o hacia adelante
  // (paso Y), busca qué eje cambió más y con qué signo. Devuelve false si casi no se movió.
  bool detectarEje(bool pasoX) {
    int mejor = 0;
    float d[3];
    for (int i = 0; i < 3; i++) d[i] = _gF[i] - _g0[i];
    if (!pasoX) d[_ejeX] = 0;  // hacia adelante: no confundirlo con el eje de la derecha
    for (int i = 1; i < 3; i++) if (fabsf(d[i]) > fabsf(d[mejor])) mejor = i;
    if (fabsf(d[mejor]) < 0.25f) return false;
    int8_t signo = d[mejor] > 0 ? 1 : -1;
    if (pasoX) { _ejeX = mejor; _signoX = signo; }
    else { _ejeY = mejor; _signoY = signo; }
    return true;
  }

  uint32_t msQuieto() const { return millis() - _ultimoMov; }
  const float *acel() const { return _a; }
  const float *giro() const { return _g; }

private:
  TwoWire *_bus = nullptr;
  uint8_t _dir = 0x6A;
  bool _ok = false;
  float _a[3] = {0, 0, 0};    // aceleración en g
  float _g[3] = {0, 0, 0};    // giro en °/s (sin el error de reposo)
  float _bias[3] = {0, 0, 0};
  float _g0[3] = {0, 0, 1};   // gravedad de referencia
  float _gF[3] = {0, 0, 1};   // gravedad suavizada
  float _energia = 0;
  int8_t _ejeX = 1, _signoX = 1, _ejeY = 0, _signoY = 1;
  bool _sacudida = false, _caida = false, _golpe = false;
  uint8_t _sinPeso = 0;
  uint32_t _ultimaCaida = 0, _ultimoGolpe = 0;
  uint32_t _ultima = 0, _ultimoMov = 0, _ultimaSacudida = 0;

  uint8_t leer(uint8_t reg) {
    _bus->beginTransmission(_dir);
    _bus->write(reg);
    if (_bus->endTransmission(false) != 0) return 0;
    if (_bus->requestFrom(_dir, (uint8_t)1) != 1) return 0;
    return _bus->read();
  }

  void escribir(uint8_t reg, uint8_t valor) {
    _bus->beginTransmission(_dir);
    _bus->write(reg);
    _bus->write(valor);
    _bus->endTransmission();
  }

  // Lee giroscopio (0x22..0x27) y acelerómetro (0x28..0x2D) de una vez
  void leerTodo() {
    _bus->beginTransmission(_dir);
    _bus->write(0x22);
    if (_bus->endTransmission(false) != 0) return;
    if (_bus->requestFrom(_dir, (uint8_t)12) != 12) return;
    int16_t v[6];
    for (int i = 0; i < 6; i++) {
      uint8_t lo = _bus->read();
      uint8_t hi = _bus->read();
      v[i] = (int16_t)((hi << 8) | lo);
    }
    for (int i = 0; i < 3; i++) {
      _g[i] = v[i] * 0.070f - _bias[i];   // 70 m°/s por unidad a ±2000 °/s
      _a[i] = v[i + 3] * 0.000061f;       // 0,061 mg por unidad a ±2 g
    }
  }
};
