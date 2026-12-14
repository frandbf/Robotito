// Alerta.h — Lee el cuerpo JSON de POST /alerta (Web.ino). Va en un .h porque el IDE de
// Arduino declara las funciones de los .ino antes que los tipos definidos en ellos.
#pragma once

#include <Arduino.h>

// Cuerpo: un objeto JSON plano. Lo que no se conoce se salta; los textos largos se recortan.

struct LectorJSON {
  const char *s;

  void blancos() { while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++; }

  // "..." -> out en UTF-8 (out = nullptr: solo lo salta)
  bool texto(char *out, size_t max) {
    if (*s != '"') return false;
    s++;
    size_t n = 0;
    auto poner = [&](uint8_t b) { if (out && n + 1 < max) out[n++] = b; };
    while (*s && *s != '"') {
      uint8_t ch = *s++;
      if (ch != '\\') { poner(ch < 0x20 ? ' ' : ch); continue; }
      char e = *s++;
      if (e == 'u') {
        if (!isxdigit(s[0]) || !isxdigit(s[1]) || !isxdigit(s[2]) || !isxdigit(s[3])) return false;
        char h[5] = {s[0], s[1], s[2], s[3], '\0'};
        uint16_t u = strtol(h, nullptr, 16);
        s += 4;
        if (u < 0x80) poner(u < 0x20 ? ' ' : u);
        else if (u < 0x800) { poner(0xC0 | (u >> 6)); poner(0x80 | (u & 0x3F)); }
        else { poner(0xE0 | (u >> 12)); poner(0x80 | ((u >> 6) & 0x3F)); poner(0x80 | (u & 0x3F)); }
      } else if (e == 'n' || e == 'r' || e == 't' || e == 'b' || e == 'f') {
        poner(' ');
      } else if (e) {
        poner(e);  // \" \\ \/
      } else {
        return false;
      }
    }
    if (*s != '"') return false;
    s++;
    if (out && max) out[n] = '\0';
    return true;
  }

  // Salta un valor cualquiera (número, true, objeto, lista...)
  bool saltarValor() {
    int prof = 0;
    while (*s) {
      char ch = *s;
      if (ch == '"') { if (!texto(nullptr, 0)) return false; continue; }
      if (ch == '{' || ch == '[') prof++;
      else if (ch == '}' || ch == ']') { if (prof == 0) return true; prof--; }
      else if (ch == ',' && prof == 0) return true;
      s++;
    }
    return false;
  }
};

// Un chiste (POST /chiste) usa el mismo lector: "pregunta" va en mensaje y "remate" en submensaje.
struct Alerta {
  char tipo[12], mensaje[100], submensaje[180], origen[40];
  long duracion;  // segundos; -1 = la de su tipo
};

inline bool leerAlertaJSON(const char *json, Alerta &a) {
  memset(&a, 0, sizeof(a));
  a.duracion = -1;
  LectorJSON L{json};
  L.blancos();
  if (*L.s != '{') return false;
  L.s++;
  L.blancos();
  if (*L.s == '}') return true;
  while (true) {
    char clave[16];
    L.blancos();
    if (!L.texto(clave, sizeof(clave))) return false;
    L.blancos();
    if (*L.s != ':') return false;
    L.s++;
    L.blancos();
    char *dest = nullptr;
    size_t max = 0;
    if (!strcmp(clave, "tipo")) { dest = a.tipo; max = sizeof(a.tipo); }
    else if (!strcmp(clave, "mensaje") || !strcmp(clave, "pregunta")) { dest = a.mensaje; max = sizeof(a.mensaje); }
    else if (!strcmp(clave, "submensaje") || !strcmp(clave, "remate")) { dest = a.submensaje; max = sizeof(a.submensaje); }
    else if (!strcmp(clave, "origen")) { dest = a.origen; max = sizeof(a.origen); }
    if (dest && *L.s == '"') {
      if (!L.texto(dest, max)) return false;
    } else if (!strcmp(clave, "duracion") && (isdigit(*L.s) || *L.s == '-')) {
      char *fin;
      a.duracion = strtol(L.s, &fin, 10);
      while (*fin == '.' || *fin == 'e' || *fin == 'E' || *fin == '+' || *fin == '-' || isdigit(*fin)) fin++;  // 60.5 → 60
      L.s = fin;
    } else if (!L.saltarValor()) {
      return false;
    }
    L.blancos();
    if (*L.s == ',') { L.s++; continue; }
    return *L.s == '}';
  }
}
