// Ajustes.h — Lo que Robotito recuerda aunque lo desenchufen, y lo que lo hace único
//
// Los ajustes se guardan en la memoria del módulo WiFi (NINA, firmware 1.5.0 o superior),
// no en la del procesador: así sobreviven a una actualización y a una carga por USB.
//
// Identidad de cada unidad (no hay que configurar nada al fabricarlas):
//   - nombre en la red y de su WiFi propio: "robotito-4f2a" / "Robotito-4F2A" (de la MAC)
//   - clave del WiFi propio: 10 letras al azar, creadas la primera vez y guardadas
//     (una clave calculada a partir de la placa se podría deducir sabiendo cómo se calcula)
#pragma once

#include <Arduino.h>
#include <WiFiNINA.h>

uint32_t crc32(uint32_t crc, const uint8_t *d, size_t n);  // Logica.h

struct Ajustes {
  uint16_t version = 1;
  char ssid[33] = "";
  char clave[65] = "";
  char nombre[25] = "";        // nombre en la red, sin ".local" (vacío = el de fábrica)
  char token[33] = "";         // llave que reciben los equipos emparejados
  uint8_t volumen = 30;
  uint8_t brillo = 80;
  bool sonido = true;
  float altitud = NAN;         // metros sobre el mar (NAN = no la sabemos)
  int16_t zonaMin = 0;         // diferencia con la hora UTC, en minutos (Chile: -180 o -240)
  bool zonaOk = false;
  bool nocheOn = true;         // de noche: sin sonido y pantallas tenues
  uint8_t nocheDesde = 22, nocheHasta = 8;
  bool imuCalibrada = false;
  int8_t imuEjeX = 1, imuSignoX = 1, imuEjeY = 0, imuSignoY = 1;
  uint32_t hzOjo[2] = {1000000, 1000000};  // velocidad I2C de cada ojo (baja sola si falla)
  bool recienConfigurado = false;          // al conectar por 1ª vez, muestra el QR de su página
  char tokenAlertas[33] = "";              // llave que solo sirve para POST /alerta (Make.com)
  uint8_t estiloOjos = 1;                  // 0 = clásico, 1 = dibujo (v2.4)
  // Reacciones al clima y al WiFi (v2.5). Temperaturas en décimas de grado.
  bool reacClima = true, reacWifi = true, reacSonido = true;
  int16_t tFrio10 = 190, tIdealDesde10 = 210, tIdealHasta10 = 230, tCalor10 = 255;
  uint8_t humSeca = 40, humHumeda = 60;
  int16_t tAjuste10 = 0;                   // corrección del sensor (se calienta dentro del robot)
  char claveRed[11] = "";                  // clave del WiFi propio (v2.8; vacía = crear una)
  char tokenVision[33] = "";               // llave que solo sirve para la visión del Mac (#4)
  // Al agregar un campo: va al final, y FIN_AJUSTES debe nombrar al último.
};

// Bytes con datos (sin el relleno final que agrega el compilador). Se guarda este largo:
// así una versión nueva sabe exactamente qué campos traía el archivo.
#define FIN_AJUSTES (offsetof(Ajustes, tokenVision) + 33)

// ---- Archivos en la memoria del módulo WiFi ------------------------------------
// Aprendido midiendo con WiFiNINA 2.1.1 + firmware 1.5.0 (ver docs en el README):
//   - "Preferences" del módulo NO conserva los datos al reiniciar: se usan archivos.
//   - WiFiDrv::fileOperation calcula mal el relleno de la orden de escritura: solo se
//     guarda bien si (largo del nombre + largo del bloque) deja resto 1 al dividir por 4.
//     Si no, el último byte queda en 0 o la comunicación se desordena del todo.
//     Regla de este programa: nombres de archivo de largo 2 (mod 4), como "/fs/UPDATE.BIN"
//     (14) o "/fs/ajuste" (10), y bloques de largo 3 (mod 4): 3, 63, 127...
//   - leer: se hace en trozos de 127 bytes (el largo de la respuesta es de 1 byte).
//   - el módulo agrega al final del archivo: hay que borrarlo antes de reescribir.
//   - B = largo de cada escritura (3 mod 4). Cada escritura abre y cierra el archivo en el
//     módulo: con bloques grandes son muchas menos (la actualización usa uno mayor).
template <size_t B>
class EscritorNinaB {
  static_assert(B % 4 == 3, "el bloque debe dejar resto 3 al dividir por 4");
public:
  explicit EscritorNinaB(const char *archivo) : _archivo(archivo), _nombreOk(strlen(archivo) % 4 == 2) {
    WiFiStorage.remove(archivo);
  }

  void agregar(const uint8_t *d, size_t n) {
    while (n) {
      size_t k = min(n, sizeof(_buf) - _n);
      memcpy(_buf + _n, d, k);
      _n += k; d += k; n -= k;
      // Se guardan bloques de 127 dejando al menos 12 bytes para poder cerrar bien
      while (_n >= BLOQUE + 12) {
        escribir(_buf, BLOQUE);
        memmove(_buf, _buf + BLOQUE, _n - BLOQUE);
        _n -= BLOQUE;
      }
    }
  }

  // Lo que queda se parte en trozos de largo 3 (mod 4): siempre se puede si son >= 12 bytes
  // (o si todo el archivo es de largo 3 mod 4). Devuelve false si no se pudo.
  bool terminar() {
    if (!_nombreOk) return false;
    size_t i = 0;
    while (_n - i > 0) {
      size_t resto = _n - i;
      size_t k = (resto % 4 == 3) ? resto : 3;
      if (k > resto) return false;
      escribir(_buf + i, k);
      i += k;
    }
    _n = 0;
    return true;
  }

  uint32_t escrito() const { return _pos; }

  static const size_t BLOQUE = B;
  uint32_t escrituraMaxMs = 0;  // la escritura más lenta (diagnóstico de la actualización)

  // Lee un archivo en trozos de 127 bytes (sirve para cualquier B)
  static void leer(const char *archivo, uint32_t desde, uint8_t *buf, uint32_t n) {
    for (uint32_t p = 0; p < n; p += BLOQUE) {
      WiFiStorage.read(archivo, desde + p, buf + p, min((uint32_t)BLOQUE, n - p));
    }
  }

private:
  const char *_archivo;
  bool _nombreOk;
  uint8_t _buf[BLOQUE + 12 + 64];
  size_t _n = 0;
  uint32_t _pos = 0;

  void escribir(const uint8_t *p, size_t k) {
    if (!_nombreOk) return;
    uint32_t t = millis();
    WiFiStorage.write(_archivo, _pos, (uint8_t *)p, k);
    escrituraMaxMs = max(escrituraMaxMs, millis() - t);
    _pos += k;
  }
};
using EscritorNina = EscritorNinaB<127>;

// ¿Un archivo de ajustes de enDisco bytes puede traer largo bytes de datos tras su cabecera de 12?
// Se resta de enDisco (>= 16) en vez de sumar a largo: 12 + largo daba la vuelta con un archivo
// corrupto y el CRC leía fuera del búfer (#7).
inline bool largoCabe(uint32_t largo, uint32_t enDisco) { return largo >= 4 && largo <= enDisco - 12; }

// Los ajustes se guardan en /fs/ajuste.
// Para no quedar sin ajustes si se corta la luz justo al guardar: se escribe a un archivo
// temporal, se comprueba, y recién ahí reemplaza al anterior.
class Almacen {
public:
  bool begin() {
    _ok = WiFi.status() != WL_NO_MODULE;
    return _ok;
  }
  bool ok() const { return _ok; }

  bool cargar(Ajustes &a) {
    if (!_ok) return false;
    return leer(ARCHIVO, a) || leer(TEMPORAL, a);  // el temporal, si se cortó al reemplazar
  }

  // Devuelve si quedó guardado. Si no, el módulo conserva los ajustes anteriores y los nuevos
  // solo viven en la RAM hasta reiniciar (#7).
  bool guardar(const Ajustes &a) {
    if (!_ok) return false;
    uint8_t buf[TOTAL];
    memset(buf, 0, sizeof(buf));
    uint32_t largo = FIN_AJUSTES, crc = crc32(0, (const uint8_t *)&a, FIN_AJUSTES);
    memcpy(buf, &MAGIA, 4);
    memcpy(buf + 4, &largo, 4);
    memcpy(buf + 8, &crc, 4);
    memcpy(buf + 12, &a, sizeof(Ajustes));
    EscritorNina e(TEMPORAL);
    e.agregar(buf, TOTAL);
    if (!e.terminar()) return false;
    Ajustes prueba;
    if (!leer(TEMPORAL, prueba)) return false;  // no quedó bien: se conserva el anterior
    WiFiStorage.remove(ARCHIVO);
    WiFiStorage.rename(TEMPORAL, ARCHIVO);  // si no se renombra, cargar() lee el temporal
    return true;
  }

  void borrarTodo() {
    if (!_ok) return;
    WiFiStorage.remove(ARCHIVO);
    WiFiStorage.remove(TEMPORAL);
  }

private:
  static constexpr const char *ARCHIVO = "/fs/ajuste";       // largo 10: ver EscritorNina
  static constexpr const char *TEMPORAL = "/fs/ajuste_tmp";  // largo 14
  static const uint32_t MAGIA = 0x31544252UL;  // "RBT1"
  static const uint32_t TOTAL = (12 + sizeof(Ajustes) + 3) & ~3UL;
  bool _ok = false;

  // Archivos de una versión anterior del programa (más cortos): los campos nuevos quedan
  // con su valor de fábrica.
  bool leer(const char *archivo, Ajustes &a) {
    uint32_t enDisco = 0;
    if (!WiFiStorage.exists(archivo, &enDisco) || enDisco < 16 || enDisco > 1024) return false;
    uint8_t *buf = (uint8_t *)malloc(enDisco);
    if (!buf) return false;
    EscritorNina::leer(archivo, 0, buf, enDisco);
    uint32_t magia, largo, crc;
    memcpy(&magia, buf, 4);
    memcpy(&largo, buf + 4, 4);
    memcpy(&crc, buf + 8, 4);
    bool bien = magia == MAGIA && largoCabe(largo, enDisco) && crc32(0, buf + 12, largo) == crc &&
                ((Ajustes *)(buf + 12))->version == 1;
    if (bien) {
      Ajustes nuevo;  // valores de fábrica para lo que el archivo no traiga
      memcpy(&nuevo, buf + 12, min((size_t)largo, (size_t)FIN_AJUSTES));
      a = nuevo;
    }
    free(buf);
    return bien;
  }
};

namespace Identidad {

inline uint32_t mezclar(uint32_t h, uint32_t v) {
  h ^= v;
  h *= 0x5BD1E995UL;
  h ^= h >> 15;
  h *= 0x27D4EB2DUL;
  h ^= h >> 13;
  return h;
}

// Número de serie único de 128 bits del SAMD21
inline uint32_t serie(int i) {
  static const uint32_t DIR[4] = {0x0080A00C, 0x0080A040, 0x0080A044, 0x0080A048};
  return *(volatile uint32_t *)DIR[i & 3];
}

// "4F2A": los dos últimos bytes de la MAC del WiFi (también aparecen en el router)
inline void sufijo(char *out) {
  byte mac[6];
  WiFi.macAddress(mac);  // WiFiNINA la entrega al revés: mac[0] es el último byte
  snprintf(out, 5, "%02X%02X", mac[1], mac[0]);
}

// Reserva de azar de 128 bits. El SAMD21 no trae generador de hardware, así que parte del
// número de serie (no se puede leer desde la red) y se revuelve con el ruido de las entradas
// analógicas libres (A0–A3) y con el instante exacto de cada petición que llega (revolver()).
inline uint32_t *reserva() {
  static uint32_t s[4] = {0x524F424FUL ^ serie(0), serie(1), serie(2), serie(3)};
  return s;
}

inline void revolver(uint32_t v) {
  uint32_t *s = reserva();
  for (int i = 0; i < 4; i++) {
    s[i] = mezclar(s[i] ^ v, s[(i + 1) & 3]);
    v = s[i];
  }
}

// Números al azar para las llaves, las claves y los códigos de emparejamiento
inline uint32_t azar() {
  for (int k = 0; k < 16; k++) revolver(micros() ^ ((uint32_t)analogRead(A0 + (k & 3)) << 20));
  uint32_t *s = reserva();
  revolver(s[3]);
  return s[0] ^ s[2];
}

// Clave del WiFi propio: 10 letras sin las que se confunden (0/O, 1/l/I) ≈ 49 bits
inline void nuevaClaveRed(char *out) {
  static const char LETRAS[] = "abcdefghjkmnpqrstuvwxyz23456789";
  for (int i = 0; i < 10; i++) out[i] = LETRAS[azar() % (sizeof(LETRAS) - 1)];
  out[10] = '\0';
}

inline void nuevaLlave(char *out) {  // 32 caracteres hexadecimales = 128 bits
  for (int i = 0; i < 4; i++) snprintf(out + i * 8, 9, "%08lx", (unsigned long)azar());
}

}  // namespace Identidad
