// Puente USB <-> TX1/RX0 en el Nano 33 IoT, para grabar el ESP32-CAM desde el Mac.
// Se usa solo para la primera carga; después se vuelve a subir robotito/robotito.ino.
//
//   Nano TX1 (D1) -> ESP32-CAM U0R      Nano RX0 (D0) <- ESP32-CAM U0T
//   GND común                            ESP32-CAM IO0 -> GND al presionar RST = modo carga
//
// La velocidad de TX1/RX0 sigue a la que pida el Mac (el cargador puede cambiarla).

uint32_t baudActual = 115200;

void setup() {
  Serial.begin(115200);
  Serial1.begin(baudActual);
  pinMode(LED_BUILTIN, OUTPUT);
}

void loop() {
  uint32_t b = Serial.baud();
  if (b >= 9600 && b != baudActual && b != 1200) {  // 1200 = reinicio del propio Nano
    baudActual = b;
    Serial1.end();
    Serial1.begin(baudActual);
  }

  uint8_t buf[64];
  int n = Serial.available();
  if (n > 0) {
    n = Serial.readBytes(buf, min(n, (int)sizeof(buf)));
    Serial1.write(buf, n);
    digitalWrite(LED_BUILTIN, HIGH);
  }
  n = Serial1.available();
  if (n > 0) {
    n = Serial1.readBytes(buf, min(n, (int)sizeof(buf)));
    Serial.write(buf, n);
    digitalWrite(LED_BUILTIN, LOW);
  }
}
