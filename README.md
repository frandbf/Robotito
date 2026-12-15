# Robotito

<p align="center">
  <img src="imagenes/robotito.jpg" alt="Robotito: cabeza gris y naranja con dos ojos OLED celestes, una cámara entre ellos y una pantalla a color como boca que sonríe y dice «Listo para ayudarte»" width="640">
</p>

Un robot de escritorio con **ojos animados**, una **boca a color** y ganas de conversar. Cambia de
cara según lo que pasa: te avisa de los correos y mensajes del Mac, de las alertas de tus
escenarios de Make, del frío, del calor y de una WiFi mala. Con la cámara opcional, además te
sigue con la mirada, te saluda cuando vuelves y te recuerda hacer pausas.

Todo pasa dentro de tu red: la cara se reconoce en el Mac (Apple Vision) y los chistes los
inventa un modelo local (Ollama). Nada de lo que ve la cámara sale de la casa.

- 23 expresiones: `esperando`, `pensando`, `durmiendo`, `feliz`, `triste`, `enojado`, `sorprendido`,
  `confundido`, `cansado`, `guino`, `enamorado`, `mareado`, `risa`, `emocionado`, `ko`, `aburrido`,
  `concentrado`, `timido`, `esceptico`, `asustado`, `llorando`, `preocupado` y `furioso`.
- Dos estilos de ojos (*Ajustes → Estilo de los ojos*, o `/ajustes?estilo=0|1`): **dibujo** (globo
  blanco, pupila con brillo y cejas, más una boca de 80×32 puntos con dientes y lengua; vista previa
  en `docs/ojos-vista-previa/`) y **clásico** (el bloque redondeado y la boca de LEDs).
- Se configura desde el celular, se actualiza por WiFi y tiene una API HTTP para manejarlo desde
  cualquier programa.

### De la protoboard al escritorio

<table>
  <tr>
    <td align="center" width="33%"><img src="imagenes/prototipo-ojos.jpg" alt="Primer prototipo: dos pantallas OLED en una protoboard; una muestra el ícono de Slack y la otra dos ojos" width="260"></td>
    <td align="center" width="33%"><img src="imagenes/prototipo-boca.jpg" alt="Segundo prototipo en la pared: la pantalla de la boca muestra un aviso de Slack y el clima, junto a los dos ojos OLED y el zumbador" width="260"></td>
    <td align="center" width="33%"><img src="imagenes/escritorio.jpg" alt="Robotito terminado en su carcasa impresa en 3D, sobre el escritorio, mirando con los ojos celestes" width="260"></td>
  </tr>
  <tr>
    <td align="center"><b>1.</b> Los ojos: dos OLED en la protoboard, con un aviso de Slack</td>
    <td align="center"><b>2.</b> Se suman la boca a color, el clima y el zumbador</td>
    <td align="center"><b>3.</b> Todo dentro de la carcasa impresa en 3D</td>
  </tr>
</table>

### La historia en LinkedIn

Ahí cuento cómo nació Robotito y cómo lo armé con Claude, Make y Arduino, con fotos y videos de
cada etapa. Si te gusta el proyecto, pásate por las publicaciones: un like, un comentario o
compartirlas ayuda a que llegue a más gente.

<table>
  <tr>
    <td align="center" width="50%"><a href="https://lnkd.in/p/dRUHnQC6"><img src="imagenes/linkedin-video.jpg" alt="Publicación en LinkedIn: «Hace unos días les conté cómo armé un robot de escritorio con Claude de Anthropic, Make y Arduino», con un video de Robotito frente al monitor" width="300"></a></td>
    <td align="center" width="50%"><a href="https://lnkd.in/p/dmYuAk5Q"><img src="imagenes/linkedin-articulo.jpg" alt="Publicación en LinkedIn: «¿Y si tu escritorio tuviera una cara que te avisara de las cosas?», con el artículo «Robotito: cómo construí un robot con Vibecoding, Claude y Make.com»" width="300"></a></td>
  </tr>
  <tr>
    <td align="center"><a href="https://lnkd.in/p/dRUHnQC6"><b>Robotito en video</b></a></td>
    <td align="center"><a href="https://lnkd.in/p/dmYuAk5Q"><b>Robotito: cómo construí un robot con Vibecoding, Claude y Make.com</b></a></td>
  </tr>
</table>

## Cómo se arma el sistema

```
                       WiFi de la casa (2,4 GHz)
  ┌──────────────────┐   HTTP + UDP   ┌──────────────────────────────┐
  │  Robotito        │◀──────────────▶│  Mac (siempre encendido)     │
  │  Nano 33 IoT     │                │  · avisos de notificaciones  │
  │  2 OLED + TFT    │                │  · visión (Apple Vision)     │
  │  zumbador, clima │                │  · chistes (Ollama, local)   │
  └──────────────────┘                └──────────────┬───────────────┘
           ▲  MQTT o túnel (solo /alerta)            │ video MJPEG
           │                                         ▼
     Make.com / internet                   ┌──────────────────┐
                                           │  ESP32-CAM       │
                                           │  (opcional)      │
                                           └──────────────────┘
```

| Carpeta | Qué hay |
|---|---|
| `robotito/` | El programa de Robotito (Arduino Nano 33 IoT) |
| `camara/` | El programa de la cámara (ESP32-CAM), opcional |
| `mac/` | Los servicios del Mac: avisos, visión, vigía y hooks de Claude Code |
| `carcasa/` | La carcasa para imprimir en 3D (STL, diseño paramétrico y visor) |
| `docs/` | Diagramas de cableado (ábrelos en el navegador) y vista previa de los ojos |
| `imagenes/` | Las fotos de este README |
| `herramientas/` | Programas de prueba y el puente para cargar la cámara la primera vez |

## Materiales

| Pieza | Para qué sirve | Etapa |
|---|---|---|
| Arduino Nano 33 IoT | El cerebro: trae WiFi y un sensor de movimiento | 1 |
| 2 pantallas OLED 0,96" I2C (SSD1306, 128×64) | Los ojos | 1 |
| Protoboard, cables dupont, cable USB | Conectar todo sin soldar | 1 |
| Pantalla TFT 2" ST7789 (240×320, SPI) | La boca a color y los avisos | 2 |
| Zumbador activo | Los sonidos y la "voz" | 2 |
| Sensor AHT20 + BMP280 | Temperatura, humedad y presión | 3 |
| ESP32-CAM (AI Thinker) con su plaquita ESP32-CAM-MB (micro-USB) | La cámara que te sigue con la mirada | 4 |
| Cargador USB de 5 V y al menos 2 A, y un cable micro-USB por placa | La energía del Nano y de la cámara | 4 |
| Carcasa impresa en 3D | La cabeza ([`carcasa/`](carcasa/README.md)) | Final |

Cada etapa funciona por sí sola: con la 1 ya tienes un robot con ojos. Para los avisos, la visión
y los chistes hace falta además un Mac encendido en la misma red.

## Empieza aquí

1. **Cablea** los ojos (y lo que tengas de las otras etapas): sección [1. Cableado](#1-cableado).
2. **Carga el programa** por USB: sección [2. Software](#2-software).
3. **Conéctalo a tu WiFi** desde el celular, con el QR que muestra: [Primera vez](#primera-vez-conectarlo-al-wifi-sin-cables-ni-código).
4. Opcional: [empareja el Mac](#avisos-desde-el-mac-email-slack-mensajes) para los avisos y los chistes, y suma la [cámara](#cámara-esp32-cam-opcional).

## 1. Cableado

Cada ojo va en **su propio bus I2C**. Así las dos pantallas pueden tener la misma dirección
(0x3C) y no hay que soldar nada:

| OLED (GM009605) | Ojo izquierdo | Ojo derecho |
|-----------------|---------------|-------------|
| GND (pin 1)     | GND           | GND         |
| VDD (pin 2)     | 3V3           | 3V3         |
| SCK (pin 3)     | D5            | A5 (SCL)    |
| SDA (pin 4)     | D6            | A4 (SDA)    |

Diagrama visual: `docs/cableado-ojos.html`. El bus del ojo derecho (A4/A5) lo comparten también el
sensor de movimiento interno y el de clima.

> El Nano 33 IoT trabaja a **3,3 V**. Alimenta las pantallas desde el pin 3.3V, no desde 5V
> (el pin 5V viene desconectado por defecto en esta placa).

### Alternativa: los dos ojos en un solo bus

Si prefieres poner las dos pantallas en paralelo en A4/A5, tienen que tener direcciones distintas.
Casi todas vienen con la dirección **0x3C** (si las dos tienen la misma, mostrarán lo mismo), así
que hay que cambiar **una**:

**Módulos GM009605 v4.3** (pines `GND VDD SCK SDA`, sin rótulo de dirección):

1. Dale vuelta a una pantalla. Arriba hay dos huellas de 3 pads: `R4+ □□□ R4−` y `R3+ □□□ R3−`.
2. En `R3` la resistencia marcada `0` está entre el pad central y `R3−` (dirección 0x3C).
3. Muévela entre `R3+` y el pad central (o haz un puente de estaño ahí). No toques `R4`.
4. Esa pantalla queda en **0x3D**. Úsala como ojo **derecho**. Compruébalo en el Monitor Serie.

**Otros módulos** con el rótulo `IIC ADDRESS SELECT 0x78 / 0x7A`: mueve la resistencia del lado
`0x78` al `0x7A`. (`0x78`/`0x7A` son las direcciones en formato de 8 bits; equivalen a `0x3C`/`0x3D`.)

Al encender, el Monitor Serie (115200 baudios) lista las direcciones encontradas, así puedes
comprobarlo. Si tu módulo no trae esa opción, la alternativa es un multiplexor I2C TCA9548A.

### Sensor de clima (AHT20 + BMP280, I2C)

Va en paralelo con el ojo derecho. **Ojo:** el orden de sus pines es `VDD SDA GND SCL` y no trae
regulador, así que solo 3,3 V.

| Módulo | Nano 33 IoT |
|--------|-------------|
| VDD | 3V3 |
| SDA | A4 |
| GND | GND |
| SCL | A5 |

Sus datos aparecen en las casillas de abajo de la pantalla de la boca, que rotan entre clima,
más clima y sistema. Librería: **Adafruit BMP280 Library** (el AHT20 se lee sin librería, en `Clima.h`).

### Pantalla de la boca (TFT 2" ST7789, SPI)

| Pantalla | Nano 33 IoT |
|----------|-------------|
| GND | GND |
| VCC | 3V3 |
| SCL | D13 (reloj SPI) |
| SDA | D11 (datos SPI) |
| RST | D8 |
| DC  | D7 |
| CS  | D10 |
| BL  | D4 (brillo por PWM; D3 no sirve porque comparte timer con el zumbador) |

`SDA`/`SCL` de esta pantalla son de SPI, no de I2C: no van a A4/A5. Diagrama: `docs/cableado-boca.html`.

### Zumbador (activo, 3 pines)

| Zumbador | Nano 33 IoT |
|----------|-------------|
| S / I/O / SIG | D2 |
| VCC / + | 3V3 |
| GND / − | GND |

Es activo en alto (suena con la señal en 1). Si el tuyo suena al revés, compila con
`BUZZER_ACTIVO_EN_BAJO 1` (en `robotito/Sonido.h`). Diagrama: `docs/cableado-ojos.html`.
La boca y su configuración (rotación, colores invertidos, velocidad SPI) están en `robotito/Boca.h`.

## 2. Software

1. Arduino IDE → *Gestor de placas* → instala **Arduino SAMD Boards (32-bits ARM Cortex-M0+)**.
2. *Gestor de librerías* → instala **WiFiNINA**, **Adafruit SSD1306**, **Adafruit GFX Library**,
   **ArduinoMDNS**, **Adafruit ST7735 and ST7789 Library**, **Adafruit BMP280 Library** y **QRCode** (de Richard Moore).
   Las versiones con que se probó están en `robotito/sketch.yaml`; con arduino-cli,
   `arduino-cli compile --profile nano_33_iot robotito` usa exactamente esas.
3. Probado con el firmware **1.5.0** del módulo WiFi y **WiFiNINA 2.1.1** (ahí se guardan los ajustes
   y las actualizaciones). `EscritorNina` depende de un comportamiento medido justo con esa
   combinación (ver la nota técnica en [Cómo funciona](#4-cómo-funciona)); con otras versiones, revisa
   que los ajustes sobrevivan a un reinicio. Para revisarlo/actualizarlo: Arduino IDE → *Herramientas → WiFi101 / WiFiNINA Firmware Updater*.
4. Abre `robotito/robotito.ino`, elige la placa *Arduino Nano 33 IoT* y súbelo.
5. Opcional: copia `robotito/arduino_secrets.example.h` como `arduino_secrets.h` y complétalo.
   Su WiFi se usa solo la primera vez (luego manda lo guardado), y si trae los datos de un broker
   MQTT, Robotito recibe alertas desde internet sin túnel (ver [Alertas desde Make.com](#alertas-desde-makecom)).
   Sin ese archivo funciona igual. `arduino_secrets.h` no se sube a git (`.gitignore`).

Librería extra solo si usas MQTT: **ArduinoMqttClient**.

La primera carga va por USB; las siguientes pueden ir por WiFi (ver *Actualizar por WiFi*).

## 3. Uso

### Primera vez: conectarlo al WiFi (sin cables ni código)

1. Enciéndelo. Sin WiFi guardado, Robotito crea su propia red **Robotito-XXXX** y muestra en la
   boca un **código QR** y la clave de esa red (10 letras al azar, creadas la primera vez; el botón *Volver a como salió de fábrica* de la página de configuración crea otras).
2. Escanea el QR con el celular (o únete a la red a mano). Se abre sola la página de configuración;
   si no, abre `http://192.168.4.1`.
3. Elige tu WiFi (**2,4 GHz**; el Nano no ve redes de 5 GHz), escribe la clave y, si quieres, un nombre.
4. Robotito se reinicia, se conecta y muestra otro QR: escanéalo para abrir su página.

Cada Robotito se llama `robotito-xxxx.local` (las 4 letras salen de su placa), así varios pueden
convivir en la misma red. El nombre se cambia en la página de configuración o en *Ajustes*.

**Cambiar de WiFi** (te mudaste, cambió la clave): pulsa **reset**, espera a que aparezca abajo
*"Pulsa reset otra vez para configurar el WiFi"* (1–2 s) y pulsa reset de nuevo. No lo pulses
dos veces muy rápido: eso abre el cargador de programas del Arduino (LED naranjo latiendo).
También: *Ajustes → Cambiar WiFi* en su página. Si al encenderlo no logra conectarse en 3 minutos
(por ejemplo, cambió la clave), abre solo el modo configuración por 5 minutos y luego vuelve a
intentar. Si el WiFi se cae después de haber conectado, solo reintenta, sin abrir ese modo.

### Su página y el emparejamiento

Abre **http://robotito-xxxx.local** (o la IP que muestra abajo en la boca) desde un equipo en la
misma red. En algunos Android `.local` no funciona: usa la IP.

La primera vez la página pide **emparejar**: Robotito muestra en la boca un código de 6 números
que se escribe en la página. Desde entonces ese navegador queda autorizado. Así nadie más en la
red (visitas, otros equipos) puede manejarlo ni ver sus datos. *Ajustes → Olvidar equipos*
desautoriza a todos (habrá que emparejar de nuevo).

Contra quien intente adivinar el código: Robotito da un código nuevo como máximo cada minuto
(si se pide antes, sigue el mismo o responde 429 con los segundos que faltan), cada uno admite
5 intentos, y tras 10 fallos en total
(aunque se pidan códigos nuevos) emparejar queda bloqueado 15 minutos, con la cara furiosa y un
aviso en la boca. Después del bloqueo bastan 5 fallos más para otro bloqueo de 15 minutos; un
emparejamiento correcto vuelve a la normalidad.

Pestaña **Control**, tarjeta **Probar mensajes**: manda una alerta (como Make o MQTT: estado,
origen, título, subtítulo y duración), un aviso (como el Mac: ícono, app y texto), un chiste o una
reacción (expresión y texto, dicho o solo mostrado), con los mismos límites de letras que Robotito.
Muestra la respuesta de Robotito (por ejemplo "Ocupado" o "Falta mensaje"); *Quitar* cierra lo que
esté en pantalla y *Copiar para Make* copia el JSON exacto de la alerta para pegarlo en el módulo HTTP.

Pestaña **Ajustes**:
- **Modo noche** (por defecto 22:00–08:00): pantallas tenues y sin sonido. Usa la hora de
  internet y la zona horaria del navegador o del Mac.
- **Altitud de tu casa**: con ella calcula la presión a nivel del mar. Sin ella no se muestra
  (la altitud estimada por la presión cambia con el clima y confunde).
- **Calibrar inclinación**: asistente de 3 pasos (quieto → inclínalo a tu derecha → hacia adelante).
- **Actualizar programa**, **Cambiar WiFi**, **Olvidar equipos**, **Reiniciar**, y la versión.

### Actualizar por WiFi

1. En Arduino IDE: *Sketch → Exportar binario compilado* (genera `robotito.ino.bin` en `build/`).
   Con arduino-cli: `arduino-cli compile --profile nano_33_iot --output-dir robotito/build robotito`.
   Para que `salud` traduzca los cuelgues, guarda una copia del `.elf` con su versión:
   `cp robotito/build/robotito.ino.elf robotito/build/robotito-<versión>.elf`.
2. En su página: *Ajustes → Actualizar programa* → elige el `.bin`. Robotito muestra un código de
   6 números en su pantalla: escríbelo cuando la página lo pida. Así, alguien que consiga la llave
   desde la red no puede instalarle otro programa sin estar frente a él.
3. Tarda ~25 s en subir y ~40 s en instalarse; luego vuelve solo con la versión nueva. Los
   ajustes, el WiFi y los equipos emparejados se conservan.

Robotito revisa que el archivo sea un programa suyo y que haya quedado bien guardado antes de
instalarlo. Si falla, `GET /ota/ultima` dice por qué.

**Límite de tamaño.** El programa nuevo se guarda primero en la memoria del módulo WiFi, que
tiene **unos 191 KB libres** (`GET /almacen?medir=1` lo mide). Si el `.bin` es más grande no
cabe: Robotito lo detecta y no lo instala, pero hay que subirlo por USB. Hoy pesa ~182 KB.
La CI (`.github/workflows/ci.yml`) compila cada cambio y falla si el `.bin` pasa de 185 KiB
(189.440 bytes). Para que siga cabiendo:
- las páginas web van comprimidas (ver *Páginas web* más abajo);
- no uses `double`, `atof`, `String(float)` ni `print(float, …)`: arrastran ~10 KB de librería.
  Para decimales hay `decimal()` y `aNumero()` en `Web.ino`, y `matematica.cpp` reemplaza
  `logf`, `expf` y `powf` por versiones en `float`. Usa `PI_F` en vez de `PI` (que es `double`).

Si algo sale muy mal y no vuelve: conéctalo por USB, pulsa reset **dos veces rápido**
(el LED naranjo empieza a latir) y súbelo desde el Arduino IDE.

### API (para controlarlo desde otro programa)

Todo pide la llave del emparejamiento en la cabecera `X-Robotito-Token`, salvo
`/`, `/hola` y el emparejamiento. Para obtener una llave desde un programa:

```bash
curl http://robotito-xxxx.local/emparejar/pedir           # Robotito muestra un código
curl "http://robotito-xxxx.local/emparejar?pin=123456"    # → {"token":"..."}
curl -H "X-Robotito-Token: LA_LLAVE" http://robotito-xxxx.local/e/durmiendo
```

Sin llave responde `401 {"error":"emparejar"}`; con un código errado, `403` (5 errores anulan el código); con el emparejamiento bloqueado, `429`.

| Petición | Efecto |
|----------|--------|
| `GET /hola` | Sin llave: `{"robotito":true,"version":"...","nombre":"...","emparejado":false}` |
| `GET /e/pensando` | Cambia la expresión |
| `GET /s/idea` | Secuencia animada: `idea`, `despertar`, `alrededor`, `enamorarse` |
| `GET /n/email?t=Juan` | Aviso: ícono en colores y texto en la pantalla de la boca; los ojos miran hacia abajo. Tipos: `email`, `slack`, `mensaje`, `campana`, `claude`. `t` = texto (opcional, hasta ~50 letras, con tildes, ñ, ¿ y ¡), `ms` = duración (12000 por defecto), `a` = nombre de la app (reemplaza "Aviso:") |
| `POST /n/campana?t=..&a=Cursor&ic=96` | Igual, con el ícono real de la app en el cuerpo: 96x96 píxeles RGB565, 2 bytes little-endian cada uno |
| `GET /n/fin` | Quita el aviso |
| `POST /alerta` | Alerta animada con título y detalle (JSON en el cuerpo). Acepta también la llave de alertas. `411` si falta `Content-Length`. Ver [Alertas desde Make.com](#alertas-desde-makecom) |
| `GET /alerta/token` | La llave de alertas (la crea la primera vez). `?nuevo=1` la cambia: la anterior deja de servir |
| `GET /vision/token` | La llave de la visión del Mac (la crea la primera vez): solo sirve para sus paquetes UDP, `/reaccion` y `/e/durmiendo`. `?nuevo=1` la cambia; después, `bash mac/instalar-vision.sh` |
| `GET /reaccion?e=feliz&ms=3000&t=Hola` | Reacción a lo que ve la cámara (la manda `robotito-vision`): expresión por un rato, texto dicho (`v=0`: solo mostrado), mirar `mx`/`my` por `mms`, `pausa` = ms sin seguir la cara, `f=1` aunque esté ocupado. `409` si hay un aviso o es de noche |
| `POST /chiste` | Chiste: `{"pregunta":"..","remate":".."}` (hasta 52 y 80 letras). Muestra la pregunta y, cuando terminó de pasar, el remate con una risa. `409` si hay una alerta u otro chiste, o es de noche. Ver [Chistes del LLM local](#chistes-del-llm-local) |
| `GET /mirar?x=0.5&y=-1` | Mira hacia un punto (−1 a 1) durante 4 s |
| `GET /parpadear` | Parpadea |
| `GET /auto?on=1` | Cambia de expresión sola cada 6–12 s (`on=0` para apagar) |
| `GET /m?t=Hola&ms=10000` | Mensaje en la pantalla de la boca (`ms=0`: fijo; sin `t`: lo borra) |
| `GET /decir?t=Hola` | Muestra el texto y la boca lo "dice" con el zumbador |
| `GET /dato?c=1&n=CPU&v=37%25` | Métrica propia en la casilla `c` 1–4 (sin `n` ni `v`: vuelve la normal). Antes la casilla iba en `k`, que choca con la llave en la URL: `k` sigue sirviendo si no viene `c` |
| `GET /brillo?v=60` · `GET /sonido?on=1&vol=30` | Brillo (0–100) y sonido; quedan guardados |
| `GET /ajustes` | Lee los ajustes. Para cambiarlos: `?nombre=..&noche=1&desde=22&hasta=8&alt=100&estilo=1` (`estilo`: 0 dibujo, 1 clásico) |
| `GET /ajustes` (reacciones) | `?rc=1&rw=1&rs=1` (al clima, al WiFi, con sonido) · `tf=19&ti1=21&ti2=23&tc=25.5` (°C) · `hs=40&hh=60` (%) · `ta=-1.5` (corrige el sensor) |
| `GET /probar?r=frio` | Muestra una reacción al tiro: `frio`, `ideal`, `calor`, `almuerzo`, `seca`, `humeda`, `quieto`, `wifi_regular`, `wifi_mala`, `wifi_muy_mala`, `wifi_buena`, `sin_wifi` |
| `GET /hora?tz=-180` | Zona horaria en minutos respecto de UTC (Chile: −180) |
| `GET /clima` | Temperatura, humedad, presión, punto de rocío, sensación térmica (y presión a nivel del mar si se configuró la altitud) |
| `GET /estado` | Expresión, versión, fps, hora, memoria libre, estado de cada ojo y del bus I2C, clima |
| `GET /diag` · `GET /i2c` | Diagnóstico: último reinicio/cuelgue y pantallas detectadas en cada bus (`limite`: si cada bus tiene activo el corte a los 25 ms con SCL en bajo) |
| `GET /historial[?borrar=1]` | Últimos 20 reinicios: causa, paso donde se trabó, hora, tiempo encendido, memoria mínima, WiFi |
| `GET /confirmar` · `?codigo=123456` | Confirmar en persona `/ota` y `/olvidar`: sin `codigo` muestra en la pantalla un código de 6 números (dura 2 min, 5 intentos); con él lo valida, y durante 60 s se permite un `/ota` o un `/olvidar` |
| `POST /ota` | Actualización: el `.bin` en el cuerpo, después de `/confirmar?codigo=` |
| `GET /imu` · `GET /imu/calibrar` | Sensor de movimiento: aceleración, giro, inclinación y ms quieto. `calibrar` toma como cero la posición actual (déjalo quieto) |
| `GET /imu/eje?paso=x` · `?paso=y` | Asistente de inclinación: inclínalo a tu derecha (`x`) y luego hacia adelante (`y`); queda guardado. `400` si casi no se movió |
| `GET /almacen` | Archivos en la memoria del módulo WiFi. `?medir=1` mide el espacio libre (~25 s); `?limpiar=1` borra los que quedaron de pruebas (nunca los ajustes ni el historial) |
| `GET /ota/ultima` | Cómo terminó la última actualización por WiFi: `motivo` (`ok`, `se corto la conexion`, `20 s sin datos`…), bytes recibidos, segundos y la escritura más lenta del módulo WiFi. `POST /ota?b=127` cambia el tamaño de cada escritura (127, 255, 511 o 1023, el normal) |
| `GET /wifi/cambiar` · `/olvidar` · `/reiniciar` | Modo configuración · desautorizar equipos (después de `/confirmar?codigo=`) · reiniciar |

### Avisos desde el Mac (email, Slack, mensajes)

**Recomendado:** `mac/robotito-notificaciones.py` lee las notificaciones de macOS (de cualquier
app) y reenvía cada una a Robotito con su título, normalmente el nombre de quién escribe. Mail
y Outlook muestran el sobre, Slack el "#", WhatsApp/Mensajes/Telegram el globo, y el resto
(Cursor, Calendario, Chrome...) su ícono real con su nombre ("Cursor: Listo: Tarea"). Los
símbolos que la pantalla no tiene (•, emojis) se quitan; tildes, ñ, ¿ y ¡ se ven bien.
También le pasa a Robotito la zona horaria del Mac cada hora (para el reloj y el modo noche).

Primero hay que **emparejar** el Mac (una sola vez): busca a Robotito en la red y pide el código
que aparece en su boca. La llave queda en `~/Library/Application Support/Robotito/config.json`
(solo tu usuario puede leerla).

```bash
python3 mac/robotito-notificaciones.py emparejar      # o: emparejar 192.168.1.50
python3 mac/robotito-notificaciones.py                # escucha hasta Ctrl+C
python3 mac/robotito-notificaciones.py apps           # qué apps te han notificado
python3 mac/robotito-notificaciones.py prueba         # aviso de prueba con el ícono de Cursor
```

Para que arranque solo al iniciar el Mac: `bash mac/instalar-inicio.sh` (y dale *Acceso total
al disco* a la mini app "Robotito Avisos" que crea). `bash mac/instalar-inicio.sh quitar` lo
desinstala (el emparejamiento queda en `config.json`). Registro en `~/Library/Logs/robotito-notificaciones.log`.

Alternativa (solo cuenta los numeritos del Dock): `mac/robotito-vigia.sh` revisa cada 4 s los
numeritos rojos de las apps del Dock (Mail, Outlook, Slack, WhatsApp, Mensajes, Telegram) y avisa
cuando suben. Usa la misma llave del emparejamiento.

```bash
bash mac/robotito-vigia.sh prueba   # manda un aviso de cada tipo
bash mac/robotito-vigia.sh          # vigila hasta Ctrl+C
```

La primera vez hay que dar permiso en *Ajustes del Sistema → Privacidad y seguridad →
Accesibilidad* a Terminal. Para ver **quién** te escribió un email, usa además la regla de
Mail de `mac/Robotito-Mail.applescript` (instrucciones dentro del archivo).

### Alertas desde Make.com

`POST /alerta` muestra una alerta con su ícono animado, un sonido y la cara que corresponde.
Sirve para que un escenario de Make (o cualquier servicio) avise de errores.

```http
POST /alerta
X-Robotito-Token: <llave de alertas>
Content-Type: application/json

{"tipo":"error","mensaje":"Falló el escenario Facturas","submensaje":"HTTP 500 en Google Sheets","origen":"Make","duracion":60}
```

| Campo | | |
|---|---|---|
| `tipo` | obligatorio | `info` (azul, anillo que late) · `success` (verde, el visto se traza; cara feliz) · `warning` (ámbar, "!" que parpadea; cara sorprendida) · `error` (rojo, X que parpadea, alarma; cara triste) |
| `mensaje` | obligatorio | Línea de arriba, en el color del tipo. Hasta 40 letras |
| `submensaje` | opcional | Línea de abajo, en blanco. Hasta 80 letras |
| `origen` | opcional | Va delante del mensaje: "Make: Falló..." (hasta 15) |
| `duracion` | opcional | Segundos en pantalla, 5 a 600. Si no viene: 15 (`info`, `success`), 30 (`warning`), 60 (`error`) |

Una línea que no cabe en la pantalla (26 letras) avanza como letrero. Lo más largo se recorta;
los emojis se quitan y las tildes, ñ, ¿ y ¡ se ven bien. Respuestas: `200 {"ok":true,...}`,
`400` (JSON inválido, tipo desconocido o falta `mensaje`), `401` (llave), `405` (no es POST),
`413` (más de 512 bytes).

**La llave de alertas** está en *Ajustes → Alertas desde Make* (botón *Ver*), o en
`GET /alerta/token`. Solo sirve para `/alerta`: si se filtra, nadie puede actualizar el programa,
reiniciarlo ni cambiar sus ajustes. *Generar otro* la cambia sin desemparejar al Mac.

**Cómo llega Make hasta Robotito.** Make está en internet y Robotito en tu red. Hay dos caminos:

- **MQTT (sin túnel ni Mac):** con los datos de un broker con TLS en `arduino_secrets.h`
  (`SECRET_MQTT_BROKER`, `SECRET_MQTT_USUARIO`, `SECRET_MQTT_CLAVE` y, opcional, `SECRET_MQTT_TEMA`,
  que por defecto es `robotito/alerta`), Robotito abre una conexión hacia el broker y la deja
  abierta. Make publica el mismo JSON de `POST /alerta` en ese tema (por ejemplo, con la API HTTP
  de EMQX Serverless) y llega al tiro. Nadie puede entrar a Robotito desde internet: es él quien
  sale. Para probar el broker antes: `herramientas/PruebaMQTT/`.
- **Túnel HTTPS:** con [Cloudflare Tunnel](https://developers.cloudflare.com/cloudflare-one/connections/connect-networks/)
  corriendo en el Mac (necesitas un dominio en Cloudflare), Make llama a
  `https://robotito.tudominio.cl/alerta` con HTTPS y no se abre ningún puerto del router:

```bash
brew install cloudflared
cloudflared tunnel login
cloudflared tunnel create robotito
cloudflared tunnel route dns robotito robotito.tudominio.cl
```

`~/.cloudflared/config.yml` — **solo** `/alerta` pasa; todo lo demás (emparejamiento, ajustes,
OTA) responde 404 desde internet:

```yaml
tunnel: robotito
credentials-file: /Users/TU_USUARIO/.cloudflared/ID_DEL_TUNEL.json
ingress:
  - hostname: robotito.tudominio.cl
    path: ^/alerta$
    service: http://robotito-xxxx.local   # o su IP, p. ej. http://192.168.1.50
  - service: http_status:404
```

```bash
cloudflared tunnel run robotito          # prueba
sudo cloudflared service install         # que arranque solo con el Mac
```

En Make: módulo **HTTP → Make a request**, método `POST`, URL `https://robotito.tudominio.cl/alerta`,
cabecera `X-Robotito-Token` con la llave, *Body type* `Raw`, *Content type* `JSON (application/json)`.
Si el mensaje trae datos del escenario (que pueden tener comillas), arma el cuerpo con el módulo
**JSON → Create JSON** para que quede bien escapado.

Prueba desde la red de la casa:

```bash
curl -X POST http://robotito-xxxx.local/alerta -H "X-Robotito-Token: LLAVE_DE_ALERTAS" \
  -H "Content-Type: application/json" \
  -d '{"tipo":"warning","mensaje":"Prueba","submensaje":"Hola desde curl","origen":"Mac"}'
```

### Chistes del LLM local

El mismo `mac/robotito-notificaciones.py`, cada 45 a 120 minutos (al azar), le pide un chiste
corto a **Ollama** en el Mac (modelo `gemma4`) y se lo manda a Robotito (`POST /chiste`):

1. Suena un "tiri-tiri-ti... ta-ta-taan", aparece una carita amarilla y la **pregunta** pasa
   como letrero.
2. Cuando la pregunta terminó de pasar aparece el **remate** abajo: la carita se ríe y los ojos
   también ("ja-ja-ja").

Solo cuenta chistes si estás usando el Mac (tocaste el teclado o el mouse en los últimos 5
minutos), fuera del horario de silencio (22 a 8 h) y con la app **Ollama abierta**; si no, se
lo salta. Si Robotito está ocupado con una alerta, lo vuelve a intentar en 5 minutos. Los últimos
30 quedan en `~/Library/Application Support/Robotito/chistes.json` para no repetirlos.

```bash
python3 mac/robotito-notificaciones.py chiste ver   # 5 chistes en la terminal, sin mandarlos
python3 mac/robotito-notificaciones.py chiste       # uno ahora mismo a Robotito
```

Se ajusta al comienzo del script: `CHISTES` (apagarlos), `MODELO_CHISTES`, `CHISTE_CADA_MIN`,
`TEMAS_CHISTE` y `SISTEMA_CHISTE` (el prompt). Para que Ollama arranque con el Mac: en la app
Ollama, *Settings → Launch at login*.

### Cámara (ESP32-CAM, opcional)

`camara/` es el programa de la cámara: una *AI Thinker ESP32-CAM* montada sobre su plaquita
**ESP32-CAM-MB**, la que trae un micro-USB. Pide usuario `robotito` y una **clave propia de cada
cámara** para todo: la página, las fotos, el video y la actualización por WiFi. La clave se inventa
al azar la primera vez y se ve por el puerto serie al encender (115200 baudios); para fijar una
propia, agrega `#define SECRET_CAM_CLAVE "..."` en su `arduino_secrets.h`. Su página está en `http://robotito-cam.local`, una foto en `/foto` y el video en
`http://robotito-cam.local:81/stream`. El LED de flash queda
apagado (`BRILLO_MIRANDO 0`). `GET /estado` incluye la luz de la pieza (`luz`, de 0 a 100) y
`GET /reg?r=0x3501` lee un registro del sensor (diagnóstico). La imagen sale girada 180°
(`set_vflip` y `set_hmirror` en `iniciarCamara()`), porque en la carcasa la cámara va de cabeza;
si la montas derecha, quita esas dos líneas.

**Alimentación.** Por el micro-USB de la ESP32-CAM-MB, con su propio cable, y otro cable para el
Nano. Usa un cargador de 5 V y al menos 2 A. Si el video se corta cada pocos segundos y
`GET /estado` muestra `segundos` siempre bajo, la cámara se está reiniciando: casi siempre es
falta de energía (cargador débil, cable largo o delgado).

**Cargar el programa.** Copia `camara/arduino_secrets.example.h` como `arduino_secrets.h` con tu
WiFi. En el Gestor de placas instala **esp32** (de Espressif) y compila con el esquema de memoria
**Minimal SPIFFS**, el único que deja espacio para actualizar por WiFi (el que trae la placa por
defecto, *Huge APP*, no lo permite):

```bash
arduino-cli compile --profile esp32cam --output-dir camara/build camara
```

El perfil `esp32cam` (en `camara/sketch.yaml`) fija el núcleo esp32 4.0.0 y el esquema Minimal SPIFFS.

1. **La primera vez, por USB:** conecta el micro-USB de la ESP32-CAM-MB al computador. Aparece como
   `/dev/cu.usbserial-…` (macOS ya trae el driver) y la plaquita la pone sola en modo de carga:

   ```bash
   arduino-cli upload -p /dev/cu.usbserial-XXX --profile esp32cam --input-dir camara/build camara
   ```

   Si no entra en modo de carga: mantén apretado **IO0** en la MB, presiona y suelta **RST**, y suelta IO0.
2. **Las siguientes, por WiFi**, con la clave de la cámara:

   ```bash
   python3 ~/Library/Arduino15/packages/esp32/hardware/esp32/*/tools/espota.py \
     -i robotito-cam.local -a LA_CLAVE -f camara/build/camara.ino.bin
   ```

**Sin la plaquita ESP32-CAM-MB** (solo el módulo ESP32-CAM): el Nano sirve de adaptador USB-serie.
Súbele `herramientas/PuenteESP32CAM/` y conecta según `docs/primera-carga-esp32cam.html`; la
alimentación de las dos placas desde una MB102 está en `docs/cableado-camara.html`.

#### Robotito te sigue con la mirada (`mac/robotito-vision.swift`)

El Mac lee el video de la cámara, busca tu cara con **Apple Vision** (todo en el Mac, nada sale
de la casa) y le manda a Robotito por **UDP, puerto 4210**, hacia dónde mirar (~15 veces por
segundo). Cada 5 s le pasa también la luz de la pieza: con poca luz baja el brillo de la boca
y el contraste de los ojos. Mientras está activo, la línea de arriba de la boca muestra
`[camara]`, y Robotito no se duerme mientras te ve.

Necesita en `~/Library/Application Support/Robotito/config.json` la llave de la visión
(`token_vision`, que `instalar-vision.sh` le pide a Robotito con
`python3 mac/robotito-notificaciones.py llave-vision`; antes hay que emparejar el Mac) y la cámara: `"camara": {"host": "robotito-cam.local", "ip": "192.168.1.51", "clave": "..."}`.
`mac/config.example.json` trae todas las opciones con sus valores por defecto; `ip`, `token` y la
clave de la cámara van vacíos: los completan el emparejamiento y la instalación de la visión (la clave
de la cámara, tú, con lo que muestra su puerto serie).
Ajustes opcionales en `"vision": {...}`: `espejo` (si los ojos miran al lado contrario),
`invertirY`, `gananciaX`/`gananciaY`, `luzNormal`, `luzOscura` y `brilloMinimo`.

```bash
swiftc -O -o /tmp/robotito-vision mac/robotito-vision.swift
/tmp/robotito-vision ver          # prueba: muestra lo que ve (Ctrl+C para salir)
bash mac/instalar-vision.sh       # que arranque solo con el Mac (quitar: ... quitar)
```

**Comportamientos** (los decide el Mac y se los pide a Robotito con `GET /reaccion`; un árbitro
deja al menos 20 s entre reacciones y respeta alertas, chistes y modo noche):

| Qué | Cuándo | Espera mínima |
|---|---|---|
| Despierta | Te ve 2 s seguidos estando dormido (esto lo hace Robotito solo) | — |
| Saludo | Vuelves tras 3 min o más fuera: cara feliz y "¡Hola de nuevo!" | — |
| Despedida | Te fuiste hace 90 s (tras 5 min o más sentado): "¡Chao!" y se duerme | — |
| Tímido | Te giras hacia él y lo miras de frente 3 s: enamorado, desvía la mirada | 15 min |
| Pausa activa | 50 min sentado (`minutosSentado`): "¡Estírate!"; luego cada 20 min | — |
| Postura | Cabeza 1 min más abajo o más cerca de lo normal (lo aprende solo) | 20 min |
| Sonrisa | Sonríes 1,5 s: sonríe de vuelta | 10 min |
| Ánimo | 20 min sin sonreír: gemma4 mira la foto; si te ve triste o cansado, te ofrece un chiste | 40 min |
| Guardián | Llevas 2 min fuera, aparece una cara y el Mac sigue **bloqueado** 30 s: cara enojada, foto en `~/Library/Application Support/Robotito/guardian/` (se borran a los 7 días) y aviso al webhook de Make si lo configuras | 5 min |

El guardián necesita que el Mac se bloquee cuando te vas (bloqueo automático o esquina activa):
si desbloqueas dentro de 30 s, sabe que eres tú. Se apaga cada uno en config.json:
`"comportamientos": {"saludo": true, "timido": true, "sonrisa": true, "animo": true, "pausas": true,
"postura": true, "guardian": true, "minutosSentado": 50, "webhookGuardian": "https://hook...."}`.
El webhook recibe `{"evento":"guardian","mensaje":..,"hora":..,"foto_jpeg_base64":..}`.

Paquete UDP (40 bytes): `"RBV1"` + llave (32) + banderas (bit 0 = cara, bit 1 = oscuro) +
x + y (−100..100, con signo) + brillo por ambiente (%). `GET /estado` de Robotito muestra
`vision`, `cara` y `paquetes_vision`.

### Reacciones al clima y al WiFi (v2.5)

Robotito avisa con cara, mensaje y sonido (Ajustes → Reacciones):

| Situación | Cara | Mensaje |
|---|---|---|
| Bajo 19 °C | asustado | «Brrr... 17.8°C. Con frío escribes más lento» |
| Frío y la cámara te ve quieto hace 45 min | preocupado | «Llevas rato quieto y hace frío: muévete un poco» |
| Vuelve a 21–23 °C (tras avisar frío o calor) | feliz | «21.5°C: temperatura ideal para pensar» |
| Sobre 25,5 °C | cansado | «26.8°C: con calor da sueño. ¿Ventilamos?» |
| Calor entre 14:00 y 16:00 (una vez al día) | cansado | «Calor y post-almuerzo (...): ¡abre una ventana!» |
| Humedad bajo 40 % | preocupado | «Aire seco (32%): parpadea y toma agua» |
| Humedad sobre 60 % y más de 24 °C | mareado | «Calor húmedo (68%): se siente más pesado» |
| WiFi regular / mala / muy mala | preocupado / triste / asustado | «WiFi regular (-69dB): las llamadas pueden cortarse»... |
| WiFi vuelve a buena | feliz | «WiFi buena otra vez (-58dB)» |
| Se cae la conexión | ko | «Sin WiFi... reconectando» |

Para que no moleste: margen al entrar y salir de cada rango (0,5 °C, 3 %, 3 dB); el clima tiene que
durar 10 min y el WiFi 2 min al empeorar (1 min al mejorar, con promedio de 1 minuto); si sigue igual
repite cada 90 min (clima) o 60 min (WiFi); nunca de noche, mientras duerme ni encima de un aviso; con
la cámara activa espera a verte. Arriba a la derecha de la boca, unas barras muestran la señal WiFi
siempre (verde, amarillo, naranja, rojo que parpadea). Los límites se cambian en Ajustes, y si el sensor
mide de más dentro del robot, «Corregir sensor» le resta la diferencia. `salud` en el Mac muestra cuánto
tiempo estuvo el WiFi en cada calidad y si los cuelgues coinciden con señal mala.

### Qué dispara cada expresión (v2.6)

| Expresión | Evento |
|---|---|
| concentrado | Claude Code usa herramientas (hooks en `~/.claude/settings.json` → `mac/robotito-claude.py`, instalado en `~/Library/Application Support/Robotito/`) |
| pensando | Le escribes a Claude Code · el Mac está inventando un chiste |
| feliz (breve) | Claude Code terminó de responder |
| ko | Lo botan (caída libre) · se cae el WiFi |
| asustado | Un golpe o movimiento brusco · frío · WiFi muy mala |
| mareado → enojado | Lo sacudes; a la 3ª sacudida en 20 s se enoja («¡Ya basta!») · 3 códigos de emparejamiento mal puestos |
| llorando | 3 alertas de error en 30 min |
| confundido | Una orden que no entiende (expresión, secuencia, aviso o reacción que no existe, JSON inválido) |
| aburrido | Despierto, la cámara te ve y no pasa nada hace 20 min |
| enamorado | La 3ª sonrisa del día que te devuelve (cámara) · secuencia «enamorarse» |

El modo automático solo elige expresiones tranquilas (nada de ko, llorando o furioso sin motivo).

**Caras con Claude Code.** Ningún instalador copia `robotito-claude.py`: hazlo a mano (y de nuevo
cada vez que cambies el script). Usa el cliente de `robotito-notificaciones.py`, que
`instalar-inicio.sh` deja en esa misma carpeta, y la llave del emparejamiento.

```bash
cp mac/robotito-claude.py ~/Library/Application\ Support/Robotito/
```

Luego agrega los hooks en `~/.claude/settings.json` (junto a lo que ya tengas en `"hooks"`):

```json
{
  "hooks": {
    "UserPromptSubmit": [{"hooks": [{"type": "command", "command": "python3 \"$HOME/Library/Application Support/Robotito/robotito-claude.py\" pensando"}]}],
    "PreToolUse": [{"matcher": "", "hooks": [{"type": "command", "command": "python3 \"$HOME/Library/Application Support/Robotito/robotito-claude.py\" trabajando"}]}],
    "Stop": [{"hooks": [{"type": "command", "command": "python3 \"$HOME/Library/Application Support/Robotito/robotito-claude.py\" listo"}]}]
  }
}
```

## 4. Cómo funciona

- `Ojos.h`: cada ojo es un rectángulo redondeado con párpado superior (que puede inclinarse
  para enojo o tristeza) y un corte en arco por abajo (ojos sonrientes). Cada expresión define
  formas objetivo, y el código las interpola cuadro a cuadro (~30 fps) para que las transiciones
  sean suaves. Además hay parpadeo automático, miradas al azar y extras (los "..." al pensar,
  las "Zzz" al dormir).
- `robotito.ino`: bucle principal, pantallas, hora y modo noche.
- `Red.ino`: WiFi sin bloquear la animación, modo configuración (red propia + QR + DNS cautivo), mDNS.
- `Web.ino`: servidor HTTP, emparejamiento, API y actualización por WiFi.
- `Ajustes.h`: ajustes guardados en el módulo WiFi e identidad de cada unidad (nombre, clave de su red).
- `BusI2C.h`: protección contra cuelgues del bus I2C (destraba, reintenta y baja la velocidad si un ojo falla seguido).
- `Diagnostico.h`: watchdog y registro del último cuelgue (`/diag`). El bloque que sobrevive al reinicio va fijo en `0x20006800`: el SNU (que corre antes en cada arranque) usa la RAM hasta ~`0x200023E0` y pisaba la versión anterior (`.noinit`), por eso hasta la 2.3.2 salía "Me colgue en: ?". Debajo del bloque está la memoria dinámica, y encima, la pila (6 KB). `memoria_libre` en `/estado` es lo que le queda a `malloc`.
- `Historial.h`: últimos 20 reinicios en `/fs/fallas` del módulo WiFi (`/historial`).
- `Boca.h`: la pantalla TFT: boca, línea de estado, avisos, alertas, chistes y métricas.
- `Clima.h` · `Movimiento.h` · `Sonido.h`: el sensor de clima, el acelerómetro del Nano (sacudidas,
  caídas, inclinación) y la "voz" del zumbador (un ritmo por expresión).
- `Reacciones.ino`: reacciones al clima y a la señal WiFi. `Vision.ino`: los paquetes UDP de la
  visión del Mac y `/reaccion`. `Mqtt.ino`: alertas por MQTT.
- `web/control.html` / `web/config.html`: la página de control y la de configuración del WiFi.
  `pagina_web.h` y `pagina_config.h` son su versión comprimida (ver abajo).
- `matematica.cpp` · `dtostrf.cpp`: funciones matemáticas en `float` que reemplazan a las de la
  librería, para que el programa no arrastre la doble precisión (ver *Límite de tamaño*).
- `Logica.h`: funciones puras (leer la URL, pasar texto a la fuente de la pantalla, CRC32), sin
  hardware: se prueban en el computador (ver *Pruebas*).
- `Alerta.h` · `Peticion.h` · `Reacciones.h`: tipos compartidos (van en `.h` porque el IDE de
  Arduino declara las funciones de los `.ino` antes que los tipos definidos en ellos).

### Salud: ¿por qué se reinició?

El servicio de avisos del Mac trae un **vigía**: cada 30 s le pregunta a Robotito cómo está y lo anota en `~/Library/Logs/robotito-salud.csv`. Los reinicios y cortes quedan en `~/Library/Logs/robotito-eventos.log`. Resumen:

```
python3 mac/robotito-notificaciones.py salud        # últimas 24 h
python3 mac/robotito-notificaciones.py salud 72     # últimas 72 h
```

Muestra disponibilidad, el tiempo de respuesta (mediana, p90 y máximo), los cuadros por segundo de
los ojos, memoria, señal WiFi, el paso más lento y el historial de reinicios guardado en Robotito. Si existe `robotito/build/robotito-<versión>.elf` (ver [Actualizar por WiFi](#actualizar-por-wifi)), traduce la dirección del cuelgue al nombre de la función: guarda el `.elf` de cada versión que subas (la carpeta `build/` no se sube a git).

**Nota técnica (WiFiNINA 2.1.1 + firmware 1.5.0):** las *Preferences* del módulo no sobreviven a
un reinicio, y los archivos solo se guardan bien si (largo del nombre + largo de cada bloque)
deja resto 1 al dividir por 4. `EscritorNina` (en `Ajustes.h`) respeta esa regla; cualquier
archivo nuevo en el módulo debe usarlo, con un nombre de largo 2 (mod 4), como `/fs/ajuste`.

Para añadir una expresión nueva: agrégala al `enum Expresion` y a `NOMBRES_EXPRESION`, define su
forma en `setExpresion()` y su movimiento en `comportamiento()`. Después dale su ícono en `ICONO` de
`web/control.html`, súmala a la lista de expresiones del comienzo de este README y regenera la página
(abajo): la lista de la página sale sola de `NOMBRES_EXPRESION`, y `generar.py` avisa si falta un ícono
o si el README no calza.

**Páginas web.** Se editan en `robotito/web/control.html` y `robotito/web/config.html`. Después,
desde la carpeta `robotito/`, corre `python3 web/generar.py`: las comprime (de 28 a 10 KB) y
escribe `pagina_web.h` y `pagina_config.h`, que son los que se compilan. Robotito las envía
comprimidas y el navegador las descomprime solo.

**Pruebas.** Lo que no toca hardware se prueba en el computador, y la CI lo corre en cada cambio:

```bash
make -C tests/host                                        # C++: Logica.h, Alerta.h, matematica.cpp
pip install -r mac/tests/requirements.txt && pytest mac/tests   # Python: servicios del Mac
```

`tests/host` compila con un `Arduino.h` falso y con AddressSanitizer y UBSan. Las pruebas del Mac
usan un `HOME` temporal, así que nunca tocan tu `config.json`.

En cada PR, la CI además **muta las líneas cambiadas** (Mull para C++ y mutmut para `mac/`): cambia
un `<` por `<=`, un `+` por `-`... y falla si las pruebas no lo notan. Si una línea nueva o cambiada
no tiene prueba que la cubra, hay que agregarla (`.github/scripts/mutar-*.sh`).

## Herramientas

Programas aparte, para probar una pieza antes de sumarla a Robotito (cada uno se sube por USB y
se mira en el Monitor Serie a 115200 baudios):

| Carpeta | Para qué |
|---|---|
| `herramientas/PruebaClima/` | Comprueba el sensor AHT20 + BMP280 (librerías **Adafruit AHTX0** y **Adafruit BMP280**) |
| `herramientas/PruebaMQTT/` | Comprueba la conexión al broker MQTT con TLS y mide cuánto bloquea. Copia su `arduino_secrets.example.h` |
| `herramientas/medir.sh` | Con Robotito encendido, mide p50 y p90 de la página, `/estado`, un aviso y el reinicio; con `--ota archivo.bin`, también la actualización por WiFi (reinicia a Robotito varias veces) |
| `herramientas/huella-instaladores.sh` | Corre los instaladores del Mac en un `HOME` falso y anota qué archivos dejan y qué comandos llaman: si dos versiones dejan la misma huella, se comportan igual |
| `herramientas/PuenteESP32CAM/` | Convierte el Nano en un adaptador USB-serie para cargar la cámara si no tienes la plaquita ESP32-CAM-MB |

## Seguridad

- Las claves van en `arduino_secrets.h` y en `~/Library/Application Support/Robotito/config.json`,
  que nunca se suben a git. Los programas compilados (`build/`, `*.bin`, `*.elf`) llevan esas
  claves adentro: no los compartas.
- La API de Robotito y la de la cámara van por HTTP dentro de tu red (el video de la cámara acepta en
  la URL, `?k=`, una llave que cambia en cada encendido; la foto y la página piden la clave). Es razonable en la casa, pero **no las expongas a internet**.
  Para recibir alertas desde afuera usa MQTT o el túnel, que solo deja pasar `/alerta` con su propia llave.
- **Dentro de tu WiFi, la llave viaja sin cifrar**: en la cabecera `X-Robotito-Token` y
  en cada paquete UDP de la visión. Quien conozca la clave de tu WiFi puede capturarla, y con
  ella manejar a Robotito; instalarle otro programa u olvidar los equipos piden además el código
  de su pantalla. Por eso, a las visitas dales la **red de
  invitados** del router, no la principal. Si sospechas que alguien la tiene: *Ajustes → Olvidar
  equipos* crea una llave nueva (y vuelve a emparejar el Mac); la de alertas se cambia aparte.
- El emparejamiento se bloquea solo si alguien prueba códigos (ver *Su página y el
  emparejamiento*). La clave de la red propia es al azar y se guarda en Robotito: no se puede
  deducir leyendo este código.
- La cámara pide usuario y clave en cada petición (HTTP Basic, también sin cifrar dentro de la
  red); su video usa además una llave que cambia en cada encendido.

## Licencia y cita

El código (`robotito/`, `camara/`, `mac/` y `herramientas/`) está bajo licencia [MIT](LICENSE).
La carcasa, la documentación y las fotos (`carcasa/`, `docs/`, `imagenes/` y los README), bajo
[CC BY 4.0](carcasa/LICENSE.md). Puedes usarlos, modificarlos y compartirlos, incluso con fines
comerciales, siempre que des crédito: **«Robotito, de Francisco de Brito»**, con un enlace a este
repositorio (<https://github.com/frandbf/Robotito>). Si lo usas en un trabajo o una publicación, el botón *Cite this repository* de GitHub
(de [`CITATION.cff`](CITATION.cff)) te da la cita lista.
