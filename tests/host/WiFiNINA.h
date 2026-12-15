// WiFiNINA falso (tests/host): la memoria del módulo son unos pocos archivos en la RAM.
// Sin la biblioteca estándar de C++: Arduino.h define min y max como macros.
#pragma once
#include <Arduino.h>

enum { WL_NO_MODULE = 255, WL_IDLE_STATUS = 0, WL_CONNECTED = 3 };

namespace falso {
struct Archivo { char nombre[32]; uint8_t datos[2048]; uint32_t largo; bool usado; };
inline Archivo *archivos() { static Archivo a[8]; return a; }
inline bool escrituraFalla = false;  // el módulo no guarda nada (como sin espacio)
inline void borrarArchivos() { for (int i = 0; i < 8; i++) archivos()[i].usado = false; escrituraFalla = false; }
inline Archivo *buscar(const char *n) {
  for (int i = 0; i < 8; i++) if (archivos()[i].usado && strcmp(archivos()[i].nombre, n) == 0) return &archivos()[i];
  return nullptr;
}
inline Archivo *crear(const char *n) {
  if (Archivo *a = buscar(n)) return a;
  for (int i = 0; i < 8; i++) if (!archivos()[i].usado) {
    Archivo &a = archivos()[i];
    snprintf(a.nombre, sizeof(a.nombre), "%s", n);
    a.largo = 0; a.usado = true;
    return &a;
  }
  return nullptr;
}
}  // namespace falso

struct WiFiStorageFalso {
  static bool exists(const char *n) { return falso::buscar(n); }
  static bool exists(const char *n, uint32_t *largo) {
    falso::Archivo *a = falso::buscar(n);
    *largo = a ? a->largo : 0;
    return a;
  }
  static bool remove(const char *n) { if (falso::Archivo *a = falso::buscar(n)) a->usado = false; return true; }
  static bool write(const char *n, uint32_t pos, uint8_t *d, uint32_t k) {
    if (falso::escrituraFalla) return false;
    falso::Archivo *a = falso::crear(n);
    if (!a || pos + k > sizeof(a->datos)) return false;
    memcpy(a->datos + pos, d, k);
    if (a->largo < pos + k) a->largo = pos + k;
    return true;
  }
  static bool read(const char *n, uint32_t pos, uint8_t *d, uint32_t k) {
    falso::Archivo *a = falso::buscar(n);
    for (uint32_t i = 0; i < k; i++) d[i] = a && pos + i < a->largo ? a->datos[pos + i] : 0;
    return a;
  }
  static bool rename(const char *de, const char *a) {
    falso::Archivo *f = falso::buscar(de);
    if (!f) return false;
    remove(a);
    snprintf(f->nombre, sizeof(f->nombre), "%s", a);
    return true;
  }
};
inline WiFiStorageFalso WiFiStorage;

struct WiFiFalso {
  uint8_t estado = WL_CONNECTED;
  uint8_t status() { return estado; }
  uint8_t *macAddress(uint8_t *m) { memset(m, 0, 6); return m; }
};
inline WiFiFalso WiFi;
