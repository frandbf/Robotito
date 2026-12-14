// Reacciones.ino — Robotito reacciona al clima de la pieza y a la señal del WiFi (v2.5)
//
// Temperatura (límites en Ajustes → Reacciones):
//   frío (< 19 °C)  fresco  ideal (21–23 °C)  tibio  calor (> 25,5 °C)
//   · al entrar a frío o calor: cara, mensaje y sonido; si sigue igual, lo repite cada 90 min
//   · al volver a ideal después de haber avisado frío o calor: «temperatura ideal»
//   · calor entre las 14:00 y las 16:00: el aviso de sueño después de almorzar (una vez al día)
//   · frío y la cámara te ve sin moverte de ahí hace 45 min: «muévete un poco»
// Humedad: seca (< 40 %) o húmeda (> 60 %; solo avisa si además hace más de 24 °C).
// WiFi (promedio de 1 minuto de la señal):
//   excelente ≥ −50 · muy buena ≥ −60 · buena ≥ −67 · regular ≥ −70 · mala ≥ −80 · muy mala
//   · avisa al empeorar a regular o peor (tras 2 min) y cuando vuelve a buena (tras 1 min)
//   · si sigue mala, repite cada 60 min · si se cae la conexión: «sin WiFi»
//   · las barras de la línea de estado muestran la calidad siempre
//
// Para que no moleste: margen al entrar y salir de cada rango (0,5 °C, 3 %, 3 dB), el clima
// tiene que durar 10 min, nada de noche ni mientras duerme, ni encima de un aviso. Si la cámara
// está activa, espera a verte (hasta 30 min). GET /probar?r=frio muestra cualquiera al tiro.

// (tipos y constantes en Reacciones.h)

Seguidor segTemp, segHum, segWifi;
Reac reacPendiente = R_NINGUNA;
uint32_t reacPendienteDesde = 0, reacUltimoQuieto = 0;
long reacDiaAlmuerzo = -1;
int8_t rssiHist[12];
uint8_t nRssi = 0, iRssi = 0;
uint32_t ultimoRssi = 0;
bool reacConectado = false;

// Devuelve true si la zona cambió (y deja en 'antes' la que tenía)
bool seguir(Seguidor &s, uint8_t z, uint32_t msEstable, uint8_t &antes) {
  uint32_t now = millis();
  if (z != s.cand) { s.cand = z; s.candDesde = now; }
  if (s.cand == s.zona || now - s.candDesde < msEstable) return false;
  antes = s.zona;
  s.zona = s.cand;
  return true;
}

uint8_t zonaTemp(float t) {
  if (t < aj.tFrio10 / 10.0f) return T_FRIO;
  if (t < aj.tIdealDesde10 / 10.0f) return T_FRESCO;
  if (t <= aj.tIdealHasta10 / 10.0f) return T_IDEAL;
  if (t < aj.tCalor10 / 10.0f) return T_TIBIO;
  return T_CALOR;
}
uint8_t zonaHum(float h) { return h < aj.humSeca ? H_SECA : (h > aj.humHumeda ? H_HUMEDA : H_IDEAL); }
uint8_t nivelWifi(float r) {     // 0 = excelente ... 5 = muy mala
  return r >= -50 ? 0 : r >= -60 ? 1 : r >= -67 ? 2 : r >= -70 ? 3 : r >= -80 ? 4 : 5;
}

// Margen: para pasar a una zona más alta hay que superarla por 'm' (y lo mismo hacia abajo)
uint8_t conMargen(uint8_t actual, float x, float m, uint8_t (*zona)(float)) {
  uint8_t z = zona(x);
  if (actual == SIN_ZONA || z == actual) return z;
  if (z > actual) return zona(x - m) > actual ? z : actual;
  return zona(x + m) < actual ? z : actual;
}
// Igual para el WiFi, donde la zona sube cuando la señal baja
uint8_t conMargenWifi(uint8_t actual, float r, float m) {
  uint8_t z = nivelWifi(r);
  if (actual == SIN_ZONA || z == actual) return z;
  if (z > actual) return nivelWifi(r + m) > actual ? z : actual;
  return nivelWifi(r - m) < actual ? z : actual;
}

float rssiPromedio() {
  if (!nRssi) return 0;
  long s = 0;
  for (uint8_t k = 0; k < nRssi; k++) s += rssiHist[k];
  return (float)s / nRssi;
}

void reaccionar(Reac r, Seguidor *s) {
  if (s) s->avisado = millis();
  reacPendiente = r;
  reacPendienteDesde = millis();
}

// ---- Cada segundo -------------------------------------------------------------

void revisarReacciones() {
  uint32_t now = millis();

  // Clima
  if (climaOk && clima.ok()) {
    float t = clima.temperatura();
    uint8_t antes;
    if (seguir(segTemp, conMargen(segTemp.zona, t, 0.5f, zonaTemp), MS_ESTABLE_CLIMA, antes) && aj.reacClima) {
      if (segTemp.zona == T_FRIO) reaccionar(R_FRIO, &segTemp);
      else if (segTemp.zona == T_CALOR) reaccionar(R_CALOR, &segTemp);
      else if (segTemp.zona == T_IDEAL && (antes == T_FRIO || antes == T_CALOR) && segTemp.avisado) reaccionar(R_IDEAL, &segTemp);
    }
    bool malo = segTemp.zona == T_FRIO || segTemp.zona == T_CALOR;
    if (aj.reacClima && malo && segTemp.avisado && now - segTemp.avisado > MS_REPETIR_CLIMA)
      reaccionar(segTemp.zona == T_FRIO ? R_FRIO : R_CALOR, &segTemp);

    // Calor después de almorzar (14:00 a 16:00), una vez al día
    int m = minutoDelDia();
    if (aj.reacClima && segTemp.zona == T_CALOR && m >= 14 * 60 && m < 16 * 60) {
      long dia = (long)((epochAhora() + aj.zonaMin * 60L) / 86400UL);
      if (dia != reacDiaAlmuerzo) { reacDiaAlmuerzo = dia; reaccionar(R_ALMUERZO, &segTemp); }
    }

    // Frío y quieto frente a la cámara
    if (aj.reacClima && segTemp.zona == T_FRIO && visionActiva() && caraReciente(5000) && visionCaraDesde &&
        now - visionCaraDesde > MS_QUIETO && (!reacUltimoQuieto || now - reacUltimoQuieto > MS_REPETIR_CLIMA)) {
      reacUltimoQuieto = now;
      reaccionar(R_QUIETO, nullptr);
    }

    if (clima.hayHumedad()) {
      float h = clima.humedad();
      bool calor = t > 24.0f;
      if (seguir(segHum, conMargen(segHum.zona, h, 3.0f, zonaHum), MS_ESTABLE_CLIMA, antes) && aj.reacClima) {
        if (segHum.zona == H_SECA) reaccionar(R_SECA, &segHum);
        else if (segHum.zona == H_HUMEDA && calor) reaccionar(R_HUMEDA, &segHum);
      }
      if (aj.reacClima && segHum.avisado && now - segHum.avisado > MS_REPETIR_CLIMA &&
          (segHum.zona == H_SECA || (segHum.zona == H_HUMEDA && calor)))
        reaccionar(segHum.zona == H_SECA ? R_SECA : R_HUMEDA, &segHum);
    }
  }

  // WiFi
  if (modoRed == RED_OK) {
    if (!reacConectado || now - ultimoRssi >= 5000) {
      ultimoRssi = now;
      rssiHist[iRssi] = (int8_t)constrain(WiFi.RSSI(), -127L, 0L);
      iRssi = (iRssi + 1) % 12;
      if (nRssi < 12) nRssi++;
    }
    reacConectado = true;
    if (nRssi >= 6) {
      float r = rssiPromedio();
      uint8_t z = conMargenWifi(segWifi.zona, r, 3.0f), antes;
      uint32_t espera = (segWifi.zona == SIN_ZONA || z > segWifi.zona) ? MS_PEOR_WIFI : MS_MEJOR_WIFI;
      if (segWifi.zona == SIN_ZONA) espera = 30000;   // la primera vez: medio minuto
      if (seguir(segWifi, z, espera, antes) && aj.reacWifi) {
        if (segWifi.zona >= 3 && (antes == SIN_ZONA || segWifi.zona > antes))
          reaccionar((Reac)(R_WIFI_REGULAR + min(segWifi.zona - 3, 2)), &segWifi);
        else if (segWifi.zona <= 2 && antes != SIN_ZONA && antes >= 3)
          reaccionar(R_WIFI_BUENA, &segWifi);
      }
      if (aj.reacWifi && segWifi.zona >= 3 && segWifi.zona != SIN_ZONA && segWifi.avisado && now - segWifi.avisado > MS_REPETIR_WIFI)
        reaccionar((Reac)(R_WIFI_REGULAR + min(segWifi.zona - 3, 2)), &segWifi);

      // Barras: la calidad del promedio, al momento
      static const uint8_t BARRAS[6] = {4, 4, 3, 2, 1, 1};
      static const uint16_t COLOR[6] = {
        rgb565(90, 230, 120), rgb565(90, 230, 120), rgb565(170, 230, 110),
        rgb565(255, 210, 60), rgb565(255, 140, 50), rgb565(255, 60, 50)
      };
      uint8_t n = nivelWifi(r);
      boca.setSenal(BARRAS[n], COLOR[n], n == 5);
    } else {
      boca.setSenal(nRssi ? barrasUltimaLectura() : 0, BOCA_GRIS, false);
    }
  } else {
    if (reacConectado && modoRed == RED_CONECTANDO && aj.reacWifi) reaccionar(R_SIN_WIFI, nullptr);
    reacConectado = false;
    nRssi = iRssi = 0;
    segWifi = Seguidor();
    boca.setSenal(0, BOCA_GRIS, false);
  }

  atenderReaccionPendiente();
}

uint8_t barrasUltimaLectura() {   // mientras junta el primer medio minuto: según la última lectura
  static const uint8_t B[6] = {4, 4, 3, 2, 1, 1};
  return B[nivelWifi(rssiHist[(iRssi + 11) % 12])];
}

void atenderReaccionPendiente() {
  if (reacPendiente == R_NINGUNA) return;
  if (millis() - reacPendienteDesde > MS_PENDIENTE) { reacPendiente = R_NINGUNA; return; }
  if (noche || ojos.expresion() == DURMIENDO || ojos.ocupado() || ojos.aviso() != AVISO_NINGUNO ||
      boca.hayEspecial() || boca.hablando() || modoRed == RED_CONFIG) return;
  // Con la cámara activa, espera a que estés frente a él
  if (visionActiva() && !caraReciente(5UL * 60 * 1000) && reacPendiente != R_SIN_WIFI) return;
  mostrarReaccion(reacPendiente);
  reacPendiente = R_NINGUNA;
}

// ---- Cara, mensaje y sonido -----------------------------------------------------

void mostrarReaccion(Reac r) {
  char b[53], tt[12];
  textoTemp(tt, sizeof(tt), climaOk ? clima.temperatura() : 0);
  int hum = climaOk && clima.hayHumedad() ? (int)lroundf(clima.humedad()) : 0;
  int db = nRssi ? (int)lroundf(rssiPromedio()) : (modoRed == RED_OK ? (int)WiFi.RSSI() : 0);
  Expresion cara = ESPERANDO;
  uint16_t col = BOCA_BLANCO;
  const uint16_t *snd = SND_BIP;
  const uint16_t FRIO = rgb565(120, 190, 255), CALOR = rgb565(255, 150, 60), BIEN = rgb565(90, 230, 120);
  switch (r) {
    case R_FRIO:
      snprintf(b, sizeof(b), "Brrr... %s. Con fr\xA1" "o escribes m\xA0s lento", tt);
      cara = ASUSTADO; col = FRIO; snd = SND_BRRR; break;
    case R_QUIETO:
      snprintf(b, sizeof(b), "Llevas rato quieto y hace fr\xA1" "o: mu\x82vete un poco");
      cara = PREOCUPADO; col = FRIO; snd = SND_BIPBIP; break;
    case R_IDEAL:
      snprintf(b, sizeof(b), "%s: temperatura ideal para pensar", tt);
      cara = FELIZ; col = BIEN; snd = SND_TIRITI; break;
    case R_CALOR:
      snprintf(b, sizeof(b), "%s: con calor da sue\xA4o. \xA8Ventilamos?", tt);
      cara = CANSADO; col = CALOR; snd = SND_BOSTEZO; break;
    case R_ALMUERZO:
      snprintf(b, sizeof(b), "Calor y post-almuerzo (%s): \xAD" "abre una ventana!", tt);
      cara = CANSADO; col = CALOR; snd = SND_BOSTEZO_BIP; break;
    case R_SECA:
      snprintf(b, sizeof(b), "Aire seco (%d%%): parpadea y toma agua", hum);
      cara = PREOCUPADO; col = rgb565(120, 210, 255); snd = SND_BIP; break;
    case R_HUMEDA:
      snprintf(b, sizeof(b), "Calor h\xA3medo (%d%%): se siente m\xA0s pesado", hum);
      cara = MAREADO; col = CALOR; snd = SND_UUH; break;
    case R_WIFI_REGULAR:
      snprintf(b, sizeof(b), "WiFi regular (%ddB): las llamadas pueden cortarse", db);
      cara = PREOCUPADO; col = rgb565(255, 210, 60); snd = SND_BIP; break;
    case R_WIFI_MALA:
      snprintf(b, sizeof(b), "WiFi mala (%ddB): lenta e inestable", db);
      cara = TRISTE; col = rgb565(255, 140, 50); snd = SND_UUH; break;
    case R_WIFI_MUY_MALA:
      snprintf(b, sizeof(b), "WiFi muy mala (%ddB): se puede caer", db);
      cara = ASUSTADO; col = rgb565(255, 60, 50); snd = SND_BIP3; break;
    case R_WIFI_BUENA:
      snprintf(b, sizeof(b), "WiFi buena otra vez (%ddB)", db);
      cara = FELIZ; col = BIEN; snd = SND_TIRITI; break;
    case R_SIN_WIFI:
      snprintf(b, sizeof(b), "Sin WiFi... reconectando");
      cara = KO; col = rgb565(255, 60, 50); snd = SONIDOS_EXPRESION[KO]; break;
    default: return;
  }
  ojos.expresionTemporal(cara, 8000);
  boca.mensaje(b, col, 12000);
  ultimoCambio = ojos.cambios();   // suena el sonido de la reacción, no el de la cara
  if (aj.reacSonido) sonido.reproducir(snd);
}

Reac buscarReaccion(const char *nombre) {
  for (uint8_t i = 1; i < NUM_REAC; i++)
    if (strcasecmp(nombre, NOMBRES_REAC[i]) == 0) return (Reac)i;
  return R_NINGUNA;
}

// Para /estado: "reacciones":{...}
void imprimirReacciones(Print &c) {
  c.print(F("{\"temp\":"));
  if (segTemp.zona == SIN_ZONA) c.print(F("null")); else { c.print('"'); c.print(NOMBRES_TEMP[segTemp.zona]); c.print('"'); }
  c.print(F(",\"humedad\":"));
  if (segHum.zona == SIN_ZONA) c.print(F("null")); else { c.print('"'); c.print(NOMBRES_HUM[segHum.zona]); c.print('"'); }
  c.print(F(",\"wifi\":"));
  if (segWifi.zona == SIN_ZONA) c.print(F("null")); else { c.print('"'); c.print(NOMBRES_WIFI[segWifi.zona]); c.print('"'); }
  c.print(F(",\"wifi_prom\":"));
  if (nRssi) decimal(c, rssiPromedio(), 0); else c.print(F("null"));
  c.print(F(",\"pendiente\":"));
  if (reacPendiente == R_NINGUNA) c.print(F("null")); else { c.print('"'); c.print(NOMBRES_REAC[reacPendiente]); c.print('"'); }
  c.print('}');
}
