// Cámara de Robotito — Programa base del ESP32-CAM (AI-Thinker, sensor OV3660 u OV2640)
//
// - Se conecta a la misma red WiFi que Robotito (arduino_secrets.h)
// - Actualización por WiFi (OTA): desde la 2.ª vez no hacen falta cables
// - http://robotito-cam.local        -> página con el video en vivo
// - http://robotito-cam.local/foto   -> una foto JPEG
// - http://robotito-cam.local:81/stream -> video MJPEG
// - http://robotito-cam.local/estado -> JSON (IP, señal, memoria y luz de la pieza)
//
// Privacidad (es una cámara en la casa de alguien):
// - Todo pide usuario "robotito" y la clave de ESTA cámara, también la actualización por
//   WiFi. La clave se inventa al azar la primera vez y queda guardada; se ve por el puerto
//   serie al encender (115200). Para fijar una propia: #define SECRET_CAM_CLAVE "..." en
//   arduino_secrets.h (para inventar otra al azar: Herramientas → Erase All Flash al cargar).
// - Mientras alguien ve el video, el LED de flash queda encendido suave: se nota que
//   están mirando (si BRILLO_MIRANDO > 0; ahora está en 0, sin luz).
//
// Placa en Arduino: "AI Thinker ESP32-CAM", con el esquema de memoria "Minimal SPIFFS"
// (el que trae por defecto, "Huge APP", no deja espacio para actualizar por WiFi).
// La 1.ª carga va por el micro-USB de la plaquita ESP32-CAM-MB (ver README).

#include <WiFi.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include "esp_camera.h"
#include "esp_http_server.h"
#include "esp_random.h"
#include "mbedtls/base64.h"
#include <Preferences.h>
#include "arduino_secrets.h"

#define NOMBRE_RED "robotito-cam"   // -> robotito-cam.local
#define PIN_FLASH 4
#define PIN_LED_ROJO 33             // LED rojo de la placa (se enciende con LOW)
#define USUARIO "robotito"
#define BRILLO_MIRANDO 0            // 0-255: luz suave del flash mientras alguien ve el video (0 = sin luz)
#define CANAL_FLASH 2               // canal LEDC: el 0 (timer 0) lo usa el reloj de la cámara

// Pines de la cámara en la placa AI-Thinker
#define PWDN_GPIO_NUM 32
#define RESET_GPIO_NUM -1
#define XCLK_GPIO_NUM 0
#define SIOD_GPIO_NUM 26
#define SIOC_GPIO_NUM 27
#define Y9_GPIO_NUM 35
#define Y8_GPIO_NUM 34
#define Y7_GPIO_NUM 39
#define Y6_GPIO_NUM 36
#define Y5_GPIO_NUM 21
#define Y4_GPIO_NUM 19
#define Y3_GPIO_NUM 18
#define Y2_GPIO_NUM 5
#define VSYNC_GPIO_NUM 25
#define HREF_GPIO_NUM 23
#define PCLK_GPIO_NUM 22

httpd_handle_t servidor = nullptr, servidorVideo = nullptr;
bool camaraOk = false;
char clave[17];                 // clave de esta cámara
char autorizacionEsperada[64];  // "Basic " + base64("robotito:clave")
char llaveVideo[17];            // llave de un solo encendido para el video (puerto 81)
volatile int mirando = 0;       // cuántos ven el video ahora

// ---- Clave y luz de "están mirando" -----------------------------------------

void azarTexto(char *out, int n) {
  static const char L[] = "abcdefghjkmnpqrstuvwxyz23456789";  // sin 0/o ni 1/l
  for (int i = 0; i < n; i++) out[i] = L[esp_random() % (sizeof(L) - 1)];
  out[n] = '\0';
}

void prepararClave() {
#ifdef SECRET_CAM_CLAVE
  strncpy(clave, SECRET_CAM_CLAVE, sizeof(clave) - 1);
#else
  Preferences prefs;
  prefs.begin("camara", false);
  if (prefs.getString("clave", clave, sizeof(clave)) == 0 || strlen(clave) < 8) {
    azarTexto(clave, 10);
    prefs.putString("clave", clave);
  }
  prefs.end();
#endif
  char par[40];
  snprintf(par, sizeof(par), USUARIO ":%s", clave);
  size_t n = 0;
  strcpy(autorizacionEsperada, "Basic ");
  mbedtls_base64_encode((unsigned char *)autorizacionEsperada + 6, sizeof(autorizacionEsperada) - 6, &n,
                        (const unsigned char *)par, strlen(par));
  azarTexto(llaveVideo, 16);
}

bool igualSeguro(const char *a, const char *b) {  // compara sin delatar dónde difiere
  size_t la = strlen(a), lb = strlen(b);
  uint8_t d = la != lb;
  for (size_t i = 0; i < la && i < lb; i++) d |= a[i] ^ b[i];
  return d == 0;
}

// true si la petición trae la clave (o la llave del video, para el puerto 81)
bool autorizado(httpd_req_t *r, bool aceptaLlave) {
  char h[80];
  if (httpd_req_get_hdr_value_str(r, "Authorization", h, sizeof(h)) == ESP_OK && igualSeguro(h, autorizacionEsperada))
    return true;
  if (aceptaLlave) {
    char q[64], k[24];
    if (httpd_req_get_url_query_str(r, q, sizeof(q)) == ESP_OK && httpd_query_key_value(q, "k", k, sizeof(k)) == ESP_OK &&
        igualSeguro(k, llaveVideo))
      return true;
  }
  httpd_resp_set_status(r, "401 Unauthorized");
  httpd_resp_set_hdr(r, "WWW-Authenticate", "Basic realm=\"Robotito cam\", charset=\"UTF-8\"");
  httpd_resp_send(r, "Falta la clave de la camara", HTTPD_RESP_USE_STRLEN);
  return false;
}

void luzMirando() {
  ledcWrite(PIN_FLASH, mirando > 0 ? BRILLO_MIRANDO : 0);
}

bool iniciarCamara() {
  camera_config_t c = {};
  c.ledc_channel = LEDC_CHANNEL_0;
  c.ledc_timer = LEDC_TIMER_0;
  c.pin_d0 = Y2_GPIO_NUM; c.pin_d1 = Y3_GPIO_NUM; c.pin_d2 = Y4_GPIO_NUM; c.pin_d3 = Y5_GPIO_NUM;
  c.pin_d4 = Y6_GPIO_NUM; c.pin_d5 = Y7_GPIO_NUM; c.pin_d6 = Y8_GPIO_NUM; c.pin_d7 = Y9_GPIO_NUM;
  c.pin_xclk = XCLK_GPIO_NUM; c.pin_pclk = PCLK_GPIO_NUM; c.pin_vsync = VSYNC_GPIO_NUM;
  c.pin_href = HREF_GPIO_NUM; c.pin_sccb_sda = SIOD_GPIO_NUM; c.pin_sccb_scl = SIOC_GPIO_NUM;
  c.pin_pwdn = PWDN_GPIO_NUM; c.pin_reset = RESET_GPIO_NUM;
  c.xclk_freq_hz = 20000000;
  c.pixel_format = PIXFORMAT_JPEG;
  c.frame_size = FRAMESIZE_VGA;      // 640x480
  c.jpeg_quality = 12;               // 10 = mejor calidad, 63 = peor
  c.fb_count = psramFound() ? 3 : 1;   // varios espectadores pueden tener un cuadro a la vez
  c.fb_location = psramFound() ? CAMERA_FB_IN_PSRAM : CAMERA_FB_IN_DRAM;
  c.grab_mode = CAMERA_GRAB_LATEST;
  esp_err_t err = esp_camera_init(&c);
  if (err != ESP_OK) {
    Serial.printf("Camara: error 0x%x (revisa la cinta de la camara)\n", err);
    return false;
  }
  // La cámara va montada de cabeza: el sensor gira la imagen 180° (video, fotos y el Mac)
  sensor_t *s = esp_camera_sensor_get();
  if (s) {
    s->set_vflip(s, 1);
    s->set_hmirror(s, 1);
  }
  return true;
}

// ---- Servidor web ---------------------------------------------------------

static const char PAGINA[] = R"HTML(<!doctype html><html lang="es"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Robotito cam</title>
<style>body{margin:0;background:#101514;color:#e6eceb;font-family:system-ui;display:grid;place-items:center;min-height:100vh;gap:12px}
img{max-width:100%;border-radius:12px}a{color:#4fd1c5}</style></head><body>
<h2>Lo que ve Robotito</h2><img id="v" alt="video de la camara"><p><a href="/foto">Tomar foto</a></p>
<p style="color:#8a9693;font-size:13px">La luz de la cámara está apagada.</p>
<script>document.getElementById('v').src='http://'+location.hostname+':81/stream?k=%LLAVE%'</script></body></html>)HTML";

esp_err_t enviarPagina(httpd_req_t *r) {
  if (!autorizado(r, false)) return ESP_OK;
  // La página lleva la llave del video: el navegador no reenvía la clave al puerto 81
  static char pagina[sizeof(PAGINA) + 20];
  const char *marca = strstr(PAGINA, "%LLAVE%");
  size_t antes = marca - PAGINA;
  memcpy(pagina, PAGINA, antes);
  strcpy(pagina + antes, llaveVideo);
  strcat(pagina, marca + 7);
  httpd_resp_set_type(r, "text/html; charset=utf-8");
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  return httpd_resp_send(r, pagina, HTTPD_RESP_USE_STRLEN);
}

esp_err_t enviarFoto(httpd_req_t *r) {
  if (!autorizado(r, false)) return ESP_OK;   // la llave en la URL solo sirve para el video
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) { httpd_resp_send_500(r); return ESP_FAIL; }
  httpd_resp_set_type(r, "image/jpeg");
  esp_err_t res = httpd_resp_send(r, (const char *)fb->buf, fb->len);
  esp_camera_fb_return(fb);
  return res;
}

// Luz de la pieza: con poca luz, la exposición automática del sensor se alarga y sube la
// ganancia. exposicion × ganancia es más chico con más luz → luz = 0 (oscuro) .. 100 (mucha).
// La placa trae un OV3660 (registros de 16 bits); también se deja el OV2640, el más común.
void medirLuz(int &exposicion, int &ganancia16, int &luz) {
  exposicion = ganancia16 = luz = -1;
  sensor_t *s = camaraOk ? esp_camera_sensor_get() : nullptr;
  if (!s || !s->get_reg) return;
  if (s->id.PID == OV3660_PID) {
    // AEC 0x3500-0x3502 (en 1/16 de línea) · ganancia 0x350A-0x350B (en 1/16)
    int e0 = s->get_reg(s, 0x3500, 0xFF), e1 = s->get_reg(s, 0x3501, 0xFF), e2 = s->get_reg(s, 0x3502, 0xFF);
    int g0 = s->get_reg(s, 0x350A, 0xFF), g1 = s->get_reg(s, 0x350B, 0xFF);
    if (e0 < 0 || e1 < 0 || e2 < 0 || g0 < 0 || g1 < 0) return;
    exposicion = (((e0 & 0x0F) << 16) | (e1 << 8) | e2) >> 4;
    ganancia16 = max(16, ((g0 & 0x03) << 8) | g1);
  } else if (s->id.PID == OV2640_PID) {
    // banco "sensor" = 0x100: AEC = 0x45[5:0] 0x10 0x04[1:0] · GAIN = 0x00
    int r45 = s->get_reg(s, 0x145, 0x3F), r10 = s->get_reg(s, 0x110, 0xFF), r04 = s->get_reg(s, 0x104, 0x03);
    int g = s->get_reg(s, 0x100, 0xFF);
    if (r45 < 0 || r10 < 0 || r04 < 0 || g < 0) return;
    exposicion = (r45 << 10) | (r10 << 2) | r04;
    ganancia16 = (16 + (g & 0x0F)) << __builtin_popcount(g & 0xF0);
  } else {
    return;
  }
  float e = max(1.0f, (float)exposicion * ganancia16 / 16.0f);
  luz = constrain((int)(100.0f - 100.0f * log2f(e) / 15.0f), 0, 100);  // 2^15 ≈ lo más oscuro
}

esp_err_t enviarEstado(httpd_req_t *r) {
  if (!autorizado(r, false)) return ESP_OK;
  int expo, gan16, luz;
  medirLuz(expo, gan16, luz);
  char b[300];
  snprintf(b, sizeof(b), "{\"ip\":\"%s\",\"rssi\":%d,\"camara\":%s,\"mirando\":%d,\"psram\":%u,\"heap\":%u,\"segundos\":%lu,"
           "\"exposicion\":%d,\"ganancia\":%.2f,\"luz\":%d}",
           WiFi.localIP().toString().c_str(), WiFi.RSSI(), camaraOk ? "true" : "false", mirando,
           (unsigned)ESP.getFreePsram(), (unsigned)ESP.getFreeHeap(), millis() / 1000,
           expo, gan16 / 16.0f, luz);
  httpd_resp_set_type(r, "application/json");
  return httpd_resp_send(r, b, HTTPD_RESP_USE_STRLEN);
}

// Diagnóstico: lee un registro del sensor. /reg?r=266 (0x10A = identificador, banco sensor)
esp_err_t leerRegistro(httpd_req_t *r) {
  if (!autorizado(r, false)) return ESP_OK;
  char q[32], v[12], b[64];
  int reg = -1;
  if (httpd_req_get_url_query_str(r, q, sizeof(q)) == ESP_OK && httpd_query_key_value(q, "r", v, sizeof(v)) == ESP_OK)
    reg = strtol(v, nullptr, 0);
  sensor_t *s = esp_camera_sensor_get();
  int val = (s && reg >= 0) ? s->get_reg(s, reg, 0xFF) : -1;
  snprintf(b, sizeof(b), "{\"r\":%d,\"v\":%d,\"pid\":%d}", reg, val, s ? s->id.PID : -1);
  httpd_resp_set_type(r, "application/json");
  return httpd_resp_send(r, b, HTTPD_RESP_USE_STRLEN);
}

// Video MJPEG: una foto tras otra en la misma respuesta. Cada espectador tiene su propia tarea
// (el servidor web atiende de a una petición: sin esto, un segundo espectador, como el Mac
// buscando caras mientras tú miras en el navegador, quedaba esperando).
static const int MAX_ESPECTADORES = 3;

void tareaVideo(void *arg) {
  httpd_req_t *r = (httpd_req_t *)arg;
  static const char *TIPO = "multipart/x-mixed-replace;boundary=cuadro";
  httpd_resp_set_type(r, TIPO);
  char cab[80];
  esp_err_t res = ESP_OK;
  while (res == ESP_OK) {
    camera_fb_t *fb = esp_camera_fb_get();
    if (!fb) { res = ESP_FAIL; break; }
    int n = snprintf(cab, sizeof(cab), "\r\n--cuadro\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n", fb->len);
    res = httpd_resp_send_chunk(r, cab, n);
    if (res == ESP_OK) res = httpd_resp_send_chunk(r, (const char *)fb->buf, fb->len);
    esp_camera_fb_return(fb);  // si falló, el espectador se desconectó
  }
  mirando--;
  luzMirando();
  httpd_req_async_handler_complete(r);
  vTaskDelete(nullptr);
}

esp_err_t enviarVideo(httpd_req_t *r) {
  if (!autorizado(r, true)) return ESP_OK;
  if (mirando >= MAX_ESPECTADORES) {
    httpd_resp_set_status(r, "503 Service Unavailable");
    return httpd_resp_send(r, "Demasiados mirando el video", HTTPD_RESP_USE_STRLEN);
  }
  httpd_req_t *copia = nullptr;
  if (httpd_req_async_handler_begin(r, &copia) != ESP_OK) return ESP_FAIL;
  mirando++;
  luzMirando();
  // En el núcleo 1: en el 0 corre el WiFi, y con el video ahí la tarea del WiFi (ppTask) se caía
  // con LoadProhibited cada ~15 s mientras la visión miraba (#89).
  if (xTaskCreatePinnedToCore(tareaVideo, "video", 4096, copia, 5, nullptr, 1) != pdPASS) {
    mirando--;
    luzMirando();
    httpd_req_async_handler_complete(copia);
    return ESP_FAIL;
  }
  return ESP_OK;
}

void iniciarServidor() {
  httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
  cfg.server_port = 80;
  if (httpd_start(&servidor, &cfg) == ESP_OK) {
    httpd_uri_t p = {"/", HTTP_GET, enviarPagina, nullptr};
    httpd_uri_t f = {"/foto", HTTP_GET, enviarFoto, nullptr};
    httpd_uri_t e = {"/estado", HTTP_GET, enviarEstado, nullptr};
    httpd_register_uri_handler(servidor, &p);
    httpd_register_uri_handler(servidor, &f);
    httpd_register_uri_handler(servidor, &e);
    httpd_uri_t g = {"/reg", HTTP_GET, leerRegistro, nullptr};
    httpd_register_uri_handler(servidor, &g);
  }
  // El video va en otro puerto para que no bloquee las demás páginas
  cfg.server_port = 81;
  cfg.ctrl_port += 1;
  cfg.lru_purge_enable = true;  // si se acaban las conexiones, cierra la más vieja
  if (httpd_start(&servidorVideo, &cfg) == ESP_OK) {
    httpd_uri_t v = {"/stream", HTTP_GET, enviarVideo, nullptr};
    httpd_register_uri_handler(servidorVideo, &v);
  }
}

// ---- WiFi y actualización por WiFi -----------------------------------------

void conectarWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(NOMBRE_RED);
  WiFi.setSleep(false);  // respuestas más rápidas
  WiFi.begin(SECRET_SSID, SECRET_PASS);
  Serial.print("Conectando a " SECRET_SSID);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) {
    delay(300);
    Serial.print('.');
    digitalWrite(PIN_LED_ROJO, !digitalRead(PIN_LED_ROJO));  // parpadea mientras conecta
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    digitalWrite(PIN_LED_ROJO, HIGH);  // apagado: conectado
    Serial.print("Conectado. IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("No se pudo conectar al WiFi; reintento en 10 s");
  }
}

void iniciarOTA() {
  ArduinoOTA.setHostname(NOMBRE_RED);
  ArduinoOTA.setPassword(clave);  // sin la clave nadie puede cambiarle el programa
  ArduinoOTA.onStart([]() { Serial.println("Actualizando por WiFi..."); });
  ArduinoOTA.onEnd([]() { Serial.println("Listo, reiniciando"); });
  ArduinoOTA.onError([](ota_error_t e) { Serial.printf("Error OTA %u\n", e); });
  ArduinoOTA.begin();  // también anuncia robotito-cam.local
  MDNS.addService("http", "tcp", 80);
}

void setup() {
  pinMode(PIN_FLASH, OUTPUT);
  digitalWrite(PIN_FLASH, LOW);  // flash apagado
  pinMode(PIN_LED_ROJO, OUTPUT);
  digitalWrite(PIN_LED_ROJO, HIGH);
  Serial.begin(115200);
  Serial.println("\nCamara de Robotito");
  prepararClave();

  camaraOk = iniciarCamara();
  Serial.println(camaraOk ? "Camara: OK" : "Camara: no responde");
  ledcAttachChannel(PIN_FLASH, 5000, 8, CANAL_FLASH);  // luz suave = "están mirando"
  ledcWrite(PIN_FLASH, 0);

  conectarWiFi();
  iniciarOTA();
  iniciarServidor();
  Serial.println("Abre http://" NOMBRE_RED ".local");
  Serial.printf("Usuario: " USUARIO "   Clave: %s\n", clave);
}

void loop() {
  ArduinoOTA.handle();
  static uint32_t ultimo = 0;
  if (WiFi.status() != WL_CONNECTED && millis() - ultimo > 10000) {
    ultimo = millis();
    WiFi.disconnect();
    WiFi.begin(SECRET_SSID, SECRET_PASS);
  }
  delay(2);
}
