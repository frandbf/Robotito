// Red.ino — WiFi sin bloquear, modo configuración (red propia + portal) y nombre en la red
//
// Nada aquí detiene la animación: WiFi.begin() se llama sin espera (setTimeout(0)) y el
// estado se revisa en cada vuelta. Si no logra conectarse:
//   - sigue reintentando cada 20 s (nunca reinicia la placa por eso)
//   - si desde que encendió nunca se conectó y lleva 3 min, abre el modo configuración
//     5 min (por si cambiaron la clave del WiFi) y luego vuelve a intentar.
// Modo configuración a pedido: sin WiFi guardado, o pulsando reset dos veces.

bool servidorIniciado = false;

void iniciarServidor() {
  if (servidorIniciado) return;
  servidor.begin();
  servidorIniciado = true;
}

void empezarConexion() {
  modoRed = RED_CONECTANDO;
  inicioIntento = millis();
  ultimaRevisionRed = 0;
  if (!sinRedDesde) sinRedDesde = millis();
  WiFi.setHostname(nombreRed);
  WiFi.setTimeout(0);  // begin() no espera: el loop sigue y el estado se revisa después
  WiFi.begin(aj.ssid, aj.clave);
  Serial.print(F("Conectando a "));
  Serial.println(aj.ssid);
}

// Anuncia el nombre en la red (mDNS), como hacen las impresoras: robotito-4f2a.local.
// El servicio "_robotito" permite que la app del Mac encuentre a cada Robotito.
void anunciarNombre() {
  mdns.begin(WiFi.localIP(), nombreRed);
  mdns.removeAllServiceRecords();
  char servicio[40];
  snprintf(servicio, sizeof(servicio), "%s._http", ssidAP);
  mdns.addServiceRecord(servicio, 80, MDNSServiceTCP);
  snprintf(servicio, sizeof(servicio), "%s._robotito", ssidAP);
  mdns.addServiceRecord(servicio, 80, MDNSServiceTCP);
}

// "Abre robotito-4f2a.local o 192.168.1.50": cómo encontrarlo. Al conectarse por primera vez
// y otra vez cuando termina la primera conexión de las alertas, que lo tapa (Mqtt.ino).
void mostrarDireccion(uint32_t ms) {
  IPAddress ip = WiFi.localIP();
  char m[53];
  snprintf(m, sizeof(m), "Abre %s.local o %d.%d.%d.%d", nombreRed, ip[0], ip[1], ip[2], ip[3]);
  boca.mensaje(m, BOCA_BLANCO, ms);
}

void alConectar() {
  modoRed = RED_OK;
  intentosRed = 0;
  sinRedDesde = 0;
  WiFi.noLowPowerMode();  // radio siempre despierta: respuestas más rápidas y estables
  iniciarServidor();
  anunciarNombre();
  iniciarVision();
  bool primera = !yaConecto;
  yaConecto = true;

  IPAddress ip = WiFi.localIP();
  char url[32], m[53];
  snprintf(url, sizeof(url), "http://%d.%d.%d.%d/", ip[0], ip[1], ip[2], ip[3]);
  Serial.print(F("Conectado. Abre http://"));
  Serial.print(nombreRed);
  Serial.print(F(".local  o  "));
  Serial.println(url);

  if (aj.recienConfigurado) {
    // Recién configurado desde el celular: QR para abrir su página (sirve también en Android)
    aj.recienConfigurado = false;
    almacen.guardar(aj);
    boca.mostrarQR(url);
    qrUrl.empezar(millis(), 120000UL);
    snprintf(m, sizeof(m), "Listo! Escanea o abre %s.local", nombreRed);
    boca.mensaje(m, rgb565(90, 255, 160), 120000UL);
    ojos.expresionTemporal(FELIZ, 3000);
  } else if (primera) {
    mostrarDireccion(15000);
  } else {
    boca.mensaje("WiFi de vuelta", BOCA_BLANCO, 4000);
  }
}

void revisarRed() {
  switch (modoRed) {
    case RED_SIN_MODULO:
      return;

    case RED_CONFIG:
      atenderDNS();
      // Modo configuración temporal (por no poder conectarse): vuelve a intentar con el
      // WiFi guardado, salvo que haya alguien conectado configurando
      if (configDura.cumplido(millis()) && WiFi.status() != WL_AP_CONNECTED) {
        Serial.println(F("Fin del modo configuracion: vuelvo a intentar con el WiFi guardado"));
        boca.quitarEspecial();
        boca.mensaje("");
        udpDns.stop();
        WiFi.disconnect();
        servidorIniciado = false;
        sinRedDesde = millis();
        empezarConexion();
      }
      return;

    case RED_CONECTANDO: {
      if (millis() - ultimaRevisionRed < 250) return;
      ultimaRevisionRed = millis();
      uint8_t st = WiFi.status();
      if (st == WL_CONNECTED && WiFi.localIP() != IPAddress(0, 0, 0, 0)) {
        alConectar();
        return;
      }
      if (st == WL_NO_MODULE) {  // el módulo WiFi dejó de responder: solo esto amerita reiniciar
        static uint8_t sinModulo = 0;
        if (++sinModulo > 40) diag.reiniciar(M_SIN_MODULO);
        return;
      }
      // Recién encendido, el primer intento falla a los ~1,6 s (WL_CONNECT_FAILED) y el
      // siguiente conecta: se reintenta al tiro en vez de esperar los 20 s. Solo los 3 primeros,
      // para que una clave mala no reintente cada 2 s. #26
      bool reintentarYa = st == WL_CONNECT_FAILED && intentosRed < 3;
      if (!reintentarYa && millis() - inicioIntento < 20000) return;
      intentosRed++;
      Serial.print(F("No conecta (intento "));
      Serial.print(intentosRed);
      Serial.println(F(")"));
      if (!yaConecto && millis() - sinRedDesde > 180000UL) {
        entrarConfig(5UL * 60000UL);
        return;
      }
      WiFi.disconnect();
      empezarConexion();
      return;
    }

    case RED_OK:
      diagPaso(P_MDNS);
      mdns.run();
      diagPaso(P_WIFI);
      if (millis() - ultimaRevisionRed < 5000) return;
      ultimaRevisionRed = millis();
      if (WiFi.status() == WL_CONNECTED) return;
      Serial.println(F("WiFi perdido, reconectando..."));
      boca.mensaje("Perd\xA1 el WiFi, reconectando...", BOCA_ALERTA, 8000);
      sinRedDesde = millis();
      intentosRed = 0;
      WiFi.disconnect();
      empezarConexion();
      return;
  }
}

// ---- Modo configuración ----------------------------------------------------

// Busca las redes cercanas (para ofrecerlas en la página) y crea la red propia.
// ms = 0: hasta que el usuario configure; si no, por ese tiempo.
void entrarConfig(uint32_t ms) {
  Serial.println(F("Modo configuracion"));
  boca.mensaje("Buscando redes WiFi...", BOCA_BLANCO, 0);
  WiFi.disconnect();
  servidorIniciado = false;
  diag.alimentar();

  numRedes = 0;
  int n = WiFi.scanNetworks();
  diag.alimentar();
  for (int i = 0; i < n; i++) {
    const char *s = WiFi.SSID(i);
    if (!s || !s[0]) continue;
    int8_t rssi = WiFi.RSSI(i);
    int ya = -1;
    for (int k = 0; k < numRedes; k++) if (strcmp(redes[k], s) == 0) ya = k;
    if (ya >= 0) { if (rssi > redesRssi[ya]) redesRssi[ya] = rssi; continue; }
    // Inserta ordenado por señal (la más fuerte primero)
    int pos = numRedes;
    while (pos > 0 && redesRssi[pos - 1] < rssi) pos--;
    if (pos >= MAX_REDES) continue;
    int ultimo = min(numRedes, MAX_REDES - 1);
    for (int k = ultimo; k > pos; k--) {
      memcpy(redes[k], redes[k - 1], sizeof(redes[0]));
      redesRssi[k] = redesRssi[k - 1];
      redesAbierta[k] = redesAbierta[k - 1];
    }
    strncpy(redes[pos], s, sizeof(redes[0]) - 1);
    redes[pos][sizeof(redes[0]) - 1] = '\0';
    redesRssi[pos] = rssi;
    redesAbierta[pos] = WiFi.encryptionType(i) == ENC_TYPE_NONE;
    if (numRedes < MAX_REDES) numRedes++;
  }

  WiFi.setTimeout(0);
  WiFi.beginAP(ssidAP, claveAP);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_AP_LISTENING && millis() - t0 < 5000) {
    diag.alimentar();
    delay(50);
  }
  iniciarServidor();
  udpDns.stop();
  udpDns.begin(53);
  modoRed = RED_CONFIG;
  if (ms) configDura.empezar(millis(), ms);
  else configDura.apagar();

  char qr[90], m[53];
  snprintf(qr, sizeof(qr), "WIFI:T:WPA;S:%s;P:%s;;", ssidAP, claveAP);
  boca.mostrarQR(qr);
  snprintf(m, sizeof(m), "Escanea o unete a %s clave %s", ssidAP, claveAP);
  boca.mensaje(m, BOCA_BLANCO, 0);
  Serial.print(F("Red propia: "));
  Serial.print(ssidAP);
  Serial.print(F("  clave: "));
  Serial.print(claveAP);
  Serial.println(F("  ->  http://192.168.4.1"));
}

// DNS "cautivo": a toda pregunta responde 192.168.4.1. Así el celular, al unirse a la red
// de Robotito, abre solo la página de configuración (como en los WiFi de hoteles).
void atenderDNS() {
  int n = udpDns.parsePacket();
  if (n <= 0) return;
  uint8_t b[300];
  if (n > (int)sizeof(b) - 16) { udpDns.flush(); return; }
  udpDns.read(b, n);
  if (n < 17 || (b[2] & 0x80) || b[5] != 1) return;  // solo preguntas, de a una
  int i = 12;
  while (i < n && b[i]) i += b[i] + 1;                // salta el nombre consultado
  i += 5;                                             // 0 final + tipo + clase
  if (i > n) return;
  bool tipoA = b[i - 4] == 0 && b[i - 3] == 1;
  b[2] = 0x84 | (b[2] & 0x01);                        // respuesta, autoritativa
  b[3] = 0x80;
  b[6] = 0; b[7] = tipoA ? 1 : 0;                     // 1 respuesta (solo si piden IPv4)
  b[8] = b[9] = b[10] = b[11] = 0;
  int largo = i;
  if (tipoA) {
    static const uint8_t R[] = {0xC0, 0x0C, 0, 1, 0, 1, 0, 0, 0, 30, 0, 4, 192, 168, 4, 1};
    memcpy(b + i, R, sizeof(R));
    largo += sizeof(R);
  }
  udpDns.beginPacket(udpDns.remoteIP(), udpDns.remotePort());
  udpDns.write(b, largo);
  udpDns.endPacket();
}
