// Prueba del módulo AHT20 + BMP280 en el Arduino Nano 33 IoT.
// Sketch independiente: sirve para comprobar el cableado antes de sumarlo a Robotito.
//
// Cableado (bus I2C principal, el mismo del ojo derecho y el IMU):
//   Módulo VCC/VIN -> 3V3      Módulo GND -> GND
//   Módulo SDA     -> A4       Módulo SCL -> A5
//
// Librerías (Gestor de librerías): "Adafruit AHTX0" y "Adafruit BMP280 Library".
// Monitor Serie a 115200 baudios.

#include <Wire.h>
#include <Adafruit_AHTX0.h>
#include <Adafruit_BMP280.h>

// Presión a nivel del mar de hoy en tu zona (hPa). Solo afecta la altitud calculada.
// Sácala de un sitio del clima (meteochile.gob.cl) para que la altitud salga bien.
#define PRESION_NIVEL_MAR 1013.25

Adafruit_AHTX0 aht;     // temperatura + humedad, dirección 0x38
Adafruit_BMP280 bmp;    // temperatura + presión, dirección 0x77 o 0x76

bool ahtOk = false, bmpOk = false;

void escanear() {
  Serial.println(F("Dispositivos en el bus I2C (A4/A5):"));
  int n = 0;
  for (uint8_t dir = 1; dir < 127; dir++) {
    Wire.beginTransmission(dir);
    if (Wire.endTransmission() == 0) {
      Serial.print(F("  0x")); Serial.print(dir, HEX);
      if (dir == 0x38) Serial.print(F("  <- AHT20 (humedad)"));
      if (dir == 0x76 || dir == 0x77) Serial.print(F("  <- BMP280 (presion)"));
      if (dir == 0x3C) Serial.print(F("  <- pantalla OLED"));
      if (dir == 0x6A) Serial.print(F("  <- IMU"));
      Serial.println();
      n++;
    }
  }
  if (n == 0) Serial.println(F("  (nada: revisa SDA/SCL y la alimentacion)"));
}

// Punto de rocío (fórmula de Magnus): temperatura a la que el aire se condensa.
float puntoRocio(float t, float h) {
  const float a = 17.62, b = 243.12;
  float g = log(h / 100.0) + a * t / (b + t);
  return b * g / (a - g);
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 4000) {}
  Wire.begin();
  Wire.setClock(400000);   // el AHT20 admite hasta 400 kHz

  escanear();

  ahtOk = aht.begin(&Wire);
  Serial.println(ahtOk ? F("AHT20 OK") : F("AHT20 no responde"));

  bmpOk = bmp.begin(0x77) || bmp.begin(0x76);
  if (bmpOk) {
    // Ajustes recomendados para clima: medición continua y filtro para valores estables.
    bmp.setSampling(Adafruit_BMP280::MODE_NORMAL,
                    Adafruit_BMP280::SAMPLING_X2,    // temperatura
                    Adafruit_BMP280::SAMPLING_X16,   // presión
                    Adafruit_BMP280::FILTER_X16,
                    Adafruit_BMP280::STANDBY_MS_500);
  }
  Serial.println(bmpOk ? F("BMP280 OK") : F("BMP280 no responde"));
  Serial.println();
}

void loop() {
  if (ahtOk) {
    sensors_event_t hum, temp;
    aht.getEvent(&hum, &temp);
    float t = temp.temperature, h = hum.relative_humidity;
    Serial.print(F("AHT20   temp: ")); Serial.print(t, 1); Serial.print(F(" C   humedad: "));
    Serial.print(h, 1); Serial.print(F(" %   punto de rocio: "));
    Serial.print(puntoRocio(t, h), 1); Serial.println(F(" C"));
  }
  if (bmpOk) {
    Serial.print(F("BMP280  temp: ")); Serial.print(bmp.readTemperature(), 1);
    Serial.print(F(" C   presion: ")); Serial.print(bmp.readPressure() / 100.0, 1);
    Serial.print(F(" hPa   altitud aprox: ")); Serial.print(bmp.readAltitude(PRESION_NIVEL_MAR), 0);
    Serial.println(F(" m"));
  }
  Serial.println();
  delay(2000);
}
