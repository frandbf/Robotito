// Robotito — Ojos animados en dos OLED SSD1306 + boca en TFT, controlados por WiFi
// Placa: Arduino Nano 33 IoT (firmware del módulo WiFi 1.5.0 o superior)
// Librerías: WiFiNINA, Adafruit SSD1306, Adafruit GFX Library, ArduinoMDNS,
//            Adafruit ST7735 and ST7789 Library, Adafruit BMP280 Library, QRCode
//
// Primera vez (o tras pulsar reset dos veces): Robotito crea su propia red WiFi y muestra un
// QR para unirse. El celular abre la configuración (o entra a http://192.168.4.1), se elige
// el WiFi de la casa y listo. Luego: http://robotito-XXXX.local (aparece en la pantalla).
//
// Archivos:
//   robotito.ino      configuración, ojos, boca, sensores, setup() y loop()
//   Red.ino           WiFi: conexión sin bloquear, modo configuración, nombre en la red
//   Web.ino           servidor HTTP: emparejamiento, API, ajustes y actualización por WiFi
//
// La API (rutas /e, /n, /m...) está en Web.ino. Todas, menos la página, piden la llave que
// se obtiene al emparejar con el código que muestra la pantalla.

#include <SPI.h>
#include <Wire.h>
#include "wiring_private.h"  // pinPeripheral()
#include <SNU.h>             // actualización por WiFi: aplica /fs/UPDATE.BIN al arrancar
#include <WiFiNINA.h>
#include <WiFiUdp.h>
#include <ArduinoMDNS.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_ST7789.h>

#if __has_include("arduino_secrets.h")
#include "arduino_secrets.h"   // opcional: WiFi de fábrica para el taller (SECRET_SSID/PASS)
#endif
// Alertas por MQTT (Mqtt.ino): solo si arduino_secrets.h trae el broker, usuario y clave
#if defined(SECRET_MQTT_BROKER) && defined(SECRET_MQTT_USUARIO) && defined(SECRET_MQTT_CLAVE)
#define CON_MQTT 1
#include <ArduinoMqttClient.h>
#else
#define CON_MQTT 0
#endif
#include "Diagnostico.h"
#include "BusI2C.h"
#include "Ajustes.h"
#include "Historial.h"
#include "Peticion.h"
#include "Alerta.h"
#include "Logica.h"
#include "Plazo.h"
#include "CodigoEnPantalla.h"
#include "Ojos.h"
#include "pagina_web.h"
#include "pagina_config.h"
#include "Movimiento.h"
#include "Sonido.h"
#include "Boca.h"
#include "Clima.h"
#include "Reacciones.h"

#define VERSION "2.10.0"

// ---- Configuración --------------------------------------------------------
// Cada ojo va en su propio bus I2C, así ambos pueden tener la dirección 0x3C:
//   Ojo izquierdo: SDA=D6,  SCL=D5   (bus WireIzq, creado con SERCOM0)
//   Ojo derecho:   SDA=A4,  SCL=A5   (bus Wire, el normal)
#define DIR_OJO_IZQ 0x3C
#define DIR_OJO_DER 0x3C
#define ROTAR_PANTALLAS 0    // 1 si montas las pantallas de cabeza
#define SEGUNDOS_PARA_DORMIR 60  // quieto este tiempo (y sin órdenes) -> se duerme
#define PIN_BUZZER 2             // zumbador activo: S/I/O -> D2, VCC -> 3V3, GND -> GND
#define REPARACIONES_PARA_BAJAR 3  // fallas de un ojo a 1 MHz antes de pasarlo a 400 kHz

#define PIN_SDA_IZQ 6   // PA04 = SERCOM0/PAD0
#define PIN_SCL_IZQ 5   // PA05 = SERCOM0/PAD1
// Pantalla de la boca (TFT 2" ST7789, SPI por hardware: SDA -> D11, SCL -> D13)
#define PIN_TFT_CS  10
#define PIN_TFT_DC  7
#define PIN_TFT_RST 8
#define PIN_TFT_BL  4    // luz de fondo con PWM (TCC1). No usar D3: comparte timer con el zumbador. -1 = sin conectar

// Contraste de los OLED (0-255): bajarlo cuando no hace falta alarga su vida (evita marcas)
#define CONTRASTE_NORMAL 0xCF
#define CONTRASTE_NOCHE 0x30
#define CONTRASTE_DURMIENDO 0x06

WireSeguro WireIzq(&sercom0, SERCOM0, PIN_SDA_IZQ, PIN_SCL_IZQ);
WireSeguro WireDer(&sercom4, SERCOM4, SDA, SCL);   // en vez de Wire: ojo derecho, IMU y clima
void SERCOM0_Handler(void) { WireIzq.onService(); }

PantallaOjo pantallaIzq(&WireIzq, 1000000UL, 1000000UL);
// El ojo derecho comparte bus con el sensor de movimiento, que solo admite 400 kHz:
// la pantalla transmite rápido y al terminar deja el bus en 400 kHz.
PantallaOjo pantallaDer(&WireDer, 1000000UL, 400000UL);
Ojos ojos(pantallaIzq, pantallaDer);
Movimiento imu;
Sonido sonido;
Adafruit_ST7789 tft(PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RST);
Boca boca(tft, PIN_TFT_BL);
Clima clima(WireDer);
Diagnostico diag;
Ajustes aj;
Almacen almacen;
Historial historial;

BusOjo busIzq("ojo izquierdo (D6/D5)", WireIzq, SERCOM0, PIN_SDA_IZQ, PIN_SCL_IZQ, true, 0, pantallaIzq, DIR_OJO_IZQ);
BusOjo busDer("ojo derecho (A4/A5)", WireDer, SERCOM4, SDA, SCL, false, 400000, pantallaDer, DIR_OJO_DER);

uint16_t avisosRecibidos = 0;
uint32_t ultimosDatos = 0;  // última vez que se refrescaron las métricas de la boca
uint16_t ultimoCambio = 0;  // para detectar cambios de expresión y hacerlos sonar
bool imuOk = false;
bool climaOk = false;
uint32_t ultimaOrden = 0;   // última orden recibida por la web
bool ventanaReset = true;   // primeros segundos: un 2º reset entra a configuración
bool noche = false;

// Visión (Vision.ino): lo que el Mac ve con la cámara
WiFiUDP udpVision;
const uint16_t PUERTO_VISION = 4210;
const int LARGO_VISION = 40;
bool visionLista = false;
uint32_t visionUltimo = 0;      // último paquete válido (0 = nunca)
uint32_t visionCara = 0;        // última vez que vio una cara (0 = nunca)
uint32_t visionCaraDesde = 0;   // desde cuándo la ve sin interrupción
Plazo visionPausa;              // /reaccion?pausa=: no sigue la cara mientras corre
bool visionOscuro = false;      // la pieza está a oscuras
uint32_t paquetesVision = 0;
uint32_t ultimoSegundo = 0;

// ---- Red (Red.ino) ----
enum ModoRed : uint8_t { RED_SIN_MODULO, RED_CONECTANDO, RED_OK, RED_CONFIG };
ModoRed modoRed = RED_CONECTANDO;
char nombreRed[25] = "robotito";    // -> http://<nombreRed>.local
char ssidAP[20] = "Robotito";       // WiFi propio (modo configuración)
char claveAP[11] = "";             // clave del WiFi propio (se guarda en los ajustes)
uint8_t intentosRed = 0;            // intentos fallidos seguidos
bool yaConecto = false;             // se conectó al menos una vez desde que encendió
uint32_t inicioIntento = 0, sinRedDesde = 0, ultimaRevisionRed = 0;
Plazo configDura;  // modo configuración temporal (apagado: hasta que alguien lo configure)
Plazo qrUrl;                    // cuánto se muestra el QR con la dirección
WiFiServer servidor(80);
WiFiUDP udpMdns;
MDNS mdns(udpMdns);
WiFiUDP udpDns;
// Redes encontradas al entrar en modo configuración
const int MAX_REDES = 14;
char redes[MAX_REDES][33];
int8_t redesRssi[MAX_REDES];
bool redesAbierta[MAX_REDES];
int numRedes = 0;

// ---- Hora (de internet, vía el módulo WiFi) ----
uint32_t horaEpoch = 0, horaMillis = 0, ultimaHora = 0;

// ---- Web (Web.ino) ----
CodigoEnPantalla codigoPar;         // código de emparejamiento en pantalla
CodigoEnPantalla codigoConfirmar;   // código para confirmar /ota y /olvidar en persona (#4)
Plazo confirmacion;                 // 60 s tras validar ese código: un /ota o un /olvidar
Plazo otroPin;                      // un código nuevo como máximo cada minuto
// Contra quien prueba códigos: los fallos se cuentan aunque pida códigos nuevos. A los 10,
// emparejar queda bloqueado 15 min (fijo: que nadie en la red te deje horas sin poder emparejar).
uint8_t fallosEmparejar = 0;
const uint32_t MINUTOS_BLOQUEO = 15;
Plazo emparejarBloqueo;
Plazo reinicio;                    // reinicio programado (tras guardar el WiFi o actualizar)
MotivoReinicio motivoReinicio = M_PEDIDO;  // por qué (queda en el historial)

// ---- Buses de los ojos: arranque, revisión y reparación ----------------------

// Deja el bus listo: si las líneas están en bajo intenta destrabarlas; luego lo inicia.
// Devuelve false si el bus sigue bloqueado (cable suelto, SDA tocando GND...).
bool prepararBus(BusOjo &b) {
  if (b.iniciado) { b.bus.end(); b.iniciado = false; }
  if (!lineasI2CLibres(b.sda, b.scl)) {
    liberarBusI2C(b.sda, b.scl);
    if (!lineasI2CLibres(b.sda, b.scl)) return false;
  }
  b.bus.begin();
  if (b.muxAlt) {
    pinPeripheral(b.sda, PIO_SERCOM_ALT);
    pinPeripheral(b.scl, PIO_SERCOM_ALT);
  }
  if (b.hzReposo) b.bus.setClock(b.hzReposo);
  b.iniciado = true;
  return true;
}

bool pantallaResponde(BusOjo &b) {
  vigiaRescato = false;
  vigilarI2C(b.hw);
  b.bus.beginTransmission(b.dir);
  bool ok = b.bus.endTransmission() == 0;
  finVigilarI2C();
  return ok && !vigiaRescato;
}

void repararBus(BusOjo &b) {
  b.ultimaRevision = millis();
  b.fallos = 0;
  bool antes = b.ok;
  b.ok = prepararBus(b) && pantallaResponde(b);
  if (b.ok) {
    vigilarI2C(b.hw);
    b.pantalla.begin(SSD1306_SWITCHCAPVCC, b.dir, true, false);  // reenvía la configuración
    finVigilarI2C();
    b.contraste = -1;
  }
  if (antes || b.ok) b.reparaciones++;
  // Si a 1 MHz falla seguido, ese ojo pasa a 400 kHz (la velocidad oficial) y se recuerda
  int i = (&b == &busIzq) ? 0 : 1;
  if (b.reparaciones >= REPARACIONES_PARA_BAJAR && aj.hzOjo[i] > 400000UL) {
    aj.hzOjo[i] = 400000UL;
    b.pantalla.setVelocidad(aj.hzOjo[i]);
    almacen.guardar(aj);
    Serial.print(F("Bus "));
    Serial.print(b.nombre);
    Serial.println(F(": falla seguido a 1 MHz, queda en 400 kHz"));
  }
  if (antes != b.ok || b.ok) {
    Serial.print(F("Bus "));
    Serial.print(b.nombre);
    Serial.println(b.ok ? F(": reparado") : F(": no responde, reintento en 5 s"));
  }
  ojos.habilitar(busIzq.ok, busDer.ok);
}

// Cada 1 s pregunta si la pantalla responde; a la 2ª falla seguida (o tras un rescate
// del vigía) reinicia el bus. Un bus caído se reintenta cada 5 s.
void revisarBus(BusOjo &b) {
  if (b.ok && b.fallos < 2) {
    if (millis() - b.ultimaRevision < 1000) return;
    b.ultimaRevision = millis();
    if (pantallaResponde(b)) { b.fallos = 0; return; }
    if (++b.fallos < 2) return;
  } else if (!b.ok && millis() - b.ultimaRevision < 5000) {
    return;
  }
  repararBus(b);
}

void enviarOjo(BusOjo &b) {
  if (!b.ok) return;
  vigiaRescato = false;
  vigilarI2C(b.hw);
  b.pantalla.display();
  finVigilarI2C();
  if (vigiaRescato) b.fallos = 2;  // se repara en la próxima revisión
}

void enviarOjos() {
  diagPaso(P_OJOS_ENVIAR);
  enviarOjo(busIzq);
  enviarOjo(busDer);
}

// Contraste según el momento: dormido casi apagado, de noche bajo, de día normal
void aplicarContraste(BusOjo &b) {
  if (!b.ok) return;
  bool bajo = noche || visionOscuro;  // de noche o con la pieza a oscuras
  int16_t v = ojos.expresion() == DURMIENDO ? CONTRASTE_DURMIENDO : (bajo ? CONTRASTE_NOCHE : CONTRASTE_NORMAL);
  if (v == b.contraste) return;
  vigilarI2C(b.hw);
  b.pantalla.ssd1306_command(SSD1306_SETCONTRAST);
  b.pantalla.ssd1306_command((uint8_t)v);
  finVigilarI2C();
  b.contraste = v;
}

// ---- Utilidades I2C (diagnóstico) -------------------------------------------

bool hayDispositivoI2C(TwoWire &bus, uint8_t dir) {
  bus.beginTransmission(dir);
  return bus.endTransmission() == 0;
}

void escanearBus(TwoWire &bus, const __FlashStringHelper *nombre, uint8_t esperada) {
  Serial.print(F("Bus "));
  Serial.print(nombre);
  Serial.print(F(":"));
  int encontrados = 0;
  for (uint8_t dir = 1; dir < 127; dir++) {
    if (hayDispositivoI2C(bus, dir)) {
      Serial.print(F(" 0x"));
      Serial.print(dir, HEX);
      encontrados++;
    }
  }
  if (encontrados == 0) Serial.print(F(" (nada)"));
  Serial.println();
  if (!hayDispositivoI2C(bus, esperada)) {
    Serial.println(F("  -> No responde la pantalla. Revisa VDD, GND, SCK y SDA de ese ojo."));
  }
}

void escanearI2C() {
  if (busIzq.iniciado) escanearBus(WireIzq, F("ojo izquierdo (D6/D5)"), DIR_OJO_IZQ);
  else Serial.println(F("Bus ojo izquierdo (D6/D5): BLOQUEADO. Revisa SDA/SCL y VDD/GND."));
  if (busDer.iniciado) escanearBus(WireDer, F("ojo derecho (A4/A5)"), DIR_OJO_DER);
  else Serial.println(F("Bus ojo derecho (A4/A5): BLOQUEADO. Revisa SDA/SCL y VDD/GND."));
}

// ---- Hora y modo noche ------------------------------------------------------

void revisarHora() {
  if (modoRed != RED_OK) return;
  uint32_t espera = horaEpoch ? 6UL * 3600000UL : 10000UL;
  if (ultimaHora != 0 && millis() - ultimaHora < espera) return;
  ultimaHora = millis();
  unsigned long t = WiFi.getTime();  // 0 mientras el módulo no la ha sincronizado
  if (t > 1700000000UL) {
    horaEpoch = t;
    horaMillis = millis();
  }
}

// Hora UTC (segundos desde 1970), o 0 si aún no se sabe
uint32_t epochAhora() {
  return horaEpoch ? horaEpoch + (millis() - horaMillis) / 1000 : 0;
}

// Minuto del día en hora local (0..1439), o -1 si aún no se sabe la hora o la zona
int minutoDelDia() {
  if (!horaEpoch || !aj.zonaOk) return -1;
  int64_t t = (int64_t)horaEpoch + (millis() - horaMillis) / 1000 + (int32_t)aj.zonaMin * 60;
  return (int)((t / 60) % 1440);
}

bool esNoche() {
  int m = minutoDelDia();
  if (!aj.nocheOn || m < 0) return false;
  int h = m / 60, d = aj.nocheDesde, a = aj.nocheHasta;
  if (d == a) return false;
  return d < a ? (h >= d && h < a) : (h >= d || h < a);
}

void revisarNoche() {
  bool n = esNoche();
  if (n == noche) return;
  noche = n;
  sonido.setSilencio(n);
  boca.setNoche(n);
}

// ---- Mensajes en la pantalla (el usuario no tiene Monitor Serie) -------------

void actualizarLineaEstado() {
  char b[54];
  uint16_t col = BOCA_ALERTA;
  if (modoRed == RED_SIN_MODULO) {
    snprintf(b, sizeof(b), "No encuentro el modulo WiFi");
  } else if (modoRed == RED_CONFIG) {
    snprintf(b, sizeof(b), "Configuracion: WiFi %s", ssidAP);
  } else if (ventanaReset && millis() > 1500) {
    snprintf(b, sizeof(b), "Pulsa reset otra vez para configurar el WiFi");
  } else if (modoRed == RED_CONECTANDO) {
    if (intentosRed >= 2) snprintf(b, sizeof(b), "No logro conectarme a %s", aj.ssid);
    else { snprintf(b, sizeof(b), "Conectando a %s...", aj.ssid); col = BOCA_GRIS; }
  } else if (!busIzq.ok) {
    snprintf(b, sizeof(b), "El ojo izquierdo no responde: revisa su cable");
  } else if (!busDer.ok) {
    snprintf(b, sizeof(b), "El ojo derecho no responde: revisa su cable");
  } else {
    col = BOCA_GRIS;
    int m = minutoDelDia();
    IPAddress ip = WiFi.localIP();
    if (m >= 0) snprintf(b, sizeof(b), "%s.local  %d.%d.%d.%d  %02d:%02d", nombreRed, ip[0], ip[1], ip[2], ip[3], m / 60, m % 60);
    else snprintf(b, sizeof(b), "%s.local  %d.%d.%d.%d", nombreRed, ip[0], ip[1], ip[2], ip[3]);
    // Aviso de privacidad: la luz de la cámara está apagada, así que se avisa aquí
    if (visionActiva()) strncat(b, "  [camara]", sizeof(b) - strlen(b) - 1);
  }
  boca.setEstado(b, col);
}

// ---- Pantalla de la boca --------------------------------------------------

// Muestra el texto y lo "dice": una sílaba de zumbador por cada ~3 letras.
// La boca se abre cada vez que el zumbador suena.
uint16_t patronVoz[24];
void decir(const char *texto) {
  boca.mensaje(texto, BOCA_BLANCO, 10000);
  int silabas = constrain((int)strlen(texto) / 3, 2, 11);
  uint32_t total = 0;
  for (int i = 0; i < silabas; i++) {
    patronVoz[2 * i] = random(40, 100);                        // suena
    patronVoz[2 * i + 1] = random(60, 150);                    // pausa
    total += patronVoz[2 * i] + patronVoz[2 * i + 1];
  }
  patronVoz[2 * silabas - 1] = 0;  // termina tras la última sílaba
  ultimoCambio = ojos.cambios();
  sonido.reproducir(patronVoz);
  boca.hablar(total);
}

// Las 4 casillas de abajo rotan entre páginas (una casilla con dato propio no se toca):
//   1) Clima:     TEMPERATURA · HUMEDAD · PRESION · SENSACION      (8 s)
//   2) Más clima: PUNTO ROCIO · TENDENCIA · P. MAR / TEMP BMP · ALTITUD (si la dijiste) (5 s)
//   3) Sistema:   WIFI · FPS OJOS · HORA (o ENCENDIDO) · AVISOS    (5 s)
// Sin sensor de clima solo se muestra la de sistema.
#define MS_PAGINA_CLIMA 8000UL
#define MS_PAGINA_EXTRA 5000UL
#define MS_PAGINA_SISTEMA 5000UL

void datosSistema() {
  char v[12];
  if (modoRed == RED_CONFIG) strcpy(v, "CONFIG");
  else if (WiFi.status() != WL_CONNECTED) strcpy(v, "--");
  else snprintf(v, sizeof(v), "%lddB", (long)WiFi.RSSI());
  boca.datoInterno(0, "WIFI", v);

  snprintf(v, sizeof(v), "%d", (int)(ojos.fps() + 0.5f));
  boca.datoInterno(1, "FPS OJOS", v);

  int hm = minutoDelDia();
  if (hm >= 0) {
    snprintf(v, sizeof(v), "%02d:%02d", hm / 60, hm % 60);
    boca.datoInterno(2, "HORA", v);
  } else {
    uint32_t min = millis() / 60000UL;
    if (min < 24 * 60) snprintf(v, sizeof(v), "%02lu:%02lu", min / 60, min % 60);
    else snprintf(v, sizeof(v), "%lud%02luh", min / 1440, (min / 60) % 24);
    boca.datoInterno(2, "ENCENDIDO", v);
  }

  snprintf(v, sizeof(v), "%u", avisosRecibidos);
  boca.datoInterno(3, "AVISOS", v);
}

// Número con 0 o 1 decimal + sufijo. (En esta placa snprintf no formatea %f.)
void numero(char *v, size_t n, float x, uint8_t dec, const char *sufijo) {
  long m = lroundf(fabsf(x) * (dec ? 10 : 1));
  const char *signo = (x < 0 && m != 0) ? "-" : "";
  if (dec) snprintf(v, n, "%s%ld.%ld%s", signo, m / 10, m % 10, sufijo);
  else snprintf(v, n, "%s%ld%s", signo, m, sufijo);
}

// "27.1°C" (en la fuente de la pantalla, \xF8 es el símbolo de grado)
void textoTemp(char *v, size_t n, float t) { numero(v, n, t, 1, "\xF8" "C"); }

void datosClima() {
  char v[12];
  textoTemp(v, sizeof(v), clima.temperatura());
  boca.datoInterno(0, "TEMPERATURA", v);

  if (clima.hayHumedad()) numero(v, sizeof(v), clima.humedad(), 0, "%");
  else strcpy(v, "--");
  boca.datoInterno(1, "HUMEDAD", v);

  if (clima.hayPresion()) numero(v, sizeof(v), clima.presion(), 1, "");
  else strcpy(v, "--");
  boca.datoInterno(2, "PRESION hPa", v);

  if (clima.hayHumedad()) textoTemp(v, sizeof(v), clima.sensacion());
  else strcpy(v, "--");
  boca.datoInterno(3, "SENSACION", v);
}

void datosClimaExtra() {
  char v[12];
  if (clima.hayHumedad()) textoTemp(v, sizeof(v), clima.puntoRocio());
  else strcpy(v, "--");
  boca.datoInterno(0, "PUNTO ROCIO", v);

  // Flecha arriba/abajo (\x18 / \x19) y los hPa que cambió
  char nombre[14] = "TENDENCIA";
  if (clima.hayTendencia()) {
    float d = clima.tendencia();
    char flecha[2] = {d > 0.05f ? '\x18' : (d < -0.05f ? '\x19' : '='), '\0'};
    char num[8];
    numero(num, sizeof(num), fabsf(d), 1, "");
    snprintf(v, sizeof(v), "%s%s", flecha, num);
    uint16_t m = clima.minutosTendencia();
    if (m >= 60) snprintf(nombre, sizeof(nombre), "TEND. %uh", m / 60);
    else snprintf(nombre, sizeof(nombre), "TEND. %umin", m);
  } else {
    strcpy(v, "...");  // necesita al menos 10 minutos de datos
  }
  boca.datoInterno(1, nombre, v);

  // Con la altitud conocida se puede dar la presión a nivel del mar (la de los pronósticos)
  if (clima.hayPresion() && clima.altitudConocida()) {
    numero(v, sizeof(v), clima.presionMar(), 0, "");
    boca.datoInterno(2, "P. MAR hPa", v);
    numero(v, sizeof(v), clima.altitud(), 0, "m");
    boca.datoInterno(3, "ALTITUD", v);
  } else {
    if (clima.hayPresion()) textoTemp(v, sizeof(v), clima.tempBMP());
    else strcpy(v, "--");
    boca.datoInterno(2, "TEMP BMP280", v);
    snprintf(v, sizeof(v), "%u", avisosRecibidos);
    boca.datoInterno(3, "AVISOS", v);
  }
}

void actualizarDatos() {
  if (ultimosDatos != 0 && millis() - ultimosDatos < 1000) return;
  ultimosDatos = millis();
  if (!clima.ok()) { datosSistema(); return; }
  uint32_t t = millis() % (MS_PAGINA_CLIMA + MS_PAGINA_EXTRA + MS_PAGINA_SISTEMA);
  if (t < MS_PAGINA_CLIMA) datosClima();
  else if (t < MS_PAGINA_CLIMA + MS_PAGINA_EXTRA) datosClimaExtra();
  else datosSistema();
}

void actualizarBoca() {
  // Con el sonido apagado la boca igual "habla" mientras dura un /decir
  bool voz = sonido.activo() ? sonido.sonandoAhora() : (boca.hablando() && (millis() / 110) % 3 != 0);
  boca.actualizar(ojos.expresion(), voz, ojos.aviso());
  if (boca.tomarRemate()) ojos.expresionTemporal(RISA, 5000);  // el remate de un chiste: se ríe (y suena)
  actualizarDatos();
}

// ---- Ajustes ----------------------------------------------------------------

// Carga lo guardado y aplica a cada parte. Si la placa venía programada con un WiFi de
// taller (arduino_secrets.h), se usa la primera vez y se conserva el nombre "robotito".
void cargarAjustes() {
  bool guardado = almacen.begin() && almacen.cargar(aj);
  bool cambio = !guardado;
#if defined(SECRET_SSID)
  if (!aj.ssid[0] && strlen(SECRET_SSID) > 0) {
    strncpy(aj.ssid, SECRET_SSID, sizeof(aj.ssid) - 1);
    strncpy(aj.clave, SECRET_PASS, sizeof(aj.clave) - 1);
    if (!aj.nombre[0]) strcpy(aj.nombre, "robotito");
    cambio = true;
  }
#endif
  if (!aj.token[0]) { Identidad::nuevaLlave(aj.token); cambio = true; }
  if (strlen(aj.claveRed) != 10) { Identidad::nuevaClaveRed(aj.claveRed); cambio = true; }  // v2.8
  if (cambio) almacen.guardar(aj);

  char suf[5];
  Identidad::sufijo(suf);
  if (aj.nombre[0]) strncpy(nombreRed, aj.nombre, sizeof(nombreRed) - 1);
  else snprintf(nombreRed, sizeof(nombreRed), "robotito-%c%c%c%c", tolower(suf[0]), tolower(suf[1]), tolower(suf[2]), tolower(suf[3]));
  snprintf(ssidAP, sizeof(ssidAP), "Robotito-%s", suf);
  strcpy(claveAP, aj.claveRed);

  sonido.setActivo(aj.sonido);
  sonido.setVolumen(aj.volumen);
  boca.setBrillo(aj.brillo);
  pantallaIzq.setVelocidad(aj.hzOjo[0]);
  pantallaDer.setVelocidad(aj.hzOjo[1]);
  clima.setAltitudConocida(aj.altitud);
  clima.setAjuste(aj.tAjuste10 / 10.0f);

  Serial.print(F("Ajustes: "));
  Serial.println(almacen.ok() ? F("guardados en el modulo WiFi") : F("NO se pueden guardar (actualiza el firmware del modulo WiFi)"));
  Serial.print(F("Nombre: "));
  Serial.print(nombreRed);
  Serial.print(F(".local  |  WiFi propio: "));
  Serial.print(ssidAP);
  Serial.print(F("  clave: "));
  Serial.println(claveAP);
}

// ---- Programa principal ---------------------------------------------------

void alimentarPerro() { diag.alimentar(); }

void setup() {
  diag.begin(VERSION);
  Serial.begin(115200);
  sonido.begin(PIN_BUZZER);  // lo antes posible, para que no suene durante el arranque
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 1500) {}

  boca.begin();
  boca.setEstado("Robotito");
  boca.mensaje("\xADHola! Estoy despertando...", BOCA_BLANCO, 0);
  boca.actualizar(ESPERANDO, false);

  // Si una pantalla quedó trabada (p. ej. tras un reinicio del watchdog), aquí se destraba
  busIzq.ok = prepararBus(busIzq);
  busDer.ok = prepararBus(busDer);
  escanearI2C();

  // periphBegin=false: los buses ya están iniciados (y D5/D6 ya configurados)
  if (busIzq.ok) pantallaIzq.begin(SSD1306_SWITCHCAPVCC, DIR_OJO_IZQ, true, false);
  if (busDer.ok) pantallaDer.begin(SSD1306_SWITCHCAPVCC, DIR_OJO_DER, true, false);
  ojos.habilitar(busIzq.ok, busDer.ok);
#if ROTAR_PANTALLAS
  pantallaIzq.setRotation(2);
  pantallaDer.setRotation(2);
#endif

  // Los ojos aparecen de inmediato (abiertos y quietos mientras arranca lo demás)
  ojos.begin();
  ojos.dibujarYa();
  enviarOjos();

  if (WiFi.status() == WL_NO_MODULE) {
    modoRed = RED_SIN_MODULO;
    Serial.println(F("No se encontro el modulo WiFi (NINA)."));
  }
  cargarAjustes();
  if (almacen.ok()) historial.registrar(diag.previa());  // cómo terminó la vez anterior
  if (almacen.ok()) borrarOTAInconclusa();
  ojos.setEstilo(aj.estiloOjos);
  boca.setEstilo(aj.estiloOjos);
  randomSeed(Identidad::azar());

  if (busDer.ok) imuOk = imu.begin(WireDer);
  if (imuOk) imu.setEjes(aj.imuEjeX, aj.imuSignoX, aj.imuEjeY, aj.imuSignoY);
  Serial.println(imuOk ? F("Sensor de movimiento: OK") : F("Sensor de movimiento: no responde"));
  if (busDer.ok) climaOk = clima.begin(WireDer);
  clima.setAltitudConocida(aj.altitud);
  Serial.print(F("Sensor de clima: AHT20 "));
  Serial.print(clima.ahtOk() ? F("OK") : F("no responde"));
  Serial.print(F(", BMP280 "));
  Serial.println(clima.bmpOk() ? F("OK") : F("no responde"));

  WiFi.setFeedWatchdogFunc(alimentarPerro);
  if (modoRed != RED_SIN_MODULO) {
    if (diag.dobleReset() || !aj.ssid[0]) entrarConfig(0);  // sin WiFi guardado: a configurar
    else empezarConexion();
  }

  ojos.begin();
  boca.mensaje("");
  boca.pausarFrases(false);
  ultimoCambio = ojos.cambios();  // la expresión inicial no suena: suena el saludo
  sonido.reproducir(SND_HOLA);

  diag.imprimir(Serial);
  if (diag.huboCuelgue()) {
    char b[72];
    diag.mensajeCuelgue(b, sizeof(b));
    boca.mensaje(b, BOCA_ALERTA, 30000);
  }
  if (!almacen.ok()) boca.mensaje("No puedo guardar ajustes: actualiza el m\xA2" "dulo WiFi", BOCA_ALERTA, 20000);
  diag.activarWatchdog();
}

// Suena el patrón de la expresión cada vez que cambia (también en secuencias)
void sonarCambios() {
  if (ojos.cambios() == ultimoCambio) return;
  ultimoCambio = ojos.cambios();
  sonido.reproducir(SONIDOS_EXPRESION[ojos.expresion()]);
}

// Sacudir, inclinar, quedarse quieto o despertar al moverlo
void reaccionarMovimiento() {
  if (!imuOk || !busDer.ok) return;
  vigiaRescato = false;
  vigilarI2C(SERCOM4);
  imu.actualizar();
  finVigilarI2C();
  if (vigiaRescato) busDer.fallos = 2;

  // Lo botan: K.O. · un golpe: se asusta · lo sacuden: se marea, y si insisten (3 veces en
  // 20 s) se enoja
  if (imu.caida()) {
    ojos.expresionTemporal(KO, 4000);
    boca.mensaje("\xAD" "Ay! Me ca\xA1", BOCA_BLANCO, 4000);
    return;
  }
  if (imu.golpe()) {
    ojos.expresionTemporal(ASUSTADO, 2500);
    return;
  }
  if (imu.sacudida()) {
    static uint32_t sacudidas[3] = {0, 0, 0};
    sacudidas[0] = sacudidas[1]; sacudidas[1] = sacudidas[2]; sacudidas[2] = millis();
    if (sacudidas[0] && millis() - sacudidas[0] < 20000) {
      ojos.expresionTemporal(ENOJADO, 4000);
      boca.mensaje("\xAD" "Ya basta! \xADMe mareas!", rgb565(255, 60, 40), 4000);
      sacudidas[0] = sacudidas[1] = sacudidas[2] = 0;
    } else {
      ojos.expresionTemporal(MAREADO, 3500);
    }
    return;
  }

  // Inclinar: mira hacia el lado que queda más abajo (~20° = mirada completa)
  // (no mientras hay un aviso o un QR: ahí los ojos miran la pantalla de la boca)
  float ix = imu.inclX(), iy = imu.inclY();
  // (tampoco mientras la cámara ve una cara: ahí manda la cara)
  if (ojos.aviso() == AVISO_NINGUNO && !boca.hayEspecial() && !caraReciente(1500) &&
      (fabsf(ix) > 0.12f || fabsf(iy) > 0.12f)) {
    ojos.mirar(ix / 0.34f, iy / 0.34f, 300);
  }

  uint32_t quieto = imu.msQuieto();
  if (ojos.expresion() == DURMIENDO && !ojos.ocupado()) {
    if (quieto < 60) ojos.iniciarSecuencia("despertar", 1);  // lo movieron: despierta
  } else if (ojos.expresion() == ESPERANDO && !ojos.ocupado() && !ojos.autoModo() &&
             modoRed != RED_CONFIG && !boca.hayEspecial() &&
             quieto > SEGUNDOS_PARA_DORMIR * 1000UL &&
             millis() - ultimaOrden > SEGUNDOS_PARA_DORMIR * 1000UL &&
             !caraReciente(10000)) {  // no se duerme mientras la cámara te ve
    ojos.setExpresion(DURMIENDO);
  }
}

void actualizarClima() {
  if (!climaOk || !busDer.ok) return;
  vigiaRescato = false;
  vigilarI2C(SERCOM4);
  clima.actualizar();
  finVigilarI2C();
  if (vigiaRescato) busDer.fallos = 2;
}

// Aburrido: despierto, la cámara te ve y no pasa nada (sin órdenes ni avisos) hace 20 min.
// Sin cámara no se aburre: se duerme como siempre.
void revisarAburrido() {
  static uint32_t ultimo = 0;
  const uint32_t MS_ABURRIDO = 20UL * 60 * 1000;
  if (noche || ojos.expresion() != ESPERANDO || ojos.ocupado() || ojos.autoModo() ||
      ojos.aviso() != AVISO_NINGUNO || boca.hayEspecial() || !caraReciente(10000)) return;
  uint32_t now = millis();
  if (now - ultimaOrden < MS_ABURRIDO || (ultimo && now - ultimo < MS_ABURRIDO)) return;
  ultimo = now;
  ojos.expresionTemporal(ABURRIDO, 8000);
}

// No entendió una orden (expresión, secuencia o aviso que no existe, JSON inválido): se confunde
void noEntiendo() {
  static uint32_t ultimo = 0;
  if (noche || ojos.aviso() != AVISO_NINGUNO || boca.hayEspecial() || millis() - ultimo < 5000) return;
  ultimo = millis();
  ojos.expresionTemporal(CONFUNDIDO, 2500);
}

// Avisa y pone la cara del aviso. Con 3 errores en 30 min, en vez de triste se pone a llorar.
void avisarConCara(Aviso a, uint32_t ms) {
  ojos.avisar(a, ms);
  if (a != AVISO_ERROR) return;
  static uint32_t errores[3] = {0, 0, 0};
  errores[0] = errores[1]; errores[1] = errores[2]; errores[2] = millis();
  if (errores[0] && millis() - errores[0] < 30UL * 60 * 1000) ojos.expresionTemporal(LLORANDO, ms);
}

// Tareas que bastan una vez por segundo
void cadaSegundo() {
  if (millis() - ultimoSegundo < 1000) return;
  ultimoSegundo = millis();
  diag.tic(epochAhora(), memoriaLibre());
  static uint8_t cuentaRssi = 0;
  if (modoRed == RED_OK && ++cuentaRssi >= 10) { cuentaRssi = 0; diag.anotarRssi(WiFi.RSSI()); }
  if (ventanaReset && millis() > 6000) { ventanaReset = false; diag.cerrarVentana(); }
  revisarHora();
  revisarNoche();
  vencerVision();
  revisarReacciones();
  revisarAburrido();
  actualizarLineaEstado();
  revisarCodigos();
  if (qrUrl.vencio(millis())) { boca.quitarEspecial(); boca.mensaje(""); }
  // Mientras se muestra un QR, los ojos lo miran
  if (boca.hayEspecial() && ojos.aviso() == AVISO_NINGUNO) ojos.mirar(0.0f, 1.0f, 1500);
}

void loop() {
  diag.alimentar();
  diagPaso(P_MOVIMIENTO); reaccionarMovimiento();
  diagPaso(P_CLIMA);      actualizarClima();
  diagPaso(P_OJOS);       if (ojos.actualizar()) enviarOjos();
  diagPaso(P_BUSES);
  revisarBus(busIzq);
  revisarBus(busDer);
  aplicarContraste(busIzq);
  aplicarContraste(busDer);
  diagPaso(P_SONAR);      sonarCambios();
  diagPaso(P_SONIDO);     sonido.actualizar();
  diagPaso(P_BOCA);       actualizarBoca();
  diagPaso(P_CLIENTE);    atenderCliente();
  diagPaso(P_VISION);     revisarVision();
  diagPaso(P_WIFI);       revisarRed();
  diagPaso(P_MQTT);       revisarMqtt();
  diagPaso(P_SEGUNDO);    cadaSegundo();
  if (reinicio.vencio(millis())) diag.reiniciar(motivoReinicio);
}
