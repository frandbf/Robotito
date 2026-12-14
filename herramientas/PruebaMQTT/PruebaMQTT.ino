// PruebaMQTT — Prueba aparte (NO es el programa de Robotito).
//
// Comprueba que el Nano 33 IoT puede:
//   1. Conectarse al broker EMQX Serverless por MQTT con TLS (puerto 8883).
//   2. Mantener la conexión abierta y recibir mensajes del tema robotito/alerta.
//   3. Reconectarse solo si se corta el WiFi o el broker.
// Y mide lo que importa para meterlo después en Robotito:
//   - cuánto tarda la conexión TLS (bloquea: durante ese tiempo los ojos se congelarían),
//   - cuánto tarda cada mqtt.poll() en el peor caso,
//   - la memoria libre.
//
// No toca los archivos del módulo WiFi (/fs/...): no borra ni cambia los ajustes de Robotito.
//
// Uso: completa arduino_secrets.h, súbelo por USB y abre el Monitor Serie a 115200.
// Para probar la recepción: en la consola de EMQX → Online Test, publica en robotito/alerta.

#include <WiFiNINA.h>
#include <ArduinoMqttClient.h>
#include "arduino_secrets.h"

const char BROKER[] = SECRET_MQTT_BROKER;  // ej. xxxxxxxx.ala.us-east-1.emqxsl.com
const int PUERTO = 8883;
const char TEMA_ALERTA[] = "robotito/alerta";
const char TEMA_ESTADO[] = "robotito/estado";

WiFiSSLClient ssl;
MqttClient mqtt(ssl);

uint32_t ultimoIntento = 0, ultimoReporte = 0, peorPoll = 0, mensajes = 0, reconexiones = 0;

extern "C" char *sbrk(int i);
int memoriaLibre() { char tope; return &tope - reinterpret_cast<char *>(sbrk(0)); }

void conectarWiFi() {
  Serial.print(F("WiFi: conectando a "));
  Serial.println(SECRET_SSID);
  while (WiFi.begin(SECRET_SSID, SECRET_PASS) != WL_CONNECTED) {
    Serial.println(F("WiFi: falló, reintento en 5 s"));
    delay(5000);
  }
  Serial.print(F("WiFi: conectado, IP "));
  Serial.print(WiFi.localIP());
  Serial.print(F(", señal "));
  Serial.print(WiFi.RSSI());
  Serial.println(F(" dBm"));
}

bool conectarMQTT() {
  Serial.print(F("MQTT: conectando a "));
  Serial.print(BROKER);
  Serial.println(F(":8883 (TLS)..."));
  uint32_t t0 = millis();
  bool ok = mqtt.connect(BROKER, PUERTO);
  uint32_t dt = millis() - t0;
  if (!ok) {
    Serial.print(F("MQTT: NO conectó tras "));
    Serial.print(dt);
    Serial.print(F(" ms. Error "));
    Serial.print(mqtt.connectError());
    Serial.println(F("  (-2 = no se pudo abrir TLS: certificado o red; 4 = usuario o clave mal; 5 = no autorizado)"));
    return false;
  }
  Serial.print(F("MQTT: conectado en "));
  Serial.print(dt);
  Serial.println(F(" ms  <- este tiempo bloquea; en Robotito los ojos se congelarían durante él"));
  mqtt.subscribe(TEMA_ALERTA, 1);
  mqtt.beginMessage(TEMA_ESTADO);
  mqtt.print(F("{\"prueba\":\"conectado\"}"));
  mqtt.endMessage();
  Serial.print(F("MQTT: suscrito a "));
  Serial.print(TEMA_ALERTA);
  Serial.print(F(" y avisé en "));
  Serial.println(TEMA_ESTADO);
  return true;
}

void alRecibir(int largo) {
  mensajes++;
  Serial.print(F(">>> Mensaje #"));
  Serial.print(mensajes);
  Serial.print(F(" en "));
  Serial.print(mqtt.messageTopic());
  Serial.print(F(" ("));
  Serial.print(largo);
  Serial.println(F(" bytes):"));
  while (mqtt.available()) Serial.write((char)mqtt.read());
  Serial.println();
}

void setup() {
  Serial.begin(115200);
  uint32_t t = millis();
  while (!Serial && millis() - t < 4000) {}
  Serial.println(F("\n=== PruebaMQTT ==="));
  Serial.print(F("Firmware del módulo WiFi: "));
  Serial.println(WiFi.firmwareVersion());

  conectarWiFi();
  mqtt.setId("robotito-prueba");
  mqtt.setUsernamePassword(SECRET_MQTT_USUARIO, SECRET_MQTT_CLAVE);
  mqtt.setKeepAliveInterval(60 * 1000L);
  mqtt.onMessage(alRecibir);
  conectarMQTT();
  ultimoIntento = millis();
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println(F("WiFi: se cortó"));
    conectarWiFi();
  }
  if (!mqtt.connected()) {
    if (millis() - ultimoIntento > 10000) {  // reintento cada 10 s, no en cada vuelta
      ultimoIntento = millis();
      reconexiones++;
      conectarMQTT();
    }
  } else {
    uint32_t t0 = micros();
    mqtt.poll();
    uint32_t dt = micros() - t0;
    if (dt > peorPoll) peorPoll = dt;
  }

  if (millis() - ultimoReporte > 30000) {
    ultimoReporte = millis();
    Serial.print(F("[estado] MQTT "));
    Serial.print(mqtt.connected() ? F("conectado") : F("DESCONECTADO"));
    Serial.print(F(" · mensajes "));
    Serial.print(mensajes);
    Serial.print(F(" · reconexiones "));
    Serial.print(reconexiones);
    Serial.print(F(" · peor poll "));
    Serial.print(peorPoll / 1000.0, 1);
    Serial.print(F(" ms · RAM libre "));
    Serial.print(memoriaLibre());
    Serial.print(F(" B · señal "));
    Serial.print(WiFi.RSSI());
    Serial.println(F(" dBm"));
    peorPoll = 0;
  }
}
