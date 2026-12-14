// Historial.h — Los últimos 20 reinicios, guardados en el módulo WiFi (/fs/fallas)
//
// Cada arranque agrega lo que se sabe de la sesión anterior (Diagnostico.h): por qué
// terminó, en qué paso, la hora, cuánto estuvo encendido, memoria mínima, señal WiFi...
// Se lee en GET /historial. Sobrevive a cortes de luz y a las actualizaciones.
#pragma once

#include <Arduino.h>
#include "Diagnostico.h"
#include "Ajustes.h"

struct __attribute__((packed)) EventoReinicio {
  uint32_t epoch;      // hora (UTC) en que terminó la sesión, 0 = no se sabía
  uint32_t encendido;  // segundos que estuvo encendido
  uint32_t pc, lr;
  uint8_t causa;       // PM->RCAUSE
  uint8_t fallo;       // 1 alerta del watchdog, 2 HardFault
  uint8_t paso;
  uint8_t motivo;
  int8_t rssi;
  uint8_t valida;      // 1 = la RAM sobrevivió (los demás datos valen)
  uint16_t memMin;
  uint16_t lentoMs;
  uint8_t lentoPaso;
  uint8_t version[3];
  char ruta[12];
};  // 44 bytes

class Historial {
public:
  static const uint8_t MAX = 20;

  // Al arrancar (con el módulo WiFi ya listo): agrega la sesión anterior y guarda
  void registrar(const SesionPrevia &s) {
    _ev = (EventoReinicio *)malloc(sizeof(EventoReinicio) * MAX);
    if (!_ev) return;
    cargar();
    memmove(&_ev[1], &_ev[0], BYTES - sizeof(EventoReinicio));
    EventoReinicio &e = _ev[0];
    memset(&e, 0, sizeof(e));
    e.causa = s.causa;
    e.valida = s.valida;
    if (s.valida) {
      e.epoch = s.epoch;
      e.encendido = s.encendido;
      e.pc = s.pc;
      e.lr = s.lr;
      e.fallo = s.fallo;
      e.paso = s.paso;
      e.motivo = s.motivo;
      e.rssi = (int8_t)constrain(s.rssi, -127L, 0L);
      e.memMin = s.memMin > 65535 ? 65535 : s.memMin;
      e.lentoMs = s.lentoMs > 65535 ? 65535 : s.lentoMs;
      e.lentoPaso = s.lentoPaso;
      e.version[0] = s.version >> 16;
      e.version[1] = s.version >> 8;
      e.version[2] = s.version;
      strncpy(e.ruta, s.ruta, sizeof(e.ruta) - 1);
    }
    if (_n < MAX) _n++;
    guardar();
    free(_ev);
    _ev = nullptr;
  }

  void imprimirJSON(Print &p) {
    _ev = (EventoReinicio *)malloc(sizeof(EventoReinicio) * MAX);
    if (!_ev) { p.print(F("[]")); return; }
    cargar();
    p.print('[');
    for (uint8_t i = 0; i < _n; i++) {
      const EventoReinicio &e = _ev[i];
      if (i) p.print(',');
      p.print(F("{\"causa\":\""));
      p.print(Diagnostico::causaDe(e.causa, e.fallo, e.motivo));
      p.print(F("\",\"datos\":"));
      p.print(e.valida ? F("true") : F("false"));
      if (e.valida) {
        p.print(F(",\"hora\":"));
        p.print(e.epoch);
        p.print(F(",\"encendido_s\":"));
        p.print(e.encendido);
        p.print(F(",\"paso\":\""));
        p.print(nombrePaso(e.paso));
        p.print(F("\",\"ruta\":\""));
        for (uint8_t k = 0; k < sizeof(e.ruta) && e.ruta[k]; k++) if (e.ruta[k] != '"' && e.ruta[k] != '\\') p.print(e.ruta[k]);
        p.print(F("\",\"alerta\":"));
        p.print(e.fallo);
        p.print(F(",\"pc\":\"0x"));
        p.print(e.pc, HEX);
        p.print(F("\",\"lr\":\"0x"));
        p.print(e.lr, HEX);
        p.print(F("\",\"memoria_min\":"));
        p.print(e.memMin);
        p.print(F(",\"lento_ms\":"));
        p.print(e.lentoMs);
        p.print(F(",\"lento_paso\":\""));
        p.print(nombrePaso(e.lentoPaso));
        p.print(F("\",\"rssi\":"));
        p.print(e.rssi);
        p.print(F(",\"version\":\""));
        p.print(e.version[0]); p.print('.'); p.print(e.version[1]); p.print('.'); p.print(e.version[2]);
        p.print('"');
      }
      p.print('}');
    }
    p.print(']');
    free(_ev);
    _ev = nullptr;
  }

  void borrar() {
    WiFiStorage.remove(ARCHIVO);
  }

private:
  static constexpr const char *ARCHIVO = "/fs/fallas";  // largo 10: ver EscritorNina en Ajustes.h
  static const uint32_t MAGIA = 0x31534948UL;          // "HIS1"
  static const uint32_t TOTAL = 12 + sizeof(EventoReinicio) * MAX;
  static const size_t BYTES = sizeof(EventoReinicio) * MAX;
  EventoReinicio *_ev = nullptr;  // solo mientras se lee o escribe (880 bytes)
  uint8_t _n = 0;

  static uint32_t suma(const uint8_t *d, size_t n) {  // FNV-1a
    uint32_t h = 2166136261UL;
    while (n--) { h ^= *d++; h *= 16777619UL; }
    return h;
  }

  void cargar() {
    _n = 0;
    memset(_ev, 0, BYTES);
    uint32_t enDisco = 0;
    if (!WiFiStorage.exists(ARCHIVO, &enDisco) || enDisco != TOTAL) return;
    uint32_t cab[3];
    EscritorNina::leer(ARCHIVO, 0, (uint8_t *)cab, 12);
    if (cab[0] != MAGIA || cab[1] > MAX) return;
    EscritorNina::leer(ARCHIVO, 12, (uint8_t *)_ev, BYTES);
    if (suma((uint8_t *)_ev, BYTES) != cab[2]) { memset(_ev, 0, BYTES); return; }
    _n = cab[1];
  }

  void guardar() {
    uint32_t cab[3] = {MAGIA, _n, suma((uint8_t *)_ev, BYTES)};
    EscritorNina e(ARCHIVO);
    e.agregar((uint8_t *)cab, 12);
    e.agregar((uint8_t *)_ev, BYTES);
    e.terminar();
  }
};
