// Plantilla: cópiala como arduino_secrets.h (ese archivo no se sube a git) y completa tus datos.
// Todo es opcional: sin arduino_secrets.h, Robotito arranca con su propia red y un QR para
// elegir tu WiFi desde el celular (ver README → "Primera vez").

// WiFi de fábrica (2,4 GHz): se usa solo la primera vez; luego manda lo que guardaste en su página.
#define SECRET_SSID ""
#define SECRET_PASS ""

// Alertas por MQTT (EMQX Serverless u otro broker con TLS en el puerto 8883).
// Sin estas líneas, Robotito funciona igual, pero sin MQTT.
// #define SECRET_MQTT_BROKER  "xxxxxxxx.ala.us-east-1.emqxsl.com"
// #define SECRET_MQTT_USUARIO "robotito"
// #define SECRET_MQTT_CLAVE   "una-clave-larga"
// #define SECRET_MQTT_TEMA    "robotito/alerta"
