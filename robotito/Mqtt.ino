// Mqtt.ino — Alertas desde internet por MQTT (EMQX Serverless), sin túnel ni Mac.
//
// Robotito abre UNA conexión MQTT con TLS hacia el broker y la deja abierta; Make publica en
// el tema robotito/alerta (API HTTP de EMQX) y el mensaje llega al tiro. Desde internet nadie
// puede llegar a Robotito: es él quien sale.
//
// Se activa solo si arduino_secrets.h define SECRET_MQTT_BROKER, SECRET_MQTT_USUARIO y
// SECRET_MQTT_CLAVE (y opcionalmente SECRET_MQTT_TEMA). Sin eso, este archivo no hace nada.
//
// Mensaje: el mismo JSON de POST /alerta ({"tipo":"error","mensaje":..,"submensaje":..}).
// Si llega texto plano, se muestra igual como alerta de error (para no perder avisos).
//
// Ojo: la conexión TLS tarda de 2 a 13 s y bloquea (los ojos se quedan quietos): la hace el
// módulo WiFi y WiFiNINA no tiene una versión sin espera. Pasa solo al conectarse: al encender y
// si se corta. Para que la pausa se entienda, antes pone cara de «pensando» y "Conectando
// alertas..." (#25). Reintentos cada 10 s, 20 s, 40 s... hasta 5 min.
// El módulo WiFi alimenta el watchdog mientras espera (setFeedWatchdogFunc).

#if CON_MQTT

#ifndef SECRET_MQTT_TEMA
#define SECRET_MQTT_TEMA "robotito/alerta"
#endif

WiFiSSLClient mqttSSL;
MqttClient mqtt(mqttSSL);

bool mqttEstabaConectado = false;
Plazo mqttReintento;  // apagado: puede intentar conectarse ya
Plazo mqttPreparando;  // la cara de «pensando» alcanza a verse antes de la pausa (#25)
uint32_t mqttEspera = 10000, mqttUltimoPoll = 0, mqttUltimaConexionMs = 0;
uint16_t mqttAlertas = 0, mqttConexiones = 0, mqttFallos = 0;
int mqttUltimoError = 0;

// Texto plano (no JSON): alerta de error. Quita los * del formato de Make y parte el texto en
// mensaje (hasta ~40 letras, cortando en un espacio) y submensaje (el resto).
void mqttTextoPlano(const char *txt, Alerta &a) {
  memset(&a, 0, sizeof(a));
  a.duracion = -1;
  strcpy(a.tipo, "error");
  strcpy(a.origen, "MQTT");
  char limpio[sizeof(a.mensaje) + sizeof(a.submensaje)];
  size_t n = 0;
  for (const char *s = txt; *s && n + 1 < sizeof(limpio); s++) {
    char ch = *s;
    if (ch == '*' || ch == '\r' || ch == '\n' || ch == '\t') ch = ' ';
    if (ch == ' ' && (n == 0 || limpio[n - 1] == ' ')) continue;  // sin espacios repetidos
    limpio[n++] = ch;
  }
  while (n && limpio[n - 1] == ' ') n--;
  limpio[n] = '\0';
  size_t corte = n;
  if (n > 40) {
    corte = 40;
    while (corte > 10 && limpio[corte] != ' ') corte--;
    if (limpio[corte] != ' ') {  // sin espacios: corta sin partir una letra UTF-8
      corte = 40;
      while (corte && (limpio[corte] & 0xC0) == 0x80) corte--;
    }
  }
  size_t m = min(corte, sizeof(a.mensaje) - 1);
  memcpy(a.mensaje, limpio, m);
  a.mensaje[m] = '\0';
  const char *resto = limpio + corte;
  while (*resto == ' ') resto++;
  strncpy(a.submensaje, resto, sizeof(a.submensaje) - 1);
}

void mqttAlRecibir(int largo) {
  if (strcmp(mqtt.messageTopic().c_str(), SECRET_MQTT_TEMA) != 0 || largo > 512) {
    while (mqtt.available()) mqtt.read();  // otro tema o demasiado largo: se descarta
    return;
  }
  char cuerpo[513];
  int n = 0;
  while (mqtt.available() && n < 512) cuerpo[n++] = (char)mqtt.read();
  cuerpo[n] = '\0';

  const char *s = cuerpo;
  while (*s == ' ' || *s == '\r' || *s == '\n' || *s == '\t') s++;
  Alerta a;
  if (*s == '{') {
    if (!leerAlertaJSON(s, a)) { noEntiendo(); Serial.println(F("MQTT: JSON invalido")); return; }
    if (!a.origen[0]) strcpy(a.origen, "MQTT");
  } else {
    mqttTextoPlano(s, a);
  }
  long seg = mostrarAlerta(a);
  if (seg < 0) { noEntiendo(); Serial.println(F("MQTT: alerta sin tipo valido o sin mensaje")); return; }
  mqttAlertas++;
  Serial.print(F("MQTT: alerta "));
  Serial.println(a.tipo);
}

void mqttConectar() {
  bool primera = mqttConexiones == 0 && mqttFallos == 0;

  mqtt.setId(nombreRed);  // robotito-xxxx: uno distinto por placa
  mqtt.setUsernamePassword(SECRET_MQTT_USUARIO, SECRET_MQTT_CLAVE);
  mqtt.setKeepAliveInterval(60 * 1000L);
  mqtt.setConnectionTimeout(15 * 1000L);
  mqtt.onMessage(mqttAlRecibir);

  Serial.println(F("MQTT: conectando..."));
  uint32_t t0 = millis();
  bool ok = mqtt.connect(SECRET_MQTT_BROKER, 8883);
  mqttUltimaConexionMs = millis() - t0;
  if (ok) ok = mqtt.subscribe(SECRET_MQTT_TEMA, 1);

  if (ok) {
    mqttEstabaConectado = true;
    mqttConexiones++;
    mqttEspera = 10000;
    mqttUltimoError = 0;
    Serial.print(F("MQTT: conectado en "));
    Serial.print(mqttUltimaConexionMs);
    Serial.println(F(" ms"));
    if (noche) {
    } else if (primera) {
      mostrarDireccion(12000);  // "Conectando alertas..." la tapó
    } else {
      boca.mensaje("Alertas conectadas", BOCA_BLANCO, 3000);
    }
  } else {
    mqttUltimoError = mqtt.connectError();
    mqttFallos++;
    mqtt.stop();
    Serial.print(F("MQTT: no conecto (error "));
    Serial.print(mqttUltimoError);
    Serial.print(F("), reintento en "));
    Serial.print(mqttEspera / 1000);
    Serial.println(F(" s"));
    mqttReintento.empezar(millis(), mqttEspera);
    mqttEspera = min(mqttEspera * 2, 300000UL);
  }
}

void revisarMqtt() {
  if (modoRed != RED_OK) {  // sin WiFi: suelta la conexión y espera a que vuelva
    if (mqttEstabaConectado) { mqtt.stop(); mqttEstabaConectado = false; }
    mqttReintento.empezar(millis(), 3000);  // al volver el WiFi, deja respirar 3 s
    mqttPreparando.apagar();
    return;
  }
  if (mqtt.connected()) {
    if (millis() - mqttUltimoPoll < 50) return;  // ~20 veces por segundo basta
    mqttUltimoPoll = millis();
    mqtt.poll();
    return;
  }
  if (mqttEstabaConectado) {  // se cortó (broker o internet)
    mqttEstabaConectado = false;
    mqtt.stop();
    Serial.println(F("MQTT: se corto la conexion"));
    mqttReintento.empezar(millis(), 2000);
    return;
  }
  if (mqttReintento.corre(millis())) return;
  if (boca.hayEspecial()) { mqttReintento.empezar(millis(), 5000); return; }  // no tapar un QR o una alerta
  if (!mqttPreparando.activo()) {  // primero se ve que va a pensar; conecta en el ciclo siguiente
    if (!noche) {
      boca.mensaje("Conectando alertas...", BOCA_BLANCO, 8000);
      if (!ojos.ocupado()) ojos.expresionTemporal(PENSANDO, 700);  // al terminar la pausa, vuelve sola
    }
    mqttPreparando.empezar(millis(), 600);
    return;
  }
  if (!mqttPreparando.vencio(millis())) return;
  mqttConectar();
}

void imprimirMqttJSON(Print &c) {
  c.print(F(",\"mqtt\":{\"conectado\":"));
  c.print(mqtt.connected() ? F("true") : F("false"));
  c.print(F(",\"alertas\":"));
  c.print(mqttAlertas);
  c.print(F(",\"conexiones\":"));
  c.print(mqttConexiones);
  c.print(F(",\"fallos\":"));
  c.print(mqttFallos);
  c.print(F(",\"ultimo_error\":"));
  c.print(mqttUltimoError);
  c.print(F(",\"conectar_ms\":"));
  c.print(mqttUltimaConexionMs);
  c.print('}');
}

#else

void revisarMqtt() {}
void imprimirMqttJSON(Print &c) { c.print(F(",\"mqtt\":null")); }

#endif
