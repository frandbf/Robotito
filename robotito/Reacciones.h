// Reacciones.h — Tipos de Reacciones.ino (van en un .h para que Arduino arme bien los prototipos)
#pragma once
#include <Arduino.h>

enum ZonaTemp : uint8_t { T_FRIO, T_FRESCO, T_IDEAL, T_TIBIO, T_CALOR };
enum ZonaHum : uint8_t { H_SECA, H_IDEAL, H_HUMEDA };
enum Reac : uint8_t {
  R_NINGUNA, R_FRIO, R_IDEAL, R_CALOR, R_ALMUERZO, R_SECA, R_HUMEDA, R_QUIETO,
  R_WIFI_REGULAR, R_WIFI_MALA, R_WIFI_MUY_MALA, R_WIFI_BUENA, R_SIN_WIFI, NUM_REAC
};
static const char *const NOMBRES_REAC[NUM_REAC] = {
  "", "frio", "ideal", "calor", "almuerzo", "seca", "humeda", "quieto",
  "wifi_regular", "wifi_mala", "wifi_muy_mala", "wifi_buena", "sin_wifi"
};
static const char *const NOMBRES_TEMP[] = {"frio", "fresco", "ideal", "tibio", "calor"};
static const char *const NOMBRES_HUM[] = {"seca", "ideal", "humeda"};
static const char *const NOMBRES_WIFI[] = {"excelente", "muy_buena", "buena", "regular", "mala", "muy_mala"};

const uint8_t SIN_ZONA = 255;
const uint32_t MS_ESTABLE_CLIMA = 10UL * 60 * 1000;
const uint32_t MS_REPETIR_CLIMA = 90UL * 60 * 1000;
const uint32_t MS_PEOR_WIFI = 2UL * 60 * 1000, MS_MEJOR_WIFI = 60UL * 1000;
const uint32_t MS_REPETIR_WIFI = 60UL * 60 * 1000;
const uint32_t MS_QUIETO = 45UL * 60 * 1000;
const uint32_t MS_PENDIENTE = 30UL * 60 * 1000;    // una reacción que no pudo mostrarse se olvida

// Sonidos (zumbador activo: suena, pausa, suena... en ms; 0 = fin)
static const uint16_t SND_BRRR[]     = {25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 0};  // castañeteo
static const uint16_t SND_TIRITI[]   = {40, 40, 40, 40, 180, 0};
static const uint16_t SND_BOSTEZO[]  = {500, 200, 150, 0};
static const uint16_t SND_BOSTEZO_BIP[] = {500, 200, 150, 300, 60, 0};
static const uint16_t SND_BIP[]      = {40, 0};
static const uint16_t SND_UUH[]      = {300, 150, 200, 0};
static const uint16_t SND_BIPBIP[]   = {60, 80, 60, 0};
static const uint16_t SND_BIP3[]     = {60, 60, 60, 60, 60, 0};

// Una zona que solo cambia si la nueva dura lo suficiente
struct Seguidor {
  uint8_t zona = SIN_ZONA, cand = SIN_ZONA;
  uint32_t candDesde = 0, avisado = 0;   // avisado: cuándo reaccionó por última vez (0 = no)
};
