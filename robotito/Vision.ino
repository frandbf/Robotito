// Vision.ino — Lo que ve la cámara, ya procesado por el Mac (mac/robotito-vision)
//
// El Mac analiza el video de la ESP32-CAM y manda por UDP (puerto 4210) un paquete de 40 bytes,
// ~15 veces por segundo si ve una cara y ~2 por segundo si no:
//   "RBV1" + llave de visión (32, GET /vision/token; #4) + banderas + x + y + ambiente
//   banderas: bit 0 = ve una cara · bit 1 = la pieza está oscura
//   x, y:     dónde está la cara, de -100 a 100 (x > 0: a la derecha de Robotito visto de frente;
//             y > 0: abajo), ya convertido a hacia dónde deben mirar los ojos
//   ambiente: % del brillo de la pantalla según la luz de la pieza (100 = normal)
// Va por UDP y no por HTTP porque una petición HTTP 15 veces por segundo bajaría los cuadros
// de los ojos a la mitad; un paquete UDP casi no cuesta.

// (Las variables están en robotito.ino: el .ino principal va primero al compilar.)

// Llamar cada vez que se conecta al WiFi
void iniciarVision() {
  udpVision.stop();
  visionLista = udpVision.begin(PUERTO_VISION);
}

bool visionActiva() { return visionUltimo != 0 && millis() - visionUltimo < 5000; }
bool caraReciente(uint32_t ms) { return visionCara != 0 && millis() - visionCara < ms; }

void revisarVision() {
  if (!visionLista) return;
  static uint32_t ultima = 0;
  if (millis() - ultima < 15) return;  // no hace falta preguntarle al módulo WiFi en cada vuelta
  ultima = millis();
  for (int i = 0; i < 4; i++) {        // si se juntaron varios, se queda con el último
    int n = udpVision.parsePacket();
    if (n <= 0) return;
    if (n != LARGO_VISION) continue;   // parsePacket descarta lo que no se leyó
    uint8_t b[LARGO_VISION];
    if (udpVision.read(b, LARGO_VISION) != LARGO_VISION) continue;
    if (memcmp(b, "RBV1", 4) != 0) continue;
    char llave[33];
    memcpy(llave, b + 4, 32);
    llave[32] = '\0';
    if (!mismaLlave(llave, aj.tokenVision)) continue;

    visionUltimo = millis();
    paquetesVision++;
    visionOscuro = b[36] & 2;
    boca.setAmbiente(constrain(b[39], 10, 100));
    if (b[36] & 1) {
      if (!caraReciente(1000)) visionCaraDesde = millis();  // la cara recién apareció
      visionCara = millis();
      // Dormido: si te ve 2 s seguidos, despierta (como cuando lo mueven)
      if (ojos.expresion() == DURMIENDO && !ojos.ocupado() && millis() - visionCaraDesde > 2000)
        ojos.iniciarSecuencia("despertar", 1);
      // Con un aviso o un QR los ojos miran la pantalla de la boca; dormido no mira nada
      if (ojos.aviso() == AVISO_NINGUNO && !boca.hayEspecial() && ojos.expresion() != DURMIENDO &&
          !visionPausa.corre(millis()))
        ojos.mirar((int8_t)b[37] / 100.0f, (int8_t)b[38] / 100.0f, 500);
    }
  }
}

// Una vez por segundo: si el Mac dejó de mandar, todo vuelve a lo normal
void vencerVision() {
  if (visionActiva()) return;
  boca.setAmbiente(100);
  visionOscuro = false;
}

// ---- GET /reaccion: lo que decide el Mac al ver algo (saludar, ponerse tímido...) -----
//   e=feliz&ms=3000   expresión por un rato, hasta 10 min (luego vuelve a la que tenía)
//   t=Hola            texto en la boca; v=1 (por defecto) lo "dice" con el zumbador, v=0 solo lo muestra
//   mx=0.9&my=0.5&mms=2500   mirar hacia un punto ese rato
//   pausa=3000        deja de seguir la cara ese rato (para que pueda desviar la mirada)
//   f=1               aunque esté ocupado o sea de noche (solo el guardián)
// 409 si hay un aviso, una alerta, un chiste o un QR en pantalla, o es de noche: el Mac lo
// intenta de nuevo más tarde o lo deja pasar.
void atenderReaccion(WiFiClient &c, const char *q) {
  bool forzar = paramNum(q, "f", 0) == 1;
  if (!forzar && (ojos.aviso() != AVISO_NINGUNO || boca.hayEspecial() || noche)) {
    error(c, 409, noche ? "Es de noche" : "Ocupado");
    return;
  }
  char nombre[16], raw[200], texto[53], mx[12], my[12];
  long ms = constrain(paramNum(q, "ms", 3000), 500L, 600000L);  // hasta 10 min (Claude trabajando)
  Expresion e = NUM_EXPRESIONES;
  if (param(q, "e", nombre, sizeof(nombre)) && nombre[0]) {
    e = Ojos::buscarExpresion(String(nombre));
    if (e == NUM_EXPRESIONES) { noEntiendo(); error(c, 404, "expresion desconocida"); return; }
  }
  ultimaOrden = millis();
  if (e != NUM_EXPRESIONES) ojos.expresionTemporal(e, ms);
  long pausa = constrain(paramNum(q, "pausa", 0), 0L, 20000L);
  if (pausa > 0) visionPausa.empezar(millis(), pausa);
  if (param(q, "mx", mx, sizeof(mx)) && mx[0]) {
    param(q, "my", my, sizeof(my));
    ojos.mirar(aNumero(mx), aNumero(my), constrain(paramNum(q, "mms", 2000), 300L, 20000L));
  }
  param(q, "t", raw, sizeof(raw));
  textoLegible(raw, texto, sizeof(texto));
  if (texto[0]) {
    if (paramNum(q, "v", 1) == 1) decir(texto);           // suena la voz, no el cambio de cara
    else boca.mensaje(texto, BOCA_BLANCO, ms + 2000);
  }
  enviarEstado(c);
}
