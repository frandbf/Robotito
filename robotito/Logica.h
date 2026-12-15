// Logica.h — Funciones puras de Robotito: solo texto y números, sin hardware ni Arduino.h.
// Por eso se prueban en el computador (tests/host). Las usan Web.ino y Vision.ino.
#pragma once

#include <ctype.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// Busca "nombre=valor" en la query y copia el valor tal cual (sin decodificar)
bool param(const char *q, const char *nombre, char *out, size_t max) {
  size_t ln = strlen(nombre);
  const char *s = q;
  while (*s) {
    if (strncmp(s, nombre, ln) == 0 && s[ln] == '=') {
      s += ln + 1;
      size_t n = 0;
      while (*s && *s != '&' && n < max - 1) out[n++] = *s++;
      out[n] = '\0';
      return true;
    }
    s = strchr(s, '&');
    if (!s) break;
    s++;
  }
  if (max) out[0] = '\0';
  return false;
}

long paramNum(const char *q, const char *nombre, long porDefecto) {
  char v[16];
  return param(q, nombre, v, sizeof(v)) && v[0] ? atol(v) : porDefecto;
}

// Número con decimales ("-12.5", también con coma: "12,5"). Sin atof: atof usa doble
// precisión y arrastra unos KB de librería que no hacen falta.
float aNumero(const char *s) {
  while (*s == ' ') s++;
  bool neg = *s == '-';
  if (*s == '-' || *s == '+') s++;
  float v = 0, escala = 0;
  for (; *s; s++) {
    if (*s >= '0' && *s <= '9') {
      if (escala) { v += (*s - '0') * escala; escala *= 0.1f; }
      else v = v * 10 + (*s - '0');
    } else if ((*s == '.' || *s == ',') && !escala) escala = 0.1f;
    else break;
  }
  return neg ? -v : v;
}

// "%20" -> " ", "+" -> " " (bytes tal cual: sirve para nombres de WiFi y claves)
void decodificar(const char *raw, char *out, size_t max) {
  size_t n = 0;
  for (size_t i = 0; raw[i] && n < max - 1; i++) {
    char ch = raw[i];
    if (ch == '+') ch = ' ';
    else if (ch == '%' && isxdigit(raw[i + 1]) && isxdigit(raw[i + 2])) {
      char h[3] = {raw[i + 1], raw[i + 2], '\0'};
      ch = (char)strtol(h, nullptr, 16);
      i += 2;
    }
    out[n++] = ch;
  }
  out[n] = '\0';
}

// Letras de UTF-8 a la fuente de la pantalla (CP437, que sí trae á é í ó ú ñ ü ¿ ¡ °).
// Las mayúsculas con tilde que la fuente no tiene (salvo É) quedan sin tilde.
uint8_t letraCP437(uint8_t a, uint8_t b) {
  static const uint8_t T[][3] = {
    {0xC3, 0xA1, 0xA0}, {0xC3, 0xA9, 0x82}, {0xC3, 0xAD, 0xA1}, {0xC3, 0xB3, 0xA2},
    {0xC3, 0xBA, 0xA3}, {0xC3, 0xB1, 0xA4}, {0xC3, 0x91, 0xA5}, {0xC3, 0xBC, 0x81},
    {0xC3, 0x9C, 0x9A}, {0xC3, 0x89, 0x90}, {0xC3, 0x81, 'A'},  {0xC3, 0x8D, 'I'},
    {0xC3, 0x93, 'O'},  {0xC3, 0x9A, 'U'},  {0xC3, 0xA7, 0x87}, {0xC3, 0x87, 0x80},
    {0xC3, 0xA0, 0x85}, {0xC3, 0xA8, 0x8A}, {0xC3, 0xA4, 0x84}, {0xC3, 0xB6, 0x94},
    {0xC2, 0xBF, 0xA8}, {0xC2, 0xA1, 0xAD}, {0xC2, 0xB0, 0xF8},
  };
  for (auto &t : T) if (t[0] == a && t[1] == b) return t[2];
  return 0;
}

// Texto UTF-8 -> letras de la pantalla (sin caracteres de control; emojis fuera)
void utf8ACP437(const char *b, char *out, size_t max) {
  size_t n = 0;
  for (size_t i = 0; b[i] && n < max - 1; i++) {
    uint8_t ch = b[i];
    if (ch < 0x80) {
      if (ch >= 0x20 && ch < 0x7F) out[n++] = ch;
    } else if ((ch == 0xC2 || ch == 0xC3) && b[i + 1]) {
      uint8_t m = letraCP437(ch, b[++i]);
      if (m) out[n++] = m;
    } else if (ch >= 0xC0) {  // emoji u otro símbolo: se omite completo
      while ((uint8_t)b[i + 1] >= 0x80 && (uint8_t)b[i + 1] < 0xC0) i++;
    }
  }
  out[n] = '\0';
}

void textoLegible(const char *raw, char *out, size_t max) {
  char b[230];
  decodificar(raw, b, sizeof(b));
  utf8ACP437(b, out, max);
}

// v con dec decimales, solo con enteros: en esta placa snprintf no formatea %f, y
// Print::print(float) arrastra la librería de doble precisión. Para números finitos.
void aDecimal(char *out, size_t max, float v, uint8_t dec) {
  long escala = 1;
  for (uint8_t i = 0; i < dec; i++) escala *= 10;
  long r = lroundf(fabsf(v) * escala);
  const char *signo = (signbit(v) && r) ? "-" : "";  // sin "-" si redondea a cero
  if (dec) snprintf(out, max, "%s%ld.%0*ld", signo, r / escala, (int)dec, r % escala);
  else snprintf(out, max, "%s%ld", signo, r);
}

uint32_t crc32(uint32_t crc, const uint8_t *d, size_t n) {
  crc = ~crc;
  while (n--) {
    crc ^= *d++;
    for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320UL & (0 - (crc & 1)));
  }
  return ~crc;
}
