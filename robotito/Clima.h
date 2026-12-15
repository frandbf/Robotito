// Clima.h — Sensor de clima AHT20 + BMP280 (módulo morado, bus I2C principal A4/A5)
//
// Cableado (¡ojo, el orden de los pines no es el de siempre!):
//   VDD -> 3V3 (sin regulador: nunca 5 V) · SDA -> A4 · GND -> GND · SCL -> A5
//
//   AHT20  (0x38):        temperatura y humedad
//   BMP280 (0x77 o 0x76): temperatura y presión
//   Calculados: altitud, punto de rocío, sensación térmica y tendencia de la presión
//
// El AHT20 tarda ~80 ms en medir. En vez de esperar (los ojos se trabarían), se le pide
// la medición y se pasa a buscar el resultado en una vuelta posterior del loop().
#pragma once

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_BMP280.h>
#include "Diagnostico.h"
#include "Plazo.h"

#ifndef CLIMA_MS_ENTRE_LECTURAS
#define CLIMA_MS_ENTRE_LECTURAS 2000
#endif
#ifndef CLIMA_AJUSTE_TEMP
#define CLIMA_AJUSTE_TEMP 0.0f   // corrige si el módulo se calienta dentro del robot (ej. -1.5)
#endif

class Clima {
public:
  explicit Clima(TwoWire &bus) : _bmp(&bus) {}
public:
  bool begin(TwoWire &bus) {
    _bus = &bus;
    _ahtOk = iniciarAHT();
    _bmpOk = _bmp.begin(0x77) || _bmp.begin(0x76);
    if (_bmpOk) {
      _bmp.setSampling(Adafruit_BMP280::MODE_NORMAL,   // mide solo, sin pedírselo
                       Adafruit_BMP280::SAMPLING_X2,
                       Adafruit_BMP280::SAMPLING_X16,
                       Adafruit_BMP280::FILTER_X16,
                       Adafruit_BMP280::STANDBY_MS_500);
    }
    _proxima.apagar();  // la primera lectura, al tiro
    return _ahtOk || _bmpOk;
  }

  // Llamar en cada loop(): no bloquea
  void actualizar() {
    if (!_ahtOk && !_bmpOk) return;
    uint32_t now = millis();
    if (!_esperandoAHT) {
      if (_proxima.corre(now)) return;
      _proxima.empezar(now, CLIMA_MS_ENTRE_LECTURAS);
      if (_ahtOk) {
        diagPaso(P_CLIMA_PEDIR);
        static const uint8_t medir[] = {0xAC, 0x33, 0x00};
        escribir(medir, 3);
        _esperandoAHT = true;
        _pedido = now;
      } else {
        leerBMP();
      }
      return;
    }
    if (now - _pedido < 85) return;
    _esperandoAHT = false;
    diagPaso(P_CLIMA_AHT);
    leerAHT();
    diagPaso(P_CLIMA_BMP);
    leerBMP();
  }

  bool ok() const { return _hayDatos; }
  bool ahtOk() const { return _ahtOk; }
  bool bmpOk() const { return _bmpOk; }
  bool hayHumedad() const { return _hayHum; }
  bool hayPresion() const { return _hayPres; }

  // Temperatura: la del AHT20 (±0,3 °C); si no está, la del BMP280 (±1 °C)
  float temperatura() const { return (_hayHum ? _tAHT : _tBMP) + _ajuste; }
  float tempAHT() const { return _tAHT + _ajuste; }
  float tempBMP() const { return _tBMP + _ajuste; }
  float humedad() const { return _hum; }
  // Corrección de la temperatura (Ajustes → Reacciones): si el sensor mide de más dentro del robot
  void setAjuste(float grados) { _ajuste = constrain(grados, -10.0f, 10.0f); }
  float ajuste() const { return _ajuste; }
  float presion() const { return _pres; }  // hPa

  // Altitud: calcularla desde la presión da errores de cientos de metros (depende del
  // clima del día), así que solo se informa si el usuario dijo a qué altura está.
  // Con ella se calcula la presión a nivel del mar, la que dan los pronósticos.
  bool altitudConocida() const { return !isnan(_altitud); }
  float altitud() const { return _altitud; }
  void setAltitudConocida(float m) { _altitud = (m > -500 && m < 9000) ? m : NAN; }
  float presionMar() const {
    return altitudConocida() ? _pres / powf(1.0f - _altitud / 44330.0f, 5.255f) : NAN;
  }

  // Punto de rocío (fórmula de Magnus)
  float puntoRocio() const {
    const float a = 17.62f, b = 243.12f;
    float t = temperatura();
    float g = logf(max(_hum, 1.0f) / 100.0f) + a * t / (b + t);
    return b * g / (a - g);
  }

  // Sensación térmica por calor y humedad (índice de calor de la NOAA)
  float sensacion() const {
    float t = temperatura();
    if (!_hayHum || t < 26.0f) return t;  // con poco calor la humedad casi no influye
    float f = t * 1.8f + 32, h = _hum;
    float hi = -42.379f + 2.04901523f * f + 10.14333127f * h - 0.22475541f * f * h
               - 0.00683783f * f * f - 0.05481717f * h * h + 0.00122874f * f * f * h
               + 0.00085282f * f * h * h - 0.00000199f * f * f * h * h;
    return max(t, (hi - 32) / 1.8f);
  }

  // Cuánto cambió la presión en las últimas 3 h (o menos, si lleva menos tiempo encendido).
  // Baja más de 1 hPa: probablemente se viene mal tiempo. Sube: mejora.
  bool hayTendencia() const { return _nHist >= 2; }
  float tendencia() const {
    if (_nHist < 2) return 0;
    int viejo = (_iHist - _nHist + HIST) % HIST;
    return _hist[(_iHist - 1 + HIST) % HIST] - _hist[viejo];
  }
  uint16_t minutosTendencia() const { return _nHist < 2 ? 0 : (_nHist - 1) * MIN_HIST; }

private:
  float _ajuste = CLIMA_AJUSTE_TEMP;
  static const uint8_t DIR_AHT = 0x38;
  static const int MIN_HIST = 10, HIST = 3 * 60 / MIN_HIST + 1;  // una muestra cada 10 min, 3 h

  TwoWire *_bus = nullptr;
  Adafruit_BMP280 _bmp;
  bool _ahtOk = false, _bmpOk = false, _esperandoAHT = false;
  bool _hayDatos = false, _hayHum = false, _hayPres = false;
  Plazo _proxima;  // espera entre lecturas
  uint32_t _pedido = 0, _ultimaHist = 0;
  float _tAHT = 0, _tBMP = 0, _hum = 0, _pres = 0, _altitud = NAN;
  float _hist[HIST];
  int _iHist = 0, _nHist = 0;

  void escribir(const uint8_t *d, uint8_t n) {
    _bus->beginTransmission(DIR_AHT);
    _bus->write(d, n);
    _bus->endTransmission();
  }

  bool iniciarAHT() {
    _bus->beginTransmission(DIR_AHT);
    if (_bus->endTransmission() != 0) return false;
    if (_bus->requestFrom(DIR_AHT, (uint8_t)1) != 1) return false;
    if (!(_bus->read() & 0x08)) {  // sin calibrar: se inicializa
      static const uint8_t init[] = {0xBE, 0x08, 0x00};
      escribir(init, 3);
      delay(10);
    }
    return true;
  }

  void leerAHT() {
    uint8_t b[6];
    if (_bus->requestFrom(DIR_AHT, (uint8_t)6) != 6) return;
    for (int i = 0; i < 6; i++) b[i] = _bus->read();
    if (b[0] & 0x80) return;  // aún ocupado: se usa la próxima lectura
    uint32_t h = ((uint32_t)b[1] << 12) | ((uint32_t)b[2] << 4) | (b[3] >> 4);
    uint32_t t = ((uint32_t)(b[3] & 0x0F) << 16) | ((uint32_t)b[4] << 8) | b[5];
    float hum = h * 100.0f / 1048576.0f;
    if (hum <= 0.0f || hum > 100.0f) return;  // lectura dañada
    _hum = hum;
    _tAHT = t * 200.0f / 1048576.0f - 50.0f;
    _hayHum = _hayDatos = true;
  }

  void leerBMP() {
    if (!_bmpOk) return;
    float t = _bmp.readTemperature();
    float p = _bmp.readPressure() / 100.0f;
    if (isnan(p) || p < 300 || p > 1100) return;
    _tBMP = t;
    _pres = p;
    _hayPres = _hayDatos = true;
    if (_nHist == 0 || millis() - _ultimaHist >= MIN_HIST * 60000UL) {
      _ultimaHist = millis();
      _hist[_iHist] = p;
      _iHist = (_iHist + 1) % HIST;
      if (_nHist < HIST) _nHist++;
    }
  }
};
