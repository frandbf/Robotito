// Web.ino — Servidor HTTP: página, emparejamiento, API, ajustes y actualización por WiFi
//
// Seguridad: todas las rutas, menos la página y el emparejamiento, piden la llave del
// Robotito (cabecera "X-Robotito-Token" o parámetro k=). Se obtiene escribiendo el código
// de 6 dígitos que aparece en la pantalla (prueba de que tienes al robot enfrente).
// No hay "Access-Control-Allow-Origin: *": una página web cualquiera no puede usarlo.
//
// API (con la llave):
//   GET /e/<expresion>         -> cambia la expresión (esperando, pensando, durmiendo, ...)
//   GET /s/<secuencia>         -> secuencia animada (idea, despertar, alrededor, enamorarse)
//   GET /mirar?x=-1..1&y=-1..1 -> mira hacia un punto por unos segundos
//   GET /parpadear             -> parpadeo inmediato
//   GET /auto?on=1|0           -> cambia de expresión sola cada pocos segundos
//   GET /n/<tipo>?t=..&a=App   -> aviso (email, slack, mensaje, campana, claude); a = nombre de la app
//   POST /n/<tipo>?..&ic=96    -> igual, con el ícono de la app en el cuerpo (96x96 RGB565 little-endian)
//   GET /n/fin                 -> quita el aviso
//   POST /alerta  {"tipo":"error","mensaje":"..","submensaje":"..","origen":"Make","duracion":60}
//                              -> alerta animada (info, success, warning, error). Acepta además la
//                                 llave de alertas, que no sirve para nada más (ver /alerta/token)
//   GET /alerta/token[?nuevo=1] -> la llave de alertas (la crea, o una nueva, si se pide)
//   GET /vision/token[?nuevo=1] -> la llave de la visión del Mac: solo UDP, /reaccion y /e/durmiendo
//   POST /chiste  {"pregunta":"..","remate":".."}   (llave normal; lo manda el Mac)
//                                 -> la pregunta, y cuando terminó de pasar, el remate y una risa.
//                                    409 si hay una alerta, otro chiste o es de noche
//   GET /reaccion?e=feliz&ms=3000&t=Hola&mx=..&my=..&pausa=..  -> reacción a lo que ve la cámara
//                                 (la manda mac/robotito-vision; ver Vision.ino). 409 si está ocupado
//   GET /m?t=texto&ms=10000    -> mensaje en la pantalla de la boca (ms=0: fijo; sin t: lo borra)
//   GET /decir?t=texto         -> lo muestra y la boca "habla" con el zumbador
//   GET /dato?k=1..4&n=CPU&v=37%25 -> métrica propia en la casilla k (sin n ni v: vuelve la normal)
//   GET /sonido?on=1|0&vol=0..100, /brillo?v=0..100
//   GET /estado, /clima, /i2c, /imu, /diag   -> JSON
//   GET /historial[?borrar=1]  -> últimos 20 reinicios (causa, paso, hora, memoria, WiFi)
//   GET /ajustes[?nombre=..&noche=1&desde=22&hasta=8&alt=100&estilo=0|1]  -> lee o cambia ajustes (estilo de ojos: 0 clásico, 1 dibujo)
//       reacciones: rc/rw/rs=0|1 (clima, WiFi, sonido) tf/ti1/ti2/tc=°C (frío, ideal desde/hasta, calor)
//       hs/hh=% (seca, húmeda) ta=°C (corrección del sensor, ej. -1.5)
//   GET /probar?r=frio  -> muestra una reacción al tiro (frio, ideal, calor, almuerzo, seca, humeda,
//       quieto, wifi_regular, wifi_mala, wifi_muy_mala, wifi_buena, sin_wifi)
//   GET /hora?tz=-180          -> diferencia con UTC en minutos (la página la manda sola)
//   GET /imu/calibrar, /imu/eje?paso=x|y   -> posición de reposo y asistente de ejes
//   POST /ota                  -> nuevo programa (.bin exportado, con SNU) en el cuerpo
//   GET /confirmar (muestra un código) · /confirmar?codigo= (abre 60 s para /ota u /olvidar, #4)
//   GET /wifi/cambiar, /reiniciar
// Sin llave: GET / · /hola · /emparejar/pedir · /emparejar?pin=123456

bool irAConfig = false;  // tras responder, entra al modo configuración

// Lo que le queda a malloc: de donde termina la memoria dinámica hasta su tope (_sbrk en
// Diagnostico.h). La pila va aparte, arriba del bloque del diagnóstico. #40
extern "C" char *sbrk(int i);
int memoriaLibre() {
  return reinterpret_cast<char *>(DIR_DIAG) - sbrk(0);
}

// ---- Lectura de la petición (sin String: nada de memoria fragmentada) --------

bool empiezaCon(const char *s, const char *prefijo) {
  while (*prefijo) {
    if (tolower(*s++) != *prefijo++) return false;
  }
  return true;
}

// Tras responder un error sin leer el cuerpo (401, 413...), lo que quedó por llegar se lee y se
// bota antes de cerrar: si no, el módulo corta con un RST y el cliente ve "se cortó la conexión"
// en vez del error (#7). Con tope: hasta 32 KB o 2 s, y 200 ms sin datos bastan para terminar.
void descartarCuerpo(WiFiClient &c) {
  uint8_t basura[64];
  long total = 0;
  Plazo limite;
  limite.empezar(millis(), 2000);
  uint32_t ultimo = millis();
  while (total < 32768 && limite.corre(millis()) && millis() - ultimo < 200 && c.connected()) {
    diag.alimentar();
    int n = c.available() ? c.read(basura, sizeof(basura)) : 0;
    if (n > 0) { total += n; ultimo = millis(); }
  }
}

bool leerPeticion(WiFiClient &c, Peticion &p) {
  memset(&p, 0, sizeof(p));
  char linea[300];
  size_t n = 0;
  bool primera = true, recortada = false;
  Plazo limite;  // un cliente lento no congela los ojos más que esto
  limite.empezar(millis(), 700);
  while (c.connected() && limite.corre(millis())) {
    if (!c.available()) continue;
    char ch = c.read();
    if (ch == '\r') continue;
    if (ch != '\n') {
      if (n < sizeof(linea) - 1) linea[n++] = ch;
      else recortada = true;
      continue;
    }
    linea[n] = '\0';
    if (primera) {
      // "GET /ruta?query HTTP/1.1". Si no cupo, falta el final: se responde 414 sin atenderla
      char *s1 = strchr(linea, ' ');
      char *s2 = s1 ? strchr(s1 + 1, ' ') : nullptr;
      if (!s1 || (!s2 && !recortada)) return false;
      *s1 = '\0';
      if (s2) *s2 = '\0';
      strncpy(p.metodo, linea, sizeof(p.metodo) - 1);
      char *q = strchr(s1 + 1, '?');
      if (q) {
        *q = '\0';
        strncpy(p.query, q + 1, sizeof(p.query) - 1);
        if (strlen(q + 1) >= sizeof(p.query)) recortada = true;
      }
      strncpy(p.ruta, s1 + 1, sizeof(p.ruta) - 1);
      if (strlen(s1 + 1) >= sizeof(p.ruta)) recortada = true;
      p.larga = recortada;
      primera = false;
    } else if (n == 0) {
      return true;  // línea vacía: terminaron las cabeceras
    } else if (empiezaCon(linea, "content-length:")) {
      p.largo = atol(linea + 15);
    } else if (empiezaCon(linea, "x-robotito-token:")) {
      const char *v = linea + 17;
      while (*v == ' ') v++;
      strncpy(p.token, v, sizeof(p.token) - 1);
    }
    n = 0;
  }
  return !primera;
}

// v con dec decimales en el JSON. NaN o infinito: null (para que el JSON siga siendo válido).
void decimal(Print &p, float v, uint8_t dec) {
  if (isnan(v) || isinf(v)) { p.print(F("null")); return; }
  char b[16];
  aDecimal(b, sizeof(b), v, dec);
  p.print(b);
}

void utf8ACP437(const char *b, char *out, size_t max);

// ---- Respuestas ---------------------------------------------------------------

int codigoRespondido = 0;  // el de la última respuesta: si fue un error, el cuerpo quedó sin leer

void cabeceras(WiFiClient &c, int codigo, const char *tipo) {
  codigoRespondido = codigo;
  const char *txt = "OK";
  switch (codigo) {
    case 204: txt = "No Content"; break;
    case 302: txt = "Found"; break;
    case 400: txt = "Bad Request"; break;
    case 401: txt = "Unauthorized"; break;
    case 403: txt = "Forbidden"; break;
    case 404: txt = "Not Found"; break;
    case 405: txt = "Method Not Allowed"; break;
    case 409: txt = "Conflict"; break;
    case 411: txt = "Length Required"; break;
    case 413: txt = "Payload Too Large"; break;
    case 414: txt = "URI Too Long"; break;
    case 429: txt = "Too Many Requests"; break;
  }
  c.print(F("HTTP/1.1 "));
  c.print(codigo);
  c.print(' ');
  c.print(txt);
  c.print(F("\r\nContent-Type: "));
  c.print(tipo);
  c.print(F("\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n"));
}

void jsonTexto(WiFiClient &c, const char *s) {
  c.print('"');
  for (; *s; s++) {
    if (*s == '"' || *s == '\\') { c.print('\\'); c.print(*s); }
    else if ((uint8_t)*s < 0x20) c.print(' ');
    else c.print(*s);
  }
  c.print('"');
}

void error(WiFiClient &c, int codigo, const char *msg) {
  cabeceras(c, codigo, "application/json");
  c.print(F("{\"error\":"));
  jsonTexto(c, msg);
  c.print('}');
}

// Las páginas van comprimidas (gzip, ver web/generar.py): el navegador las descomprime solo
void enviarPagina(WiFiClient &c, const uint8_t *gz, size_t total) {
  c.print(F("HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nContent-Encoding: gzip\r\nContent-Length: "));
  c.print(total);
  c.print(F("\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n"));
  size_t enviado = 0;
  while (enviado < total) {
    size_t n = min((size_t)512, total - enviado);
    size_t w = c.write(gz + enviado, n);
    if (w == 0) break;
    enviado += w;
  }
}

void ipJSON(WiFiClient &c) {
  IPAddress ip = WiFi.localIP();
  char b[18];
  snprintf(b, sizeof(b), "%d.%d.%d.%d", ip[0], ip[1], ip[2], ip[3]);
  jsonTexto(c, b);
}

void enviarEstado(WiFiClient &c) {
  cabeceras(c, 200, "application/json");
  c.print(F("{\"version\":\"" VERSION "\",\"nombre\":"));
  jsonTexto(c, nombreRed);
  c.print(F(",\"expresion\":\""));
  c.print(ojos.nombreExpresion());
  c.print(F("\",\"secuencia\":\""));
  c.print(ojos.nombreSecuencia());
  c.print(F("\",\"aviso\":\""));
  c.print(ojos.nombreAviso());
  c.print(F("\",\"auto\":"));
  c.print(ojos.autoModo() ? F("true") : F("false"));
  c.print(F(",\"vision\":"));
  c.print(visionActiva() ? F("true") : F("false"));
  c.print(F(",\"cara\":"));
  c.print(caraReciente(1000) ? F("true") : F("false"));
  c.print(F(",\"paquetes_vision\":"));
  c.print(paquetesVision);
  c.print(F(",\"fps\":"));
  decimal(c, ojos.fps(), 1);
  c.print(F(",\"sonido\":"));
  c.print(sonido.activo() ? F("true") : F("false"));
  c.print(F(",\"volumen\":"));
  c.print(sonido.volumen());
  c.print(F(",\"brillo\":"));
  c.print(boca.brillo());
  c.print(F(",\"noche\":"));
  c.print(noche ? F("true") : F("false"));
  int m = minutoDelDia();
  c.print(F(",\"hora\":"));
  if (m >= 0) {
    char h[8];
    snprintf(h, sizeof(h), "%02d:%02d", m / 60, m % 60);
    jsonTexto(c, h);
  } else {
    c.print(F("null"));
  }
  c.print(F(",\"imu\":"));
  c.print(imuOk ? F("true") : F("false"));
  c.print(F(",\"ojos\":{\"izq\":"));
  c.print(busIzq.ok ? F("true") : F("false"));
  c.print(F(",\"der\":"));
  c.print(busDer.ok ? F("true") : F("false"));
  c.print(F(",\"khz_izq\":"));
  c.print(pantallaIzq.velocidad() / 1000);
  c.print(F(",\"khz_der\":"));
  c.print(pantallaDer.velocidad() / 1000);
  c.print(F(",\"reparaciones_izq\":"));
  c.print(busIzq.reparaciones);
  c.print(F(",\"reparaciones_der\":"));
  c.print(busDer.reparaciones);
  c.print(F(",\"rescates_i2c\":"));
  c.print(rescatesI2C);
  c.print('}');
  imprimirMqttJSON(c);
  c.print(F(",\"memoria_libre\":"));
  c.print(memoriaLibre());
  c.print(F(",\"memoria_min\":"));
  c.print(diag.memMin());
  c.print(F(",\"encendido_s\":"));
  c.print(diag.encendido());
  c.print(F(",\"reinicios_cuelgue\":"));
  c.print(diag.reinicios());
  c.print(F(",\"ultimo_reinicio\":\""));
  c.print(diag.causa());
  c.print(F("\",\"lento_ms\":"));
  c.print(diag.lentoMs());
  c.print(F(",\"lento_paso\":\""));
  c.print(diag.lentoPaso());
  c.print(F("\",\"lento_minuto_ms\":"));
  c.print(diag.lentoMinutoMs());
  c.print(F(",\"lento_minuto_paso\":\""));
  c.print(diag.lentoMinutoPaso());
  c.print(F("\",\"rssi\":"));
  c.print(modoRed == RED_OK ? WiFi.RSSI() : 0);
  c.print(F(",\"reacciones\":"));
  imprimirReacciones(c);
  c.print(F(",\"ajustes_guardables\":"));
  c.print(almacen.ok() ? F("true") : F("false"));
  c.print(F(",\"clima\":"));
  imprimirClimaJSON(c);
  c.print(F(",\"ip\":"));
  ipJSON(c);
  c.print('}');
}

void imprimirClimaJSON(WiFiClient &c) {
  if (!clima.ok()) { c.print(F("null")); return; }
  c.print(F("{\"temperatura\":")); decimal(c, clima.temperatura(), 1);
  if (clima.hayHumedad()) {
    c.print(F(",\"humedad\":")); decimal(c, clima.humedad(), 1);
    c.print(F(",\"punto_rocio\":")); decimal(c, clima.puntoRocio(), 1);
    c.print(F(",\"sensacion\":")); decimal(c, clima.sensacion(), 1);
  }
  if (clima.hayPresion()) {
    c.print(F(",\"presion\":")); decimal(c, clima.presion(), 1);
    c.print(F(",\"temp_bmp280\":")); decimal(c, clima.tempBMP(), 1);
    if (clima.altitudConocida()) {
      c.print(F(",\"presion_mar\":")); decimal(c, clima.presionMar(), 1);
      c.print(F(",\"altitud\":")); decimal(c, clima.altitud(), 0);
    }
    if (clima.hayTendencia()) {
      c.print(F(",\"tendencia_hpa\":")); decimal(c, clima.tendencia(), 1);
      c.print(F(",\"tendencia_min\":")); c.print(clima.minutosTendencia());
    }
  }
  c.print('}');
}

void enviarAjustes(WiFiClient &c) {
  cabeceras(c, 200, "application/json");
  c.print(F("{\"nombre\":"));
  jsonTexto(c, nombreRed);
  c.print(F(",\"wifi\":"));
  jsonTexto(c, aj.ssid);
  c.print(F(",\"noche\":"));
  c.print(aj.nocheOn ? F("true") : F("false"));
  c.print(F(",\"desde\":"));
  c.print(aj.nocheDesde);
  c.print(F(",\"hasta\":"));
  c.print(aj.nocheHasta);
  c.print(F(",\"altitud\":"));
  if (isnan(aj.altitud)) c.print(F("null")); else decimal(c, aj.altitud, 0);
  c.print(F(",\"zona_min\":"));
  if (aj.zonaOk) c.print(aj.zonaMin); else c.print(F("null"));
  c.print(F(",\"imu_calibrada\":"));
  c.print(aj.imuCalibrada ? F("true") : F("false"));
  c.print(F(",\"estilo\":"));
  c.print(aj.estiloOjos);
  c.print(F(",\"reac\":{\"clima\":"));
  c.print(aj.reacClima ? F("true") : F("false"));
  c.print(F(",\"wifi\":"));
  c.print(aj.reacWifi ? F("true") : F("false"));
  c.print(F(",\"sonido\":"));
  c.print(aj.reacSonido ? F("true") : F("false"));
  c.print(F(",\"frio\":"));        decimal(c, aj.tFrio10 / 10.0f, 1);
  c.print(F(",\"ideal_desde\":")); decimal(c, aj.tIdealDesde10 / 10.0f, 1);
  c.print(F(",\"ideal_hasta\":")); decimal(c, aj.tIdealHasta10 / 10.0f, 1);
  c.print(F(",\"calor\":"));       decimal(c, aj.tCalor10 / 10.0f, 1);
  c.print(F(",\"seca\":"));        c.print(aj.humSeca);
  c.print(F(",\"humeda\":"));      c.print(aj.humHumeda);
  c.print(F(",\"ajuste_temp\":")); decimal(c, aj.tAjuste10 / 10.0f, 1);
  c.print('}');
  c.print(F(",\"version\":\"" VERSION "\"}"));
}

void listarBusJSON(WiFiClient &c, TwoWire &bus) {
  c.print('[');
  bool primero = true;
  for (uint8_t dir = 1; dir < 127; dir++) {
    if (!hayDispositivoI2C(bus, dir)) continue;
    if (!primero) c.print(',');
    c.print(F("\"0x"));
    c.print(dir, HEX);
    c.print('"');
    primero = false;
  }
  c.print(']');
}

// ---- Emparejamiento -------------------------------------------------------------

bool emparejarBloqueado(WiFiClient &c) {
  if (!emparejarBloqueo.corre(millis())) {
    emparejarBloqueo.apagar();
    return false;
  }
  char m[64];
  snprintf(m, sizeof(m), "Demasiados codigos incorrectos: espera %lu min",
           (unsigned long)(emparejarBloqueo.falta(millis()) / 60000UL + 1));
  error(c, 429, m);
  return true;
}

void pedirPin(WiFiClient &c) {
  if (emparejarBloqueado(c)) return;
  if (otroPin.corre(millis())) {  // un código nuevo como máximo cada minuto
    if (codigoPar.hay()) {          // el de hace un rato sigue en pantalla
      cabeceras(c, 200, "application/json");
      c.print(F("{\"ok\":true}"));
      return;
    }
    char m[48];
    snprintf(m, sizeof(m), "Espera %lu s para pedir otro codigo", (unsigned long)(otroPin.falta(millis()) / 1000 + 1));
    error(c, 429, m);
    return;
  }
  otroPin.empezar(millis(), 60000UL);
  codigoPar.nuevo(Identidad::azar(), millis(), 120000UL);
  codigoConfirmar.quitar();  // la pantalla muestra un código a la vez
  boca.mostrarCodigo("Codigo para emparejar:", codigoPar.texto());
  boca.mensaje("Escribe este c\xA2" "digo en la p\xA0gina", BOCA_BLANCO, 120000UL);
  Serial.print(F("Codigo para emparejar: "));
  Serial.println(codigoPar.texto());
  cabeceras(c, 200, "application/json");
  c.print(F("{\"ok\":true}"));
}

void borrarCodigoDeLaBoca() {
  boca.quitarEspecial();
  boca.mensaje("");
}

void quitarPin() {
  if (!codigoPar.hay()) return;
  codigoPar.quitar();
  borrarCodigoDeLaBoca();
}

void revisarCodigos() {
  if (codigoPar.vencio(millis())) borrarCodigoDeLaBoca();
  if (codigoConfirmar.vencio(millis())) borrarCodigoDeLaBoca();
}

void verificarPin(WiFiClient &c, const char *q) {
  if (emparejarBloqueado(c)) return;
  if (!codigoPar.hay()) { error(c, 400, "Pide un codigo nuevo"); return; }
  char v[16];
  param(q, "pin", v, sizeof(v));
  CodigoEnPantalla::Resultado r = codigoPar.probar(v);
  if (r != CodigoEnPantalla::BIEN) {
    if (r == CodigoEnPantalla::AGOTADO) borrarCodigoDeLaBoca();  // demasiados intentos: hay que pedir otro
    if (codigoPar.fallos() == 3) ojos.expresionTemporal(ENOJADO, 2500);  // ¿quién está probando códigos?
    if (++fallosEmparejar >= 10) {
      quitarPin();
      emparejarBloqueo.empezar(millis(), MINUTOS_BLOQUEO * 60000UL);
      fallosEmparejar = 5;                              // tras el bloqueo, 5 fallos más bastan
      ojos.expresionTemporal(FURIOSO, 4000);
      boca.mensaje("Alguien prueba codigos: emparejar bloqueado", BOCA_ALERTA, 15000);
      emparejarBloqueado(c);  // responde 429 con los minutos que faltan
      return;
    }
    error(c, 403, codigoPar.hay() ? "Codigo incorrecto" : "Demasiados intentos: pide un codigo nuevo");
    return;
  }
  fallosEmparejar = 0;
  borrarCodigoDeLaBoca();
  boca.mensaje("\xAD" "Emparejado!", rgb565(90, 255, 160), 4000);
  ojos.expresionTemporal(FELIZ, 2000);
  cabeceras(c, 200, "application/json");
  c.print(F("{\"token\":"));
  jsonTexto(c, aj.token);
  c.print(F(",\"nombre\":"));
  jsonTexto(c, nombreRed);
  c.print('}');
}

// ---- Actualización por WiFi --------------------------------------------------------
// El .bin se recibe en la memoria del módulo WiFi como /fs/UPDATE.BIN.TMP, y solo cuando pasa
// las comprobaciones se renombra a /fs/UPDATE.BIN; al reiniciar, la librería SNU (incluida
// arriba) lo copia al procesador. SNU no revisa nada: copia cualquier UPDATE.BIN de más de
// 16 KB, así que uno a medias (un corte de luz mientras llega) dejaría a Robotito sin programa
// (#1). Un UPDATE.BIN.TMP que quedó se borra al arrancar. Antes de renombrar se comprueba:
//   - que sea un programa para esta placa que también incluya SNU (si no, perdería esta función)
//   - que lo guardado en el módulo sea idéntico a lo recibido (CRC32 releyendo el archivo)
// Se escribe con EscritorNina (Ajustes.h): WiFiNINA pierde bytes con otros largos de bloque.

// Resultado de la última actualización por WiFi (GET /ota/ultima), para saber por qué falló
struct ResultadoOTA { long largo = 0, recibido = 0, bloque = 0; uint32_t ms = 0, pausaMax = 0, escrituraMax = 0; const char *motivo = "sin intentos"; };
ResultadoOTA ultimaOTA;
// Largo 2 (mod 4), como todos los nombres que se usan en el módulo (ver EscritorNina)
static const char ARCHIVO_OTA[] = "/fs/UPDATE.BIN", ARCHIVO_OTA_TEMPORAL[] = "/fs/UPDATE.BIN.TMP";
static_assert(sizeof(ARCHIVO_OTA_TEMPORAL) - 1 == 18, "largo 2 (mod 4)");

// Al arrancar: una actualización que no terminó de llegar no debe quedar (#1)
void borrarOTAInconclusa() {
  if (WiFiStorage.exists(ARCHIVO_OTA_TEMPORAL)) WiFiStorage.remove(ARCHIVO_OTA_TEMPORAL);
}

// ---- GET /almacen: archivos en la memoria del módulo WiFi -------------------------------
// Solo nombres de largo 2 (mod 4): con otros largos WiFiNINA desordena la comunicación y
// puede borrar otros archivos (ver EscritorNina en Ajustes.h). Por eso /fs/sonda, /fs/ajustes
// y /fs/ajustes.tmp, que quedaron de pruebas viejas, no se tocan.
static const char *const ARCHIVOS_NINA[] = {
  "/fs/ajuste", "/fs/fallas", "/fs/ajuste_tmp", ARCHIVO_OTA, ARCHIVO_OTA_TEMPORAL,  // del programa
  "/fs/sonda2", "/fs/sonda3", "/fs/sonda4", "/fs/sonda2.tmp", "/fs/p1", "/fs/p2",  // de pruebas
  "/fs/p3", "/fs/prueba",
};
static const uint8_t ARCHIVOS_PROPIOS = 2;  // los dos primeros nunca se borran

// Espacio libre: escribe /fs/prueba en bloques de 1023 hasta que deja de crecer, y lo borra
long medirLibre() {
  const char *ARCHIVO = "/fs/prueba";
  uint8_t relleno[1023];  // en la pila solo mientras mide (no ocupa RAM el resto del tiempo)
  memset(relleno, 0x55, sizeof(relleno));
  WiFiStorage.remove(ARCHIVO);
  long escrito = 0;
  while (escrito < 0x48000) {  // más que cualquier programa
    diag.alimentar();
    WiFiStorage.write(ARCHIVO, escrito, relleno, sizeof(relleno));
    uint32_t largo = 0;
    WiFiStorage.exists(ARCHIVO, &largo);
    if ((long)largo < escrito + (long)sizeof(relleno)) { escrito = largo; break; }
    escrito = largo;
  }
  WiFiStorage.remove(ARCHIVO);
  return escrito;
}

void atenderAlmacen(WiFiClient &c, const char *q) {
  bool limpiar = paramNum(q, "limpiar", 0) == 1, medir = paramNum(q, "medir", 0) == 1;
  boca.pausarFrases(true);
  if (medir) boca.mensaje("Midiendo la memoria del m\xA2" "dulo WiFi...", BOCA_ALERTA, 0);
  cabeceras(c, 200, "application/json");
  c.print(F("{\"archivos\":["));
  bool primero = true;
  for (uint8_t i = 0; i < sizeof(ARCHIVOS_NINA) / sizeof(ARCHIVOS_NINA[0]); i++) {
    uint32_t largo = 0;
    if (!WiFiStorage.exists(ARCHIVOS_NINA[i], &largo)) continue;
    bool borrar = limpiar && i >= ARCHIVOS_PROPIOS;
    if (borrar) WiFiStorage.remove(ARCHIVOS_NINA[i]);
    if (!primero) c.print(',');
    primero = false;
    c.print(F("{\"nombre\":\""));
    c.print(ARCHIVOS_NINA[i]);
    c.print(F("\",\"bytes\":"));
    c.print(largo);
    if (borrar) c.print(F(",\"borrado\":true"));
    c.print('}');
  }
  c.print(']');
  if (medir) {
    c.print(F(",\"libre\":"));
    c.print(medirLibre());
  }
  c.print('}');
  boca.pausarFrases(false);
  if (medir) boca.mensaje("");
}

// Recibe el archivo y lo guarda con escrituras de B bytes. Devuelve lo recibido
// (-1 si no se pudo cerrar el archivo). Va informando por el puerto serie.
template <size_t B>
long recibirArchivo(WiFiClient &c, long largo, const char *archivo, uint8_t *firma, uint32_t &crc) {
  const int RED = 256;  // recepción por la red
  EscritorNinaB<B> escritor(archivo);
  uint8_t buf[RED];
  long recibido = 0, proximoInforme = 16384;
  uint32_t t0 = millis(), sinConexionDesde = 0, inicio = millis();
  while (recibido < largo) {
    diag.alimentar();
    int n = c.available() ? c.read(buf, min((long)RED, largo - recibido)) : 0;
    if (n > 0) {
      for (int k = 0; k < n; k++) {  // guarda los bytes 0x4000..0x4007: tabla de vectores
        long pos = recibido + k - 0x4000;
        if (pos >= 0 && pos < 8) firma[pos] = buf[k];
      }
      escritor.agregar(buf, n);
      crc = crc32(crc, buf, n);
      recibido += n;
      ultimaOTA.pausaMax = max(ultimaOTA.pausaMax, millis() - t0);
      t0 = millis();
      sinConexionDesde = 0;
      if (recibido >= proximoInforme) {
        proximoInforme += 16384;
        Serial.print(F("OTA ")); Serial.print(recibido); Serial.print('/'); Serial.print(largo);
        Serial.print(F(" en ")); Serial.print((millis() - inicio) / 1000); Serial.print(F(" s, escritura max "));
        Serial.print(escritor.escrituraMaxMs); Serial.print(F(" ms, wifi ")); Serial.println(WiFi.status() == WL_CONNECTED ? F("ok") : F("PERDIDO"));
      }
    } else {
      // connected() a veces dice "desconectado" un instante mientras el módulo WiFi guarda:
      // solo se da por cortada si sigue así 3 s seguidos
      if (c.connected()) sinConexionDesde = 0;
      else if (!sinConexionDesde) sinConexionDesde = millis() | 1;
      if (sinConexionDesde && millis() - sinConexionDesde > 3000) {
        ultimaOTA.motivo = WiFi.status() == WL_CONNECTED ? "se corto la conexion" : "el modulo perdio el WiFi";
        break;
      }
      if (millis() - t0 > 20000) { ultimaOTA.motivo = "20 s sin datos"; break; }  // el módulo a veces se detiene segundos
      delay(1);
    }
  }
  ultimaOTA.escrituraMax = escritor.escrituraMaxMs;
  Serial.print(F("OTA fin: ")); Serial.print(recibido); Serial.print(F(" bytes, escritura max "));
  Serial.print(escritor.escrituraMaxMs); Serial.print(F(" ms, wifi ")); Serial.println(WiFi.status() == WL_CONNECTED ? F("ok") : F("PERDIDO"));
  if (recibido == largo && !escritor.terminar()) { ultimaOTA.motivo = "no se pudo guardar el final"; return -1; }
  return recibido;
}

// Releer 184 KB del módulo WiFi sin pausa lo deja ~10 s sin atender su radio, y a veces el
// router lo desconecta justo antes de responder (#41). Con una pausa de 3 ms por cada lectura
// de 127 B (~4 s en total) sigue conectado.
const uint32_t PAUSA_LECTURA_OTA_MS = 3;

void recibirOTA(WiFiClient &c, long largo, long bloque) {
  ultimaOTA = ResultadoOTA();
  ultimaOTA.largo = largo;
  ultimaOTA.bloque = bloque;
  uint32_t inicioOTA = millis();
  const char *ARCHIVO = ARCHIVO_OTA_TEMPORAL;
  if (largo < 0x8000 || largo > 0x3C000 || largo % 4) { error(c, 413, "Tamano invalido: usa el .bin exportado"); return; }
  boca.pausarFrases(true);
  boca.mensaje("Recibiendo actualizaci\xA2n...", BOCA_ALERTA, 0);
  uint8_t buf[EscritorNina::BLOQUE], firma[8] = {0};
  uint32_t crc = 0;
  Serial.print(F("OTA: recibiendo ")); Serial.print(largo); Serial.print(F(" bytes en bloques de ")); Serial.println(bloque);
  long recibido = bloque == 1023 ? recibirArchivo<1023>(c, largo, ARCHIVO, firma, crc)
                : bloque == 511  ? recibirArchivo<511>(c, largo, ARCHIVO, firma, crc)
                : bloque == 255  ? recibirArchivo<255>(c, largo, ARCHIVO, firma, crc)
                                 : recibirArchivo<127>(c, largo, ARCHIVO, firma, crc);
  ultimaOTA.recibido = recibido;
  ultimaOTA.ms = millis() - inicioOTA;
  boca.pausarFrases(false);
  if (recibido != largo) {
    WiFiStorage.remove(ARCHIVO);
    boca.mensaje("La actualizaci\xA2n no lleg\xA2 completa", BOCA_ALERTA, 10000);
    error(c, 400, "No llego completo: intenta de nuevo");
    return;
  }
  // Con SNU, el programa empieza en 0x6000: en el byte 0x4000 del archivo está la tabla
  // de vectores (pila = fin de la RAM, inicio = dirección dentro de la flash)
  uint32_t pila, inicio;
  memcpy(&pila, firma, 4);
  memcpy(&inicio, firma + 4, 4);
  if (pila != 0x20008000UL || inicio < 0x6000 || inicio > 0x40000) {
    WiFiStorage.remove(ARCHIVO);
    ultimaOTA.motivo = "no es un programa de Robotito";
    boca.mensaje("Ese archivo no es para Robotito", BOCA_ALERTA, 10000);
    error(c, 400, "El archivo no es un programa de Robotito con actualizacion por WiFi");
    return;
  }
  // Relee todo lo guardado y lo compara con lo recibido
  boca.pausarFrases(true);
  boca.mensaje("Comprobando actualizaci\xA2n...", BOCA_ALERTA, 0);
  uint32_t enDisco = 0, crcDisco = 0;
  WiFiStorage.exists(ARCHIVO, &enDisco);
  for (long pos = 0; pos < largo && (long)enDisco == largo; pos += EscritorNina::BLOQUE) {
    diag.alimentar();
    int n = min((long)EscritorNina::BLOQUE, largo - pos);
    EscritorNina::leer(ARCHIVO, pos, buf, n);
    crcDisco = crc32(crcDisco, buf, n);
    delay(PAUSA_LECTURA_OTA_MS);
  }
  boca.pausarFrases(false);
  if ((long)enDisco != largo || crcDisco != crc) {
    WiFiStorage.remove(ARCHIVO);
    Serial.print(F("OTA: guardado distinto a lo recibido (largo "));
    Serial.print(enDisco);
    Serial.println(F(")"));
    ultimaOTA.motivo = "se guardo distinto a lo recibido";
    boca.mensaje("La actualizaci\xA2n se guard\xA2 mal: no la instalo", BOCA_ALERTA, 10000);
    error(c, 400, "Se guardo mal en el modulo WiFi: intenta de nuevo");
    return;
  }
  // Recién ahora queda con el nombre que instala SNU
  WiFiStorage.remove(ARCHIVO_OTA);
  if (!WiFiStorage.rename(ARCHIVO, ARCHIVO_OTA) || !WiFiStorage.exists(ARCHIVO_OTA, &enDisco) || (long)enDisco != largo) {
    WiFiStorage.remove(ARCHIVO);
    WiFiStorage.remove(ARCHIVO_OTA);
    ultimaOTA.motivo = "no se pudo renombrar";
    boca.mensaje("La actualizaci\xA2n no se pudo dejar lista", BOCA_ALERTA, 10000);
    error(c, 500, "No se pudo dejar lista la actualizacion: intenta de nuevo");
    return;
  }
  ultimaOTA.motivo = "ok";
  boca.mensaje("Instalando y reiniciando...", BOCA_ALERTA, 0);
  cabeceras(c, 200, "application/json");
  c.print(F("{\"ok\":true}"));
  motivoReinicio = M_ACTUALIZACION;
  reinicio.empezar(millis(), 1500);
}

// ---- Modo configuración (red propia) ------------------------------------------------

bool nombreValido(const char *s) {
  size_t n = strlen(s);
  if (n < 3 || n > 24 || s[0] == '-' || s[n - 1] == '-') return false;
  for (; *s; s++) if (!(islower(*s) || isdigit(*s) || *s == '-')) return false;
  return true;
}

void atenderConfig(WiFiClient &c, Peticion &p) {
  if (strcmp(p.ruta, "/") == 0) {
    enviarPagina(c, PAGINA_CONFIG, PAGINA_CONFIG_LARGO);
  } else if (strcmp(p.ruta, "/redes") == 0) {
    cabeceras(c, 200, "application/json");
    c.print(F("{\"nombre\":"));
    jsonTexto(c, nombreRed);
    c.print(F(",\"guardada\":"));
    jsonTexto(c, aj.ssid);
    c.print(F(",\"redes\":["));
    for (int i = 0; i < numRedes; i++) {
      if (i) c.print(',');
      c.print(F("{\"s\":"));
      jsonTexto(c, redes[i]);
      c.print(F(",\"r\":"));
      c.print(redesRssi[i]);
      c.print(F(",\"a\":"));
      c.print(redesAbierta[i] ? F("true") : F("false"));
      c.print('}');
    }
    c.print(F("]}"));
  } else if (strcmp(p.ruta, "/wifi") == 0) {
    char raw[200], ssid[33], clave[65], nombre[25];
    param(p.query, "ssid", raw, sizeof(raw));
    decodificar(raw, ssid, sizeof(ssid));
    param(p.query, "clave", raw, sizeof(raw));
    decodificar(raw, clave, sizeof(clave));
    param(p.query, "nombre", raw, sizeof(raw));
    decodificar(raw, nombre, sizeof(nombre));
    if (!ssid[0]) { error(c, 400, "Elige una red"); return; }
    if (clave[0] && strlen(clave) < 8) { error(c, 400, "La clave de un WiFi tiene al menos 8 caracteres"); return; }
    if (nombre[0] && !nombreValido(nombre)) { error(c, 400, "Nombre: 3 a 24 letras minusculas, numeros o guiones"); return; }
    strcpy(aj.ssid, ssid);
    strcpy(aj.clave, clave);
    if (nombre[0]) strcpy(aj.nombre, nombre);
    aj.recienConfigurado = true;
    if (!guardado(c)) return;
    if (nombre[0]) strcpy(nombreRed, nombre);
    cabeceras(c, 200, "application/json");
    c.print(F("{\"ok\":true,\"nombre\":"));
    jsonTexto(c, nombreRed);
    c.print('}');
    char m[53];
    snprintf(m, sizeof(m), "Guardado! Me conecto a %s...", ssid);
    boca.mensaje(m, rgb565(90, 255, 160), 0);
    motivoReinicio = M_WIFI_NUEVO;
    reinicio.empezar(millis(), 2500);
  } else if (strcmp(p.ruta, "/fabrica") == 0) {
    almacen.borrarTodo();
    cabeceras(c, 200, "application/json");
    c.print(F("{\"ok\":true}"));
    boca.mensaje("Vuelvo a como sal\xA1 de f\xA0" "brica...", BOCA_ALERTA, 0);
    motivoReinicio = M_FABRICA;
    reinicio.empezar(millis(), 1500);
  } else {
    // Cualquier otra dirección (p. ej. la prueba de internet del celular): a la configuración
    c.print(F("HTTP/1.1 302 Found\r\nLocation: http://192.168.4.1/\r\nConnection: close\r\n\r\n"));
  }
}

// ---- Funcionamiento normal ------------------------------------------------------------

bool mismaLlave(const char *t, const char *llave) {
  if (strlen(t) != 32 || strlen(llave) != 32) return false;
  uint8_t dif = 0;  // comparación de tiempo constante
  for (int i = 0; i < 32; i++) dif |= t[i] ^ llave[i];
  return dif == 0;
}

// Las llaves solo van en la cabecera: una URL queda guardada en historiales y registros (#4)
bool llaveValida(const Peticion &p) { return mismaLlave(p.token, aj.token); }
bool llaveAlertaValida(const Peticion &p) { return mismaLlave(p.token, aj.tokenAlertas); }

// Guarda los ajustes. Si el módulo no los guardó, responde 500 y devuelve false: el cambio
// vale hasta reiniciar (#7).
bool guardado(WiFiClient &c) {
  if (almacen.guardar(aj)) return true;
  error(c, 500, "No se pudieron guardar los ajustes: valen hasta reiniciar");
  return false;
}

// Llave que solo sirve para una cosa (alertas, visión): la crea si falta, o una nueva con
// ?nuevo=1 (la anterior deja de servir), y la entrega.
void entregarLlave(WiFiClient &c, const char *q, char *llave) {
  if (!llave[0] || paramNum(q, "nuevo", 0) == 1) {
    Identidad::nuevaLlave(llave);
    if (!guardado(c)) return;
  }
  cabeceras(c, 200, "application/json");
  c.print(F("{\"token\":"));
  jsonTexto(c, llave);
  c.print('}');
}

// ---- POST /alerta (el JSON lo lee Alerta.h) ----------------------------------

static const long MAX_ALERTA = 512;  // bytes del JSON

// Lee el JSON de un POST en 'cuerpo' (MAX_ALERTA + 1 bytes) y lo interpreta. Si algo falla,
// ya respondió el error y devuelve false.
bool leerJSON(WiFiClient &c, Peticion &p, char *cuerpo, Alerta &a) {
  if (strcmp(p.metodo, "POST") != 0) { error(c, 405, "Usa POST con un JSON"); return false; }
  if (p.largo <= 0) { error(c, 411, "Falta Content-Length"); return false; }
  if (p.largo > MAX_ALERTA) { error(c, 413, "El JSON pasa de 512 bytes"); return false; }
  long n = 0;
  uint32_t t0 = millis();
  Plazo total;  // un cliente gota a gota no congela a Robotito (#6): 512 bytes llegan al tiro
  total.empezar(millis(), 3000);
  while (n < p.largo) {
    int k = c.available() ? c.read((uint8_t *)cuerpo + n, p.largo - n) : 0;
    if (k > 0) { n += k; t0 = millis(); }
    bool callado = k <= 0 && (!c.connected() || millis() - t0 > 2000);
    if (n < p.largo && (callado || total.vencio(millis()))) { error(c, 400, "No llego el JSON completo"); return false; }
  }
  cuerpo[n] = '\0';
  if (!leerAlertaJSON(cuerpo, a)) { noEntiendo(); error(c, 400, "JSON invalido"); return false; }
  return true;
}

// Muestra una alerta ya leída (la usan POST /alerta y MQTT). Devuelve los segundos que
// dura en pantalla, o ALERTA_SIN_TIPO / ALERTA_SIN_MENSAJE si no se puede mostrar.
static const long ALERTA_SIN_TIPO = -1, ALERTA_SIN_MENSAJE = -2;
long mostrarAlerta(const Alerta &a) {
  Aviso tipo = Ojos::buscarAviso(String(a.tipo));
  if (!esAlerta(tipo)) return ALERTA_SIN_TIPO;
  char titulo[41], detalle[81], origen[16];
  utf8ACP437(a.mensaje, titulo, sizeof(titulo));
  utf8ACP437(a.submensaje, detalle, sizeof(detalle));
  utf8ACP437(a.origen, origen, sizeof(origen));
  if (!titulo[0]) return ALERTA_SIN_MENSAJE;

  static const uint16_t SEG_TIPO[] = {15, 15, 30, 60};  // info, success, warning, error
  long seg = a.duracion > 0 ? constrain(a.duracion, 5L, 600L) : SEG_TIPO[tipo - AVISO_INFO];
  ultimaOrden = millis();
  avisarConCara(tipo, seg * 1000UL);
  boca.alerta(tipo, titulo, detalle, seg * 1000UL, origen);
  avisosRecibidos++;
  ultimoCambio = ojos.cambios();  // suena la alerta, no el cambio de cara
  sonido.reproducir(SONIDOS_AVISO[tipo]);
  return seg;
}

// ---- Confirmar en persona (#4) ----------------------------------------------------
// Instalar un programa (/ota) u olvidar los equipos (/olvidar) piden, además de la llave, el
// código que Robotito muestra en su pantalla: con solo la llave (p. ej. copiada de la red) no
// alcanza. GET /confirmar muestra un código nuevo, que dura 2 min y admite 5 intentos, y
// /confirmar?codigo= lo valida y abre 60 s para un /ota o un /olvidar. En dos pasos para que un
// código malo responda su error: si viniera junto al .bin, Robotito tendría que cortar los 184 KB
// que siguen llegando y el cliente vería un RST.
void pedirConfirmacion(WiFiClient &c, const char *q) {
  char v[16];
  if (param(q, "codigo", v, sizeof(v))) {
    CodigoEnPantalla::Resultado r = codigoConfirmar.probar(v);
    if (r == CodigoEnPantalla::NINGUNO) { error(c, 400, "Pide un codigo nuevo con /confirmar"); return; }
    if (r == CodigoEnPantalla::MAL) { error(c, 403, "Codigo incorrecto"); return; }
    borrarCodigoDeLaBoca();
    if (r == CodigoEnPantalla::AGOTADO) { error(c, 403, "Demasiados intentos: pide otro codigo con /confirmar"); return; }
    confirmacion.empezar(millis(), 60000UL);
    cabeceras(c, 200, "application/json");
    c.print(F("{\"ok\":true}"));
    return;
  }
  confirmacion.apagar();
  codigoPar.quitar();  // la pantalla muestra un código a la vez
  codigoConfirmar.nuevo(Identidad::azar(), millis(), 120000UL);
  boca.mostrarCodigo("Codigo para confirmar:", codigoConfirmar.texto());
  boca.mensaje("Escribe este c\xA2" "digo para confirmar", BOCA_BLANCO, 120000UL);
  Serial.print(F("Codigo para confirmar: "));
  Serial.println(codigoConfirmar.texto());
  cabeceras(c, 200, "application/json");
  c.print(F("{\"ok\":true}"));
}

// Verdadero si se confirmó en persona hace menos de 60 s; la confirmación sirve una vez. Si no,
// ya respondió el error.
bool confirmado(WiFiClient &c) {
  bool si = confirmacion.corre(millis());
  confirmacion.apagar();
  if (!si) error(c, 403, "Confirma en persona: /confirmar muestra un codigo y /confirmar?codigo= lo valida");
  return si;
}

void atenderAlerta(WiFiClient &c, Peticion &p, bool autorizado) {
  if (!autorizado && !llaveAlertaValida(p)) { error(c, 401, "Token invalido (cabecera X-Robotito-Token)"); return; }
  char cuerpo[MAX_ALERTA + 1];
  Alerta a;
  if (!leerJSON(c, p, cuerpo, a)) return;
  long seg = mostrarAlerta(a);
  if (seg == ALERTA_SIN_TIPO) { error(c, 400, "tipo debe ser info, success, warning o error"); return; }
  if (seg == ALERTA_SIN_MENSAJE) { error(c, 400, "Falta mensaje"); return; }
  Aviso tipo = Ojos::buscarAviso(String(a.tipo));
  cabeceras(c, 200, "application/json");
  c.print(F("{\"ok\":true,\"tipo\":\""));
  c.print(NOMBRES_AVISO[tipo]);
  c.print(F("\",\"duracion\":"));
  c.print(seg);
  c.print('}');
}

// ---- POST /chiste {"pregunta":"..","remate":".."} (lo manda el Mac) ----------
// 409 si está ocupado (una alerta u otro chiste en pantalla, un QR) o es de noche:
// el Mac lo guarda y vuelve a intentar más tarde.
void atenderChiste(WiFiClient &c, Peticion &p) {
  char cuerpo[MAX_ALERTA + 1];
  Alerta a;
  if (!leerJSON(c, p, cuerpo, a)) return;
  char pregunta[53], remate[81];
  utf8ACP437(a.mensaje, pregunta, sizeof(pregunta));
  utf8ACP437(a.submensaje, remate, sizeof(remate));
  if (!pregunta[0] || !remate[0]) { error(c, 400, "Faltan pregunta y remate"); return; }
  Aviso ahora = ojos.aviso();
  if (noche || boca.hayEspecial() || esAlerta(ahora) || ahora == AVISO_CHISTE) {
    error(c, 409, noche ? "Es de noche" : "Ocupado");
    return;
  }
  ultimaOrden = millis();
  uint32_t ms = boca.chiste(pregunta, remate);
  ojos.avisar(AVISO_CHISTE, ms);
  ultimoCambio = ojos.cambios();  // suena el chiste, no el cambio de cara
  sonido.reproducir(SONIDOS_AVISO[AVISO_CHISTE]);
  cabeceras(c, 200, "application/json");
  c.print(F("{\"ok\":true,\"duracion\":"));
  c.print(ms / 1000);
  c.print('}');
}

void atenderNormal(WiFiClient &c, Peticion &p) {
  const char *ruta = p.ruta;
  const char *q = p.query;

  // Sin llave
  if (strcmp(ruta, "/") == 0) { enviarPagina(c, PAGINA_HTML, PAGINA_HTML_LARGO); return; }
  if (strcmp(ruta, "/favicon.ico") == 0) { cabeceras(c, 204, "text/plain"); return; }
  if (strcmp(ruta, "/emparejar/pedir") == 0) { pedirPin(c); return; }
  if (strcmp(ruta, "/emparejar") == 0) { verificarPin(c, q); return; }
  bool autorizado = llaveValida(p);
  if (strcmp(ruta, "/alerta") == 0) { atenderAlerta(c, p, autorizado); return; }
  if (strcmp(ruta, "/hola") == 0) {
    cabeceras(c, 200, "application/json");
    c.print(F("{\"robotito\":true,\"version\":\"" VERSION "\",\"nombre\":"));
    jsonTexto(c, nombreRed);
    c.print(F(",\"emparejado\":"));
    c.print(autorizado ? F("true") : F("false"));
    c.print('}');
    return;
  }
  // La llave de la visión del Mac (#4) solo sirve para lo que ella pide: con una captura de sus
  // paquetes no se maneja lo demás.
  bool deVision = !autorizado && mismaLlave(p.token, aj.tokenVision) &&
                  (!strcmp(ruta, "/reaccion") || !strcmp(ruta, "/e/durmiendo"));
  if (!autorizado && !deVision) { error(c, 401, "emparejar"); return; }

  bool esOrden = strncmp(ruta, "/e/", 3) == 0 || strncmp(ruta, "/s/", 3) == 0 || strncmp(ruta, "/n/", 3) == 0 ||
                 !strcmp(ruta, "/mirar") || !strcmp(ruta, "/decir") || !strcmp(ruta, "/parpadear") || !strcmp(ruta, "/auto") || !strcmp(ruta, "/probar");
  if (esOrden) ultimaOrden = millis();

  if (strncmp(ruta, "/e/", 3) == 0) {
    Expresion e = Ojos::buscarExpresion(String(ruta + 3));
    if (e == NUM_EXPRESIONES) { noEntiendo(); error(c, 404, "expresion desconocida"); return; }
    ojos.setExpresion(e);
    enviarEstado(c);
  } else if (strncmp(ruta, "/s/", 3) == 0) {
    if (ojos.iniciarSecuencia(String(ruta + 3))) enviarEstado(c);
    else { noEntiendo(); error(c, 404, "secuencia desconocida"); }
  } else if (strcmp(ruta, "/n/fin") == 0) {
    ojos.quitarAviso();
    boca.mensaje("");
    enviarEstado(c);
  } else if (strncmp(ruta, "/n/", 3) == 0) {
    Aviso a = Ojos::buscarAviso(String(ruta + 3));
    if (a == AVISO_NINGUNO) { noEntiendo(); error(c, 404, "aviso desconocido (email, slack, mensaje, campana, claude, info, success, warning, error)"); return; }
    char raw[200], texto[53], app[16];
    param(q, "t", raw, sizeof(raw));
    textoLegible(raw, texto, sizeof(texto));
    param(q, "a", raw, sizeof(raw));
    textoLegible(raw, app, sizeof(app));
    uint32_t dur = constrain(paramNum(q, "ms", 12000), 1000L, 600000L);
    long lado = paramNum(q, "ic", 0);
    avisarConCara(a, dur);
    boca.aviso(a, texto, dur, app);
    if (lado > 0 && p.largo == lado * lado * 2) boca.iconoPropio(a, c, (int)lado);
    avisosRecibidos++;
    ultimoCambio = ojos.cambios();  // suena el aviso, no la expresión
    sonido.reproducir(SONIDOS_AVISO[a]);
    enviarEstado(c);
  } else if (strcmp(ruta, "/mirar") == 0) {
    char x[12], y[12];
    param(q, "x", x, sizeof(x));
    param(q, "y", y, sizeof(y));
    ojos.mirar(aNumero(x), aNumero(y));
    enviarEstado(c);
  } else if (strcmp(ruta, "/probar") == 0) {
    char v[20];
    param(q, "r", v, sizeof(v));
    Reac r = buscarReaccion(v);
    if (r == R_NINGUNA) { noEntiendo(); error(c, 404, "reaccion: frio, ideal, calor, almuerzo, seca, humeda, quieto, wifi_regular, wifi_mala, wifi_muy_mala, wifi_buena, sin_wifi"); return; }
    mostrarReaccion(r);
    enviarEstado(c);
  } else if (strcmp(ruta, "/parpadear") == 0) {
    ojos.parpadear();
    enviarEstado(c);
  } else if (strcmp(ruta, "/auto") == 0) {
    ojos.setAuto(paramNum(q, "on", 0) == 1);
    enviarEstado(c);
  } else if (strcmp(ruta, "/sonido") == 0) {
    long on = paramNum(q, "on", -1), vol = paramNum(q, "vol", -1);
    if (on >= 0) { sonido.setActivo(on != 0); aj.sonido = on != 0; }
    if (vol >= 0) {
      aj.volumen = constrain(vol, 0, 100);
      sonido.setVolumen(aj.volumen);
      sonido.reproducir(SND_GUINO);  // muestra de cómo suena con el volumen nuevo
    }
    if ((on >= 0 || vol >= 0) && !guardado(c)) return;
    enviarEstado(c);
  } else if (strcmp(ruta, "/m") == 0) {
    char raw[200], texto[53];
    param(q, "t", raw, sizeof(raw));
    textoLegible(raw, texto, sizeof(texto));
    boca.mensaje(texto, BOCA_BLANCO, constrain(paramNum(q, "ms", 10000), 0L, 3600000L));
    enviarEstado(c);
  } else if (strcmp(ruta, "/decir") == 0) {
    char raw[200], texto[53];
    param(q, "t", raw, sizeof(raw));
    textoLegible(raw, texto, sizeof(texto));
    decir(texto);
    enviarEstado(c);
  } else if (strcmp(ruta, "/dato") == 0) {
    // La casilla va en c (de 1 a 4). Antes iba en k, que también es la llave en la URL: k
    // sigue sirviendo solo si no viene c (#11)
    int k = paramNum(q, "c", paramNum(q, "k", 0)) - 1;
    char raw[60], nombre[14], valor[7];
    param(q, "n", raw, sizeof(raw));
    textoLegible(raw, nombre, sizeof(nombre));
    param(q, "v", raw, sizeof(raw));
    textoLegible(raw, valor, sizeof(valor));
    if (k < 0 || k >= Boca::NUM_DATOS) { error(c, 404, "c debe ser 1, 2, 3 o 4"); return; }
    if (nombre[0] || valor[0]) boca.setDato(k, nombre, valor);
    else boca.borrarDato(k);
    ultimosDatos = 0;  // repone ya la métrica normal si se borró
    enviarEstado(c);
  } else if (strcmp(ruta, "/brillo") == 0) {
    aj.brillo = constrain(paramNum(q, "v", aj.brillo), 0, 100);
    boca.setBrillo(aj.brillo);
    if (!guardado(c)) return;
    enviarEstado(c);
  } else if (strcmp(ruta, "/estado") == 0) {
    enviarEstado(c);
  } else if (strcmp(ruta, "/reaccion") == 0) {
    atenderReaccion(c, q);
  } else if (strcmp(ruta, "/chiste") == 0) {
    atenderChiste(c, p);
  } else if (strcmp(ruta, "/alerta/token") == 0) {
    entregarLlave(c, q, aj.tokenAlertas);
  } else if (strcmp(ruta, "/vision/token") == 0) {
    entregarLlave(c, q, aj.tokenVision);
  } else if (strcmp(ruta, "/ajustes") == 0) {
    bool cambio = false;
    char raw[60], v[30];
    if (param(q, "nombre", raw, sizeof(raw))) {
      decodificar(raw, v, sizeof(v));
      if (!nombreValido(v)) { error(c, 400, "Nombre: 3 a 24 letras minusculas, numeros o guiones"); return; }
      strcpy(aj.nombre, v);
      strcpy(nombreRed, v);
      anunciarNombre();
      cambio = true;
    }
    if (param(q, "noche", v, sizeof(v))) { aj.nocheOn = atoi(v) != 0; cambio = true; }
    if (param(q, "estilo", v, sizeof(v))) { aj.estiloOjos = constrain(atoi(v), 0, NUM_ESTILOS - 1); ojos.setEstilo(aj.estiloOjos); boca.setEstilo(aj.estiloOjos); cambio = true; }
    if (param(q, "desde", v, sizeof(v))) { aj.nocheDesde = constrain(atoi(v), 0, 23); cambio = true; }
    if (param(q, "hasta", v, sizeof(v))) { aj.nocheHasta = constrain(atoi(v), 0, 23); cambio = true; }
    if (param(q, "alt", v, sizeof(v))) {
      aj.altitud = v[0] ? aNumero(v) : NAN;
      clima.setAltitudConocida(aj.altitud);
      aj.altitud = clima.altitud();  // NAN si estaba fuera de rango
      cambio = true;
    }
    // Reacciones al clima y al WiFi
    if (param(q, "rc", v, sizeof(v))) { aj.reacClima = atoi(v) != 0; cambio = true; }
    if (param(q, "rw", v, sizeof(v))) { aj.reacWifi = atoi(v) != 0; cambio = true; }
    if (param(q, "rs", v, sizeof(v))) { aj.reacSonido = atoi(v) != 0; cambio = true; }
    int16_t tf = aj.tFrio10, ti1 = aj.tIdealDesde10, ti2 = aj.tIdealHasta10, tc = aj.tCalor10;
    long hs = aj.humSeca, hh = aj.humHumeda;
    bool cambioLim = false;
    if (param(q, "tf", v, sizeof(v)))  { tf = lroundf(aNumero(v) * 10); cambioLim = true; }
    if (param(q, "ti1", v, sizeof(v))) { ti1 = lroundf(aNumero(v) * 10); cambioLim = true; }
    if (param(q, "ti2", v, sizeof(v))) { ti2 = lroundf(aNumero(v) * 10); cambioLim = true; }
    if (param(q, "tc", v, sizeof(v)))  { tc = lroundf(aNumero(v) * 10); cambioLim = true; }
    if (param(q, "hs", v, sizeof(v)))  { hs = atol(v); cambioLim = true; }
    if (param(q, "hh", v, sizeof(v)))  { hh = atol(v); cambioLim = true; }
    if (cambioLim) {
      if (!(tf >= 50 && tf <= ti1 && ti1 <= ti2 && ti2 <= tc && tc <= 400)) { error(c, 400, "Temperaturas: frio <= ideal desde <= ideal hasta <= calor (5 a 40 C)"); return; }
      if (!(hs >= 10 && hs < hh && hh <= 95)) { error(c, 400, "Humedad: seca < humeda (10 a 95 %)"); return; }
      aj.tFrio10 = tf; aj.tIdealDesde10 = ti1; aj.tIdealHasta10 = ti2; aj.tCalor10 = tc;
      aj.humSeca = hs; aj.humHumeda = hh;
      cambio = true;
    }
    if (param(q, "ta", v, sizeof(v))) {
      aj.tAjuste10 = constrain(lroundf(aNumero(v) * 10), -100L, 100L);
      clima.setAjuste(aj.tAjuste10 / 10.0f);
      cambio = true;
    }
    if (cambio) {
      ultimosDatos = 0;
      if (!guardado(c)) return;
    }
    enviarAjustes(c);
  } else if (strcmp(ruta, "/hora") == 0) {
    long tz = paramNum(q, "tz", 9999);
    if (tz >= -840 && tz <= 840 && (!aj.zonaOk || aj.zonaMin != tz)) {
      aj.zonaMin = tz;
      aj.zonaOk = true;
      if (!guardado(c)) return;
    }
    enviarEstado(c);
  } else if (strcmp(ruta, "/diag") == 0) {
    cabeceras(c, 200, "application/json");
    diag.imprimirJSON(c);
  } else if (strcmp(ruta, "/historial") == 0) {
    if (paramNum(q, "borrar", 0) == 1) historial.borrar();
    cabeceras(c, 200, "application/json");
    historial.imprimirJSON(c);
  } else if (strcmp(ruta, "/clima") == 0) {
    char v[16];
    if (param(q, "alt", v, sizeof(v))) {
      aj.altitud = v[0] ? aNumero(v) : NAN;
      clima.setAltitudConocida(aj.altitud);
      aj.altitud = clima.altitud();
      if (!guardado(c)) return;
    }
    cabeceras(c, 200, "application/json");
    imprimirClimaJSON(c);
  } else if (strcmp(ruta, "/i2c") == 0) {
    cabeceras(c, 200, "application/json");
    // El límite de 25 ms con SCL en bajo (LOWTOUTEN) de cada bus, tal como quedó tras los cuadros
    c.print(F("{\"limite\":["));
    c.print(SERCOM0->I2CM.CTRLA.bit.LOWTOUTEN);
    c.print(',');
    c.print(SERCOM4->I2CM.CTRLA.bit.LOWTOUTEN);
    c.print(F("],\"izquierdo\":"));
    if (busIzq.iniciado) listarBusJSON(c, WireIzq); else c.print(F("\"bloqueado\""));
    c.print(F(",\"derecho\":"));
    if (busDer.iniciado) listarBusJSON(c, WireDer); else c.print(F("\"bloqueado\""));
    c.print('}');
  } else if (strcmp(ruta, "/imu/eje") == 0) {
    char v[4];
    param(q, "paso", v, sizeof(v));
    if (!imuOk) { error(c, 400, "No hay sensor de movimiento"); return; }
    if (v[0] != 'x' && v[0] != 'y') { error(c, 400, "paso debe ser x o y"); return; }
    if (!imu.detectarEje(v[0] == 'x')) { error(c, 400, "Casi no lo moviste: inclinalo mas (unos 30 grados)"); return; }
    aj.imuEjeX = imu.ejeX(); aj.imuSignoX = imu.signoX();
    aj.imuEjeY = imu.ejeY(); aj.imuSignoY = imu.signoY();
    if (v[0] == 'y') aj.imuCalibrada = true;
    if (!guardado(c)) return;
    cabeceras(c, 200, "application/json");
    c.print(F("{\"ok\":true}"));
  } else if (strcmp(ruta, "/imu") == 0 || strcmp(ruta, "/imu/calibrar") == 0) {
    cabeceras(c, 200, "application/json");
    if (!imuOk) { c.print(F("{\"ok\":false}")); return; }
    if (strcmp(ruta, "/imu/calibrar") == 0) imu.calibrar();
    const float *a = imu.acel();
    const float *g = imu.giro();
    c.print(F("{\"ok\":true,\"acel\":["));
    decimal(c, a[0], 3); c.print(','); decimal(c, a[1], 3); c.print(','); decimal(c, a[2], 3);
    c.print(F("],\"giro\":["));
    decimal(c, g[0], 1); c.print(','); decimal(c, g[1], 1); c.print(','); decimal(c, g[2], 1);
    c.print(F("],\"inclinacion\":["));
    decimal(c, imu.inclX(), 3); c.print(','); decimal(c, imu.inclY(), 3);
    c.print(F("],\"quieto_ms\":"));
    c.print(imu.msQuieto());
    c.print('}');
  } else if (strcmp(ruta, "/almacen") == 0) {
    atenderAlmacen(c, q);
  } else if (strcmp(ruta, "/ota/ultima") == 0) {
    // El resultado vive en la RAM y el reinicio de la instalación lo borra. Si el módulo perdió
    // el WiFi justo al responder, el cliente ve un corte (000) aunque la actualización se
    // instaló: la causa del reinicio lo dice. #24
    bool instalada = !ultimaOTA.largo && diag.causa() == NOMBRES_MOTIVO[M_ACTUALIZACION];
    cabeceras(c, 200, "application/json");
    c.print(F("{\"motivo\":\""));
    c.print(instalada ? "instalada (se reinicio al terminar)" : ultimaOTA.motivo);
    c.print(F("\",\"recibido\":"));
    c.print(ultimaOTA.recibido);
    c.print(F(",\"largo\":"));
    c.print(ultimaOTA.largo);
    c.print(F(",\"segundos\":"));
    c.print(ultimaOTA.ms / 1000);
    c.print(F(",\"pausa_max_ms\":"));
    c.print(ultimaOTA.pausaMax);
    c.print(F(",\"escritura_max_ms\":"));
    c.print(ultimaOTA.escrituraMax);
    c.print(F(",\"bloque\":"));
    c.print(ultimaOTA.bloque);
    c.print('}');
  } else if (strcmp(ruta, "/ota") == 0) {
    if (strcmp(p.metodo, "POST") != 0) { error(c, 400, "Usa POST con el archivo .bin"); return; }
    if (!confirmado(c)) return;
    long b = paramNum(q, "b", 1023);  // largo de cada escritura en el módulo (3 mod 4)
    recibirOTA(c, p.largo, (b == 127 || b == 255 || b == 511) ? b : 1023);
  } else if (strcmp(ruta, "/wifi/cambiar") == 0) {
    cabeceras(c, 200, "application/json");
    c.print(F("{\"ok\":true}"));
    irAConfig = true;
  } else if (strcmp(ruta, "/confirmar") == 0) {
    pedirConfirmacion(c, q);
  } else if (strcmp(ruta, "/olvidar") == 0) {
    if (!confirmado(c)) return;
    Identidad::nuevaLlave(aj.token);  // los demás equipos tendrán que emparejarse de nuevo
    if (!guardado(c)) return;
    cabeceras(c, 200, "application/json");
    c.print(F("{\"token\":"));
    jsonTexto(c, aj.token);
    c.print('}');
  } else if (strcmp(ruta, "/reiniciar") == 0) {
    cabeceras(c, 200, "application/json");
    c.print(F("{\"ok\":true}"));
    motivoReinicio = M_PEDIDO;
    reinicio.empezar(millis(), 500);
  } else {
    error(c, 404, "No encontrado");
  }
}

// Junta lo que se responde y lo manda al módulo WiFi en trozos de hasta 512 B: cada write es
// una orden por SPI, y /estado hacía unas 80 (~80 ms de los ~150 de la respuesta). Lo que se
// lee del cliente no pasa por aquí.
class Respuesta : public WiFiClient {
public:
  explicit Respuesta(const WiFiClient &c) : WiFiClient(c) {}
  size_t write(uint8_t b) override {
    if (_n == sizeof(_b)) enviar();
    _b[_n++] = b;
    return 1;
  }
  size_t write(const uint8_t *d, size_t n) override {
    if (n > sizeof(_b) - _n) {
      enviar();
      if (n >= sizeof(_b)) return WiFiClient::write(d, n);  // lo grande (la página) va directo
    }
    memcpy(_b + _n, d, n);
    _n += n;
    return n;
  }
  void enviar() {
    if (_n) WiFiClient::write(_b, _n);
    _n = 0;
  }
private:
  uint8_t _b[512];
  size_t _n = 0;
};

void atenderCliente() {
  WiFiClient cliente = servidor.available();
  if (!cliente) return;
  Respuesta c(cliente);
  Identidad::revolver(micros());  // el instante en que llega cada petición suma azar
  Peticion p;
  diagPaso(P_CLIENTE_LEER);
  if (!leerPeticion(c, p)) { c.stop(); return; }
  Identidad::revolver(micros());
  diagRuta(p.ruta);
  diagPaso(P_CLIENTE_RESPONDER);
  codigoRespondido = 0;
  if (p.larga) error(c, 414, "La direccion es muy larga: hasta 219 letras despues del ? (las tildes cuentan 6)");
  else if (modoRed == RED_CONFIG) atenderConfig(c, p);
  else atenderNormal(c, p);
  c.enviar();
  if (p.largo > 0 && codigoRespondido >= 400) descartarCuerpo(c);
  delay(1);
  c.stop();
  diagPaso(P_CLIENTE);
  Serial.print(F("HTTP "));
  Serial.print(p.metodo);
  Serial.print(' ');
  Serial.println(p.ruta);
  if (irAConfig) { irAConfig = false; entrarConfig(0); }
}
