#!/usr/bin/env python3
"""robotito-notificaciones.py — Reenvía las notificaciones de macOS a Robotito.

macOS guarda cada notificación que aparece (de cualquier app) en una base de datos
local. Este programa la revisa cada 2 segundos y, cuando aparece una nueva, le
manda a Robotito el tipo de aviso, un texto limpio y, para las apps que no tienen
ícono propio en Robotito (Cursor, Calendario...), el ícono real de la app.

Uso:   python3 robotito-notificaciones.py emparejar [nombre o IP]   (la primera vez)
       python3 robotito-notificaciones.py           (Ctrl+C para detenerlo)
       python3 robotito-notificaciones.py apps      (lista qué apps te han notificado)
       python3 robotito-notificaciones.py prueba    (manda un aviso de prueba con el ícono de Cursor)
       python3 robotito-notificaciones.py chiste    (pide un chiste al LLM local y se lo manda ya)
       python3 robotito-notificaciones.py chiste ver   (muestra 5 chistes aquí, sin mandarlos)

Chistes: de vez en cuando (ver CHISTE_CADA_MIN) le pide un chiste corto al LLM local (Ollama)
y Robotito lo muestra: la pregunta, y cuando terminó de pasar, el remate y una risa. Solo si
estás usando el Mac, fuera del horario de silencio y con Ollama abierto; si no, se salta.

"emparejar" busca a Robotito en la red (o usa el nombre/IP que le des), le pide un código
que Robotito muestra en su pantalla y guarda la llave en
~/Library/Application Support/Robotito/config.json. Sin llave, Robotito no acepta avisos.
"""
import os, re, sys, json, time, random, socket, sqlite3, plistlib, struct, subprocess, tempfile, threading, unicodedata
import collections, datetime, math, urllib.error, urllib.parse, urllib.request

CONFIG = os.path.expanduser("~/Library/Application Support/Robotito/config.json")


def leer_config():
    try:
        with open(CONFIG) as f:
            return json.load(f)
    except (OSError, ValueError):
        return {}


def guardar_config(c):
    os.makedirs(os.path.dirname(CONFIG), exist_ok=True)
    tmp = CONFIG + ".tmp"
    with open(os.open(tmp, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600), "w") as f:  # solo tu usuario
        json.dump(c, f, indent=2)
    os.replace(tmp, CONFIG)


_cfg = leer_config()
# Nombre en la red (ej: robotito-4f2a.local) y la última IP que funcionó (por si el mDNS falla).
# Las variables de entorno ROBOTITO / ROBOTITO_IP mandan sobre lo guardado.
ROBOTITO = os.environ.get("ROBOTITO") or _cfg.get("host") or "robotito.local"
ROBOTITO_IP = os.environ.get("ROBOTITO_IP") or _cfg.get("ip") or ""
LLAVE = _cfg.get("token", "")
CADA = 2          # segundos entre revisiones
DURACION = 12000  # ms que el aviso queda en pantalla
LADO_ICONO = 96   # px del ícono de la app en la pantalla de la boca
LARGO_MENSAJE = 50  # la boca muestra 2 líneas de 26 letras

# Horario de silencio: entre estas horas no se avisa a Robotito (las notificaciones
# de la noche se descartan, no se acumulan para la mañana). Para desactivarlo: None.
SILENCIO_DESDE = 22   # 22:00
SILENCIO_HASTA = 8    # 08:00


def hora():
    """Fecha y hora para el registro."""
    return time.strftime("%d-%m %H:%M:%S")


def en_silencio():
    if SILENCIO_DESDE is None:
        return False
    h = time.localtime().tm_hour
    if SILENCIO_DESDE <= SILENCIO_HASTA:
        return SILENCIO_DESDE <= h < SILENCIO_HASTA
    return h >= SILENCIO_DESDE or h < SILENCIO_HASTA   # cruza la medianoche

# ---- Chistes del LLM local -----------------------------------------------------
CHISTES = True                     # False: sin chistes
OLLAMA = "http://localhost:11434"  # Ollama (la app debe estar abierta)
MODELO_CHISTES = "gemma4"
CHISTE_CADA_MIN = (45, 120)        # minutos entre chistes, al azar dentro de este rango
CHISTE_SI_INACTIVO_MENOS_DE = 300  # s sin tocar teclado ni mouse: si pasa de esto, no hay chiste
HISTORIAL_CHISTES = os.path.join(os.path.dirname(CONFIG), "chistes.json")  # para no repetir
LARGO_PREGUNTA, LARGO_REMATE = 52, 80  # lo que Robotito puede mostrar

TEMAS_CHISTE = ["robots", "computadores", "programadores", "la oficina", "el café", "animales",
                "la comida", "el colegio", "los deportes", "la música", "el clima", "las matemáticas",
                "el doctor", "el espacio", "las frutas", "los pájaros", "el mar", "los dinosaurios"]

SISTEMA_CHISTE = (
    "Eres Robotito, un robot de escritorio simpático. Cuentas chistes cortos, blancos y aptos "
    "para todo público, en español. Lo mejor son los juegos de palabras y los dobles sentidos "
    "cuya gracia se entiende al tiro, como estos:\n"
    "- ¿Qué hace una abeja en el gimnasio? -> ¡Zumba!\n"
    "- ¿Cuál es el café más peligroso del mundo? -> El ex-preso.\n"
    "- ¿Por qué el libro de matemáticas está triste? -> Porque tiene muchos problemas.\n"
    "- ¿Qué le dice un techo a otro? -> Techo de menos.\n"
    "Inventa uno distinto a estos. Varía la forma de la pregunta. "
    "La pregunta tiene como máximo 50 caracteres y el remate como máximo 60; el remate es corto y "
    "va directo al chiste, sin explicarlo. Sin emojis. Responde solo con el JSON pedido.")

# Identificador de la app → tipo de aviso. Las que no estén aquí usan "campana" y se
# muestran con su nombre y su ícono real.
TIPOS = {
    "com.apple.mail": "email",
    "com.microsoft.outlook": "email",
    "com.readdle.smartemail-mac": "email",      # Spark
    "com.google.chrome": "campana",             # (Gmail web avisa por Chrome)
    "com.tinyspeck.slackmacgap": "slack",
    "net.whatsapp.whatsapp": "mensaje",
    "desktop.whatsapp": "mensaje",
    "com.apple.mobilesms": "mensaje",           # Mensajes
    "ru.keepcoder.telegram": "mensaje",
    "com.hnc.discord": "mensaje",
    "com.anthropic.claudefordesktop": "claude",
}

# Lo que Robotito antepone al texto en cada tipo (para calcular cuánto texto cabe)
PREFIJOS = {"email": "Email de ", "slack": "Slack: ", "mensaje": "Mensaje de ", "claude": "Claude: "}

# Nombre corto para apps cuyo nombre real es largo o poco claro
NOMBRES = {
    "com.google.chrome": "Chrome",
    "com.todesktop.230313mzl4w4u92": "Cursor",
}

# Avisos que llegan por Chrome: se reconocen por el sitio (subtítulo de la notificación)
SITIOS = {
    "web.whatsapp.com": "mensaje",    # WhatsApp Web
    "mail.google.com": "email",       # Gmail
    "app.slack.com": "slack",
}

# De Claude solo avisan las notificaciones que contengan alguna de estas frases
# (en minúsculas). Agrega o quita las que quieras.
CLAUDE_FRASES = (
    "esperando tu respuesta", "waiting for your", "needs your",
    "permiso", "permission", "aprobar", "approve",
    "terminó", "termino", "completad", "finished", "completed",
)

# Frases en inglés del comienzo del título que se traducen (p. ej. Cursor: "Done • Tarea")
REESCRIBIR = [
    (re.compile(r"^(done|finished|completed)\s*[-:]\s*", re.I), "Listo: "),
    (re.compile(r"^(error|failed)\s*[-:]\s*", re.I), "Error: "),
]

# Apps que nunca deben avisar a Robotito
IGNORAR = {
    "com.macpaw.cleanmymac4",
    "com.paragon-software.ntfs.notification-agent",
}
IGNORAR_PREFIJOS = ("_system_center_:",)        # avisos internos del sistema

BD = os.path.expanduser("~/Library/Group Containers/group.com.apple.usernoted/db2/db")
CACHE = os.path.expanduser("~/Library/Caches/Robotito/iconos")


def conectar():
    return sqlite3.connect(f"file:{BD}?mode=ro", uri=True, timeout=2)


def sin_acceso(e):
    return ("macOS no me deja leer las notificaciones (" + str(e) + ").\n"
            "Abre Ajustes del Sistema → Privacidad y seguridad → Acceso total al disco,\n"
            "activa la app desde donde lo ejecutas (Terminal o 'Robotito Avisos').")


# rec_id es INTEGER PRIMARY KEY sin AUTOINCREMENT: si cierras la notificación más reciente, la
# siguiente reusa su número. Por eso se lee desde un poco antes del último visto y se descarta
# por uuid lo que ya se vio (#9).
MARGEN_REC_ID = 50


def vistos_nuevos():
    """Los uuid ya vistos: recuerda los últimos 200."""
    return collections.deque(maxlen=4 * MARGEN_REC_ID)


def leer_nuevas(bd, ultimo, vistos):
    """Las notificaciones que aún no se vieron, y el rec_id más alto visto. Con ultimo=None (al
    arrancar) parte del más alto y las que ya estaban solo se marcan como vistas."""
    tope = bd.execute("select coalesce(max(rec_id), 0) from record").fetchone()[0]
    ultimo = tope if ultimo is None else min(ultimo, tope)   # si se borraron las más recientes, sus números vuelven a usarse
    filas = bd.execute(
        "select r.rec_id, r.uuid, a.identifier, r.data from record r join app a using(app_id) "
        "where r.rec_id > ? order by r.rec_id", (ultimo - MARGEN_REC_ID,)).fetchall()
    nuevas = []
    for rec_id, uuid, bundle, datos in filas:
        ultimo = max(ultimo, rec_id)
        if uuid in vistos:
            continue
        vistos.append(uuid)
        nuevas.append((bundle, datos))
    return nuevas, ultimo


FALLOS_BD_MAX = 30  # vueltas seguidas sin poder leer la base (1 min): sale y launchd lo reinicia (#9)


# ---- Texto -------------------------------------------------------------------

# La pantalla solo tiene letras básicas (Robotito convierte las tildes y la ñ).
# Lo demás se cambia por algo parecido; emojis y otros símbolos se quitan.
SIMBOLOS = str.maketrans({
    "•": "-", "·": "-", "–": "-", "—": "-", "‒": "-", "→": ">", "←": "<",
    "…": "...", "‘": "'", "’": "'", "“": '"', "”": '"', "«": '"', "»": '"',
    "✓": "", "✔": "", "✅": "", " ": " ",
})
LETRAS_OK = set("áéíóúñüÁÉÍÓÚÑÜ¿¡°")  # Robotito las dibuja (fuente CP437)


def limpiar(s):
    if isinstance(s, (list, tuple)):   # algunas apps mandan el texto como lista
        s = " ".join(str(x) for x in s if x)
    elif s is not None and not isinstance(s, str):
        s = str(s)
    s = (s or "").translate(SIMBOLOS)
    salida = []
    for ch in s:
        if ord(ch) < 128 or ch in LETRAS_OK:
            salida.append(ch)
        else:   # "ç" → "c"; un emoji no tiene equivalente y desaparece
            salida.append(unicodedata.normalize("NFKD", ch).encode("ascii", "ignore").decode())
    return " ".join("".join(salida).split())


def recortar(s, n):
    if len(s) <= n:
        return s
    corte = s.rfind(" ", 0, n - 2)
    if corte < n // 2:
        corte = n - 2
    return s[:corte].rstrip(" -:,") + ".."


# ---- Apps: nombre e ícono ----------------------------------------------------

_rutas = {}


def ruta_app(bundle):
    if bundle not in _rutas:
        try:
            r = subprocess.run(["mdfind", f"kMDItemCFBundleIdentifier == '{bundle}'c"],
                               capture_output=True, text=True, timeout=5).stdout.split("\n")
            _rutas[bundle] = next((p for p in r if p.endswith(".app")), None)
        except Exception:
            _rutas[bundle] = None
    return _rutas[bundle]


def nombre_app(bundle):
    if bundle in NOMBRES:
        return NOMBRES[bundle]
    nombre = ""
    ruta = ruta_app(bundle)
    if ruta:
        try:   # nombre en el idioma del Mac ("Fotos", "Calendario")
            nombre = subprocess.run(["mdls", "-raw", "-name", "kMDItemDisplayName", ruta],
                                    capture_output=True, text=True, timeout=5).stdout.strip()
        except Exception:
            pass
        if not nombre or nombre == "(null)":
            nombre = os.path.basename(ruta)
        nombre = nombre[:-4] if nombre.endswith(".app") else nombre
    nombre = limpiar(nombre or bundle.split(".")[-1].capitalize())
    NOMBRES[bundle] = nombre[:15]
    return NOMBRES[bundle]


# Dibuja el ícono de la app sobre fondo negro (el de la pantalla) y lo guarda como BMP.
# El ícono se agranda un 18% porque los íconos de macOS traen un margen transparente.
ICONO_JS = r"""
ObjC.import('AppKit');
function run(argv) {
  var ruta = argv[0], salida = argv[1], n = parseInt(argv[2]);
  var icono = $.NSWorkspace.sharedWorkspace.iconForFile(ruta);
  var m = n * 0.09;
  var lienzo = $.NSImage.alloc.initWithSize($.NSMakeSize(n, n));
  lienzo.lockFocus;
  $.NSColor.blackColor.setFill;
  $.NSRectFill($.NSMakeRect(0, 0, n, n));
  icono.drawInRectFromRectOperationFraction($.NSMakeRect(-m, -m, n + 2 * m, n + 2 * m),
                                            $.NSMakeRect(0, 0, 0, 0), 2, 1.0);
  var rep = $.NSBitmapImageRep.alloc.initWithFocusedViewRect($.NSMakeRect(0, 0, n, n));
  lienzo.unlockFocus;
  rep.representationUsingTypeProperties(1, $({})).writeToFileAtomically(salida, true);
}
"""


def bmp_a_rgb565(datos, n):
    """BMP de 24 o 32 bits → n*n píxeles RGB565 (2 bytes little-endian), fila por fila."""
    inicio, = struct.unpack_from("<I", datos, 10)
    ancho, alto, _, bits, compresion = struct.unpack_from("<iiHHI", datos, 18)
    if ancho != n or abs(alto) != n or bits not in (24, 32):
        raise ValueError(f"BMP inesperado {ancho}x{alto} {bits} bits")
    mascaras = (0xFF0000, 0x00FF00, 0x0000FF)
    if bits == 32 and compresion == 3:
        mascaras = struct.unpack_from("<III", datos, 54)
    def canal(px, m):
        return ((px & m) >> ((m & -m).bit_length() - 1)) & 0xFF
    bpp = bits // 8
    fila_bytes = (n * bpp + 3) & ~3
    salida = bytearray()
    for y in range(n):
        fila = y if alto < 0 else n - 1 - y        # alto > 0: el BMP va de abajo hacia arriba
        base = inicio + fila * fila_bytes
        for x in range(n):
            p = base + x * bpp
            if bpp == 4:
                px, = struct.unpack_from("<I", datos, p)
                r, g, b = (canal(px, m) for m in mascaras)
            else:
                b, g, r = datos[p], datos[p + 1], datos[p + 2]
            salida += struct.pack("<H", ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3))
    return bytes(salida)


def icono_app(bundle):
    """Ícono de la app listo para Robotito (bytes), o None si no se pudo."""
    archivo = os.path.join(CACHE, f"{bundle}-{LADO_ICONO}.565")
    if os.path.exists(archivo):
        with open(archivo, "rb") as f:
            return f.read()
    ruta = ruta_app(bundle)
    if not ruta:
        return None
    try:
        os.makedirs(CACHE, exist_ok=True)
        with tempfile.TemporaryDirectory() as tmp:
            bmp = os.path.join(tmp, "icono.bmp")
            subprocess.run(["osascript", "-l", "JavaScript", "-e", ICONO_JS, ruta, bmp, str(LADO_ICONO)],
                           capture_output=True, timeout=15, check=True)
            with open(bmp, "rb") as f:
                datos = bmp_a_rgb565(f.read(), LADO_ICONO)
        with open(archivo, "wb") as f:
            f.write(datos)
        return datos
    except Exception as e:
        print(hora(), "(no pude sacar el ícono de", bundle, f"→ {e})")
        return None


# ---- Hablar con Robotito -----------------------------------------------------------

_ip_conocida = None
# IP → cuándo respondió Robotito ahí por última vez. Dentro de CONFIRMADA_POR s no se vuelve a
# preguntar /hola (una racha de avisos hace uno solo); después sí, por si el router se la dio a
# otro aparato mientras tanto. #33
_confirmadas = {}
CONFIRMADA_POR = 60
reloj = time.monotonic


class SinLlave(Exception):
    pass


def es_robotito(host, timeout):
    """¿En esa dirección responde Robotito? (/hola no pide llave)"""
    try:
        return json.loads(urllib.request.urlopen(f"http://{host}/hola", timeout=timeout).read()).get("robotito") is True
    except Exception:
        return False


def _error_de(e):
    """El texto que Robotito manda en un error ({"error": "..."}), o el código HTTP."""
    try:
        texto = json.loads(e.read()).get("error")
    except (ValueError, OSError, AttributeError):
        return f"HTTP {e.code}"
    return texto or f"HTTP {e.code}"


def pedir(ruta, datos=None, llave=True, timeout=8):
    """Manda una orden a Robotito y devuelve la respuesta (JSON ya leído).
    Prueba primero la última IP que funcionó (no depende del mDNS), luego el nombre."""
    global _ip_conocida
    # La IP guardada va antes que el nombre: resolver robotito-….local puede tardar 5 s. #33
    destinos = [_ip_conocida, ROBOTITO_IP, ROBOTITO]
    errores = []
    for host in dict.fromkeys(d for d in destinos if d):
        # Una IP guardada puede tenerla ahora otro aparato (el router la reasignó): antes de
        # mandarle la llave, confirma que es Robotito. Por nombre, el mDNS ya dice quién es. #2
        if (llave and LLAVE and reloj() - _confirmadas.get(host, float("-inf")) >= CONFIRMADA_POR
                and re.match(r"^\d+\.\d+\.\d+\.\d+(:\d+)?$", host) and not es_robotito(host, timeout)):
            errores.append(f"{host} no es Robotito")
            continue
        req = urllib.request.Request(f"http://{host}{ruta}", data=datos, method="POST" if datos else "GET")
        if llave and LLAVE:
            req.add_header("X-Robotito-Token", LLAVE)
        try:
            cuerpo = urllib.request.urlopen(req, timeout=timeout).read()
        except urllib.error.HTTPError as e:
            if e.code == 401:
                raise SinLlave() from None
            raise
        except Exception as e:
            errores.append(f"{host}: {e}")
            _confirmadas.pop(host, None)  # dejó de responder: la próxima vez se vuelve a confirmar
            continue
        _confirmadas[host] = reloj()
        if host == ROBOTITO:
            try:
                _ip_conocida = socket.gethostbyname(ROBOTITO)
            except OSError:
                pass
        else:
            _ip_conocida = host
        if _ip_conocida and _ip_conocida != _cfg.get("ip") and LLAVE:
            _cfg["ip"] = _ip_conocida  # recuerda la IP nueva para la próxima vez
            guardar_config(_cfg)
        try:
            return json.loads(cuerpo or b"{}")
        except ValueError:
            return {}
    raise OSError(f"no responde en {' ni '.join(d for d in destinos if d)} ({'; '.join(errores)})")


def avisar(tipo, texto, app="", icono=None):
    params = {"t": texto, "ms": DURACION}
    if app:
        params["a"] = app
    if icono:
        params["ic"] = LADO_ICONO
    try:
        pedir(f"/n/{tipo}?{urllib.parse.urlencode(params)}", datos=icono)
        # Sin el texto: remitentes y títulos no quedan en ~/Library/Logs (#9)
        print(hora(), "→", tipo + (f" ({app})" if app else ""), "(con ícono)" if icono else "")
    except SinLlave:
        print(hora(), "✗ Robotito no reconoce este Mac. Ejecuta:",
              "python3 robotito-notificaciones.py emparejar")
    except Exception as e:
        print(hora(), "✗ No pude hablar con Robotito:", e)


class Mensajero:
    """Manda los avisos a Robotito desde otro hilo: con Robotito colgado cada aviso esperaba
    8 s, y sacar un ícono nuevo hasta 15 s, con el ciclo detenido (V3). Si llegan varios
    mientras manda uno, queda el último, como en el ciclo."""

    def __init__(self):
        self._pendiente = None
        self._hay = threading.Condition()
        self._hilo = None   # se crea con el primer aviso: quien solo importa el cliente no lo paga

    def avisar(self, tipo, texto, app, bundle_icono):
        with self._hay:
            if not self._hilo:
                self._hilo = threading.Thread(target=self._correr, daemon=True)
                self._hilo.start()
            self._pendiente = (tipo, texto, app, bundle_icono)
            self._hay.notify()

    def _correr(self):
        while True:
            with self._hay:
                while self._pendiente is None:
                    self._hay.wait()
                tipo, texto, app, bundle_icono = self._pendiente
                self._pendiente = None
            avisar(tipo, texto, app, icono_app(bundle_icono) if bundle_icono else None)


mensajero = Mensajero()


def zona_minutos():
    off = datetime.datetime.now().astimezone().utcoffset()
    return int(off.total_seconds() // 60)


def enviar_hora():
    """Le dice a Robotito la zona horaria del Mac (para su reloj y su modo noche)."""
    try:
        pedir(f"/hora?tz={zona_minutos()}")
    except Exception:
        pass


# ---- Emparejar ----------------------------------------------------------------------

def buscar_robotitos(segundos=3):
    """Busca Robotitos en la red con Bonjour (servicio _robotito._tcp). Devuelve nombres de host."""
    try:
        p = subprocess.Popen(["dns-sd", "-B", "_robotito._tcp", "local."], stdout=subprocess.PIPE, text=True)
        time.sleep(segundos)
        p.terminate()
        salida = p.communicate(timeout=2)[0]
    except Exception:
        return []
    instancias = []
    for linea in salida.splitlines():
        m = re.search(r"\sAdd\s.*_robotito\._tcp\.\s+(.+)$", linea)
        if m and m.group(1).strip() not in instancias:
            instancias.append(m.group(1).strip())
    hosts = []
    for inst in instancias:  # "Robotito-4F2A" → su nombre de host (robotito-4f2a.local)
        try:
            p = subprocess.Popen(["dns-sd", "-L", inst, "_robotito._tcp", "local."], stdout=subprocess.PIPE, text=True)
            time.sleep(1.5)
            p.terminate()
            m = re.search(r"can be reached at (\S+?)\.?:\d+", p.communicate(timeout=2)[0])
            if m:
                hosts.append(m.group(1))
        except Exception:
            pass
    return hosts


def emparejar(destino=None):
    global ROBOTITO, ROBOTITO_IP, LLAVE, _ip_conocida
    if not destino:
        print("Buscando Robotitos en la red…")
        hosts = buscar_robotitos()
        if not hosts:
            hosts = [h for h in (_cfg.get("host"), "robotito.local") if h]
        if len(hosts) > 1:
            for i, h in enumerate(hosts, 1):
                print(f"  {i}. {h}")
            n = input("¿Cuál? (número): ").strip()
            destino = hosts[int(n) - 1] if n.isdigit() and 0 < int(n) <= len(hosts) else hosts[0]
        else:
            destino = hosts[0]
    ROBOTITO, ROBOTITO_IP, LLAVE, _ip_conocida = destino, "", "", None
    try:
        hola = pedir("/hola", llave=False)
    except Exception as e:
        sys.exit(f"No encontré a Robotito en {destino} ({e}).\n"
                 "Prueba con su IP (la muestra abajo en su pantalla): emparejar 192.168.1.50")
    nombre = hola.get("nombre", "robotito")
    print(f"Encontré a {nombre} (versión {hola.get('version', '?')}).")
    try:
        pedir("/emparejar/pedir", llave=False)
    except urllib.error.HTTPError as e:
        if e.code == 429:
            sys.exit(f"Robotito no da un código nuevo todavía: {_error_de(e)}")
        raise
    for _ in range(3):
        pin = re.sub(r"\D", "", input("Escribe el código de 6 números que muestra Robotito: "))
        try:
            r = pedir(f"/emparejar?pin={pin}", llave=False)
        except SinLlave:
            continue
        except urllib.error.HTTPError as e:
            if e.code == 403:
                print("Ese código no es. Intenta de nuevo.")
                continue
            if e.code == 429:
                sys.exit("Demasiados códigos incorrectos: Robotito bloqueó el emparejamiento por un rato.")
            sys.exit(f"Robotito respondió un error ({e.code}). Pide un código nuevo.")
        if r.get("token"):
            LLAVE = r["token"]
            ip = _ip_conocida if _ip_conocida and re.match(r"^\d+\.\d+\.\d+\.\d+$", _ip_conocida) else ""
            if not ip:
                try:
                    ip = socket.gethostbyname(destino)
                except OSError:
                    pass
            host = destino if not re.match(r"^\d+\.\d+\.\d+\.\d+$", destino) else nombre + ".local"
            _cfg.update({"host": host, "ip": ip, "token": LLAVE})
            guardar_config(_cfg)
            enviar_hora()
            print(f"¡Listo! Este Mac quedó emparejado con {host}. Guardado en {CONFIG}")
            print("Si usas el arranque automático, reinícialo: bash instalar-inicio.sh")
            return
    sys.exit("Demasiados intentos. Vuelve a ejecutar emparejar.")


def leer(datos):
    """Devuelve (título, subtítulo, texto) de una notificación."""
    try:
        req = plistlib.loads(datos).get("req", {})
        return req.get("titl") or "", req.get("subt") or "", req.get("body") or ""
    except Exception:
        return "", "", ""


def clasificar(bundle, titulo, subtitulo, cuerpo):
    """Decide qué aviso mostrar: (tipo, texto, nombre de app o "", bundle para el ícono o None),
    o None si no hay que avisar."""
    app = bundle.lower()
    tipo = TIPOS.get(app, "campana")
    titulo, subtitulo, cuerpo = limpiar(titulo), limpiar(subtitulo), limpiar(cuerpo)
    for patron, nuevo in REESCRIBIR:
        titulo = patron.sub(nuevo, titulo)

    if app == "com.google.chrome":
        sitio = subtitulo.lower()
        for dominio, t in SITIOS.items():
            if dominio in sitio:
                return t, recortar(titulo or dominio, LARGO_MENSAJE - len(PREFIJOS.get(t, ""))), "", None
        texto = titulo or cuerpo or sitio
        return "campana", recortar(texto, LARGO_MENSAJE - 8), "Chrome", bundle
    if tipo == "claude":
        junto = f"{titulo} {subtitulo} {cuerpo}".lower()
        if not any(f in junto for f in CLAUDE_FRASES):
            return None
        return "claude", recortar(titulo or "Claude", LARGO_MENSAJE - 8), "", None
    if tipo == "slack":
        texto = subtitulo if subtitulo and not subtitulo.startswith("_") else titulo
        return "slack", recortar(texto or "Slack", LARGO_MENSAJE - 7), "", None
    if tipo != "campana":
        return tipo, recortar(titulo or subtitulo, LARGO_MENSAJE - len(PREFIJOS[tipo])), "", None

    # App sin ícono propio en Robotito: su nombre + el mensaje + su ícono real
    nombre = nombre_app(bundle)
    texto = titulo
    if not texto or texto.lower() == nombre.lower():
        texto = subtitulo or cuerpo
    return "campana", recortar(texto, LARGO_MENSAJE - len(nombre) - 2), nombre, bundle


# ---- Chistes ------------------------------------------------------------------------

def segundos_inactivo():
    """Segundos desde que tocaste el teclado o el mouse (macOS)."""
    try:
        salida = subprocess.run(["ioreg", "-c", "IOHIDSystem", "-d", "4"],
                                capture_output=True, text=True, timeout=5).stdout
        m = re.search(r'"HIDIdleTime" = (\d+)', salida)
        return int(m.group(1)) / 1e9 if m else 0
    except Exception:
        return 0


def leer_historial():
    try:
        with open(HISTORIAL_CHISTES) as f:
            return json.load(f)
    except (OSError, ValueError):
        return []


def guardar_historial(h):
    os.makedirs(os.path.dirname(HISTORIAL_CHISTES), exist_ok=True)
    with open(HISTORIAL_CHISTES, "w") as f:
        json.dump(h[-30:], f, ensure_ascii=False, indent=1)


def pedir_chiste(historial=()):
    """Le pide un chiste a Ollama. Devuelve (pregunta, remate) ya limpios, o None."""
    usados = {re.sub(r"\W", "", h.split("->")[0].lower()) for h in historial}
    for _ in range(3):
        pedido = f"Cuéntame un chiste corto sobre {random.choice(TEMAS_CHISTE)}."
        if historial:
            pedido += " No repitas ninguno de estos: " + " | ".join(historial[-12:])
        cuerpo = {
            "model": MODELO_CHISTES, "stream": False, "think": False, "keep_alive": "1m",
            "options": {"temperature": 1.0},
            "format": {"type": "object", "required": ["pregunta", "remate"],
                       "properties": {"pregunta": {"type": "string"}, "remate": {"type": "string"}}},
            "messages": [{"role": "system", "content": SISTEMA_CHISTE},
                         {"role": "user", "content": pedido}],
        }
        req = urllib.request.Request(f"{OLLAMA}/api/chat", json.dumps(cuerpo).encode(),
                                     {"Content-Type": "application/json"})
        respuesta = json.loads(urllib.request.urlopen(req, timeout=180).read())
        try:
            c = json.loads(respuesta["message"]["content"])
            pregunta, remate = limpiar(c.get("pregunta")), limpiar(c.get("remate"))
        except (KeyError, ValueError, AttributeError):
            continue
        clave = re.sub(r"\W", "", pregunta.lower())
        if (pregunta and remate and len(pregunta) <= LARGO_PREGUNTA and len(remate) <= LARGO_REMATE
                and clave not in usados):
            return pregunta, remate
    return None


def mandar_chiste(pregunta, remate):
    """True si Robotito lo mostró; False si estaba ocupado (alerta, otro chiste o de noche)."""
    datos = json.dumps({"pregunta": pregunta, "remate": remate}, ensure_ascii=False).encode()
    try:
        pedir("/chiste", datos=datos)
    except urllib.error.HTTPError as e:
        if e.code == 409:
            return False
        raise
    return True


class Chistes:
    """Cada CHISTE_CADA_MIN pide un chiste en segundo plano (el LLM tarda unos segundos)
    y, cuando está listo, se lo manda a Robotito desde el ciclo principal."""

    def __init__(self):
        self.proximo = time.time() + 60 * random.uniform(*CHISTE_CADA_MIN)
        self.listo = None        # (pregunta, remate) esperando a que Robotito esté libre
        self.reintento = time.time()  # si estaba ocupado: no antes de esta hora (#9)
        self.pidiendo = False
        self.historial = leer_historial()

    def _generar(self):
        try:
            self.listo = pedir_chiste(self.historial)
            if not self.listo:
                print(hora(), "(chiste) el modelo no dio uno que sirva; se salta")
        except Exception as e:
            print(hora(), f"(chiste) no pude hablar con Ollama ({e}); ¿está abierto?")
        self.pidiendo = False

    def revisar(self):
        ahora = time.time()
        if self.listo:
            if en_silencio():
                self.listo = None
                return
            if ahora < self.reintento:
                return
            pregunta, remate = self.listo
            try:
                if not mandar_chiste(pregunta, remate):
                    self.reintento = ahora + 300   # ocupado: se intenta en 5 minutos con el mismo
                    return
                print(hora(), "→ chiste:", pregunta, "→", remate)
                self.historial.append(f"{pregunta} -> {remate}")
                guardar_historial(self.historial)
            except Exception as e:
                print(hora(), "✗ No pude mandar el chiste:", e)
            self.listo = None
            self.proximo = ahora + 60 * random.uniform(*CHISTE_CADA_MIN)
            return
        if self.pidiendo or ahora < self.proximo:
            return
        self.proximo = ahora + 60 * random.uniform(*CHISTE_CADA_MIN)
        if en_silencio() or segundos_inactivo() > CHISTE_SI_INACTIVO_MENOS_DE:
            return   # de noche o no estás frente al Mac: este se lo salta
        self.pidiendo = True
        try:   # mientras el modelo inventa el chiste, Robotito pone cara de pensar
            pedir("/reaccion?e=pensando&ms=10000", timeout=3)
        except Exception:
            pass   # ocupado o de noche: no importa
        threading.Thread(target=self._generar, daemon=True).start()


# ---- Vigía de salud: le pregunta a Robotito cómo está cada 30 s y lo anota ----------------
# ~/Library/Logs/robotito-salud.csv  una fila cada 30 s (respondió, memoria, WiFi, encendido…)
# ~/Library/Logs/robotito-eventos.log  reinicios y cortes, con lo que dijo Robotito al volver
# Resumen: python3 robotito-notificaciones.py salud [horas]

VIGIA_CADA = 30
SALUD_CSV = os.path.expanduser("~/Library/Logs/robotito-salud.csv")
SALUD_DIAS = 30   # el CSV guarda los últimos 30 días (~2.880 filas al día) #9


def segundos_de_fila(linea):
    """Cuándo se anotó una fila del CSV (las que no se entienden cuentan como muy viejas)."""
    try:
        return time.mktime(time.strptime(linea[:19], "%Y-%m-%d %H:%M:%S"))
    except ValueError:
        return float("-inf")


def podar_salud(ahora):
    """Deja en el CSV solo el encabezado y las filas de los últimos SALUD_DIAS días."""
    if not os.path.exists(SALUD_CSV):
        return
    limite = ahora - SALUD_DIAS * 86400
    with open(SALUD_CSV) as f:
        lineas = f.readlines()
    encabezado = ",".join(COLUMNAS) + "\n"
    if lineas and encabezado.startswith(lineas[0].strip() + ","):   # un CSV de antes: le faltan columnas al final
        lineas[0] = encabezado
    with open(SALUD_CSV + ".tmp", "w") as f:
        f.writelines(lineas[:1] + [l for l in lineas[1:] if segundos_de_fila(l) >= limite])
    os.replace(SALUD_CSV + ".tmp", SALUD_CSV)
EVENTOS_LOG = os.path.expanduser("~/Library/Logs/robotito-eventos.log")
COLUMNAS = ["fecha", "responde", "ms", "mac_con_red", "version", "encendido_s", "memoria_libre",
            "memoria_min", "rssi", "lento_minuto_ms", "lento_minuto_paso", "reinicios_cuelgue",
            "ultimo_reinicio", "expresion", "rescates_i2c", "fps"]


def mac_con_red():
    """¿Este Mac tiene red? (abre un socket UDP sin mandar nada: solo pregunta si hay ruta)"""
    try:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as so:
            so.connect((_ip_conocida or ROBOTITO_IP or "192.168.1.1", 80))
            return so.getsockname()[0] not in ("0.0.0.0", "127.0.0.1")
    except OSError:
        return False


def anotar_evento(texto):
    linea = time.strftime("%Y-%m-%d %H:%M:%S") + "  " + texto
    print(hora(), "♥", texto)
    with open(EVENTOS_LOG, "a") as f:
        f.write(linea + "\n")


class Vigia:
    def __init__(self):
        self.encendido = None     # último tiempo encendido visto
        self.caido_desde = None   # sin respuesta desde (con el Mac con red)
        self.ultima_fila = 0
        self.proxima_poda = time.time()   # el CSV se poda al arrancar y luego una vez al día

    def correr(self):
        while True:
            try:
                self.revisar()
            except Exception as e:
                print(hora(), f"(vigía) {e!r}")
            time.sleep(VIGIA_CADA)

    def revisar(self):
        ahora = time.time()
        red = mac_con_red()
        dormido = self.ultima_fila and ahora - self.ultima_fila > 3 * VIGIA_CADA   # el Mac estuvo dormido
        self.ultima_fila = ahora
        t0 = time.time()
        try:
            e = pedir("/estado", timeout=5)
            ms = int((time.time() - t0) * 1000)
        except SinLlave:
            return
        except Exception:
            e, ms = None, None
        fila = {"fecha": time.strftime("%Y-%m-%d %H:%M:%S"), "responde": int(e is not None),
                "ms": ms if ms is not None else "", "mac_con_red": int(red)}
        if e:
            for k in COLUMNAS[4:]:
                fila[k] = e.get(k, "")
            fila["rescates_i2c"] = (e.get("ojos") or {}).get("rescates_i2c", "")
        if ahora >= self.proxima_poda:
            podar_salud(ahora)
            self.proxima_poda = ahora + 86400
        nuevo = not os.path.exists(SALUD_CSV)
        with open(SALUD_CSV, "a") as f:
            if nuevo:
                f.write(",".join(COLUMNAS) + "\n")
            f.write(",".join(str(fila.get(k, "")).replace(",", " ") for k in COLUMNAS) + "\n")

        if e is None:
            if red and self.caido_desde is None:
                self.caido_desde = ahora
                anotar_evento("Robotito no responde")
            return
        if self.caido_desde is not None:
            anotar_evento(f"Robotito volvió a responder tras {int(ahora - self.caido_desde)} s")
            self.caido_desde = None
        enc = e.get("encendido_s")
        if enc is None:   # programa anterior a la 2.3.3: sin datos de salud
            return
        if self.encendido is not None and enc < self.encendido:
            self.reinicio(e, dormido)
        elif self.encendido is None and enc < 600 and not dormido:
            self.reinicio(e, False)   # arrancó hace poco: también cuenta
        self.encendido = enc

    def reinicio(self, e, dormido):
        try:
            d = pedir("/diag", timeout=5)
        except Exception:
            d = {}
        partes = [f"REINICIO ({d.get('causa') or e.get('ultimo_reinicio', '?')})"]
        if d.get("cuelgue"):
            partes.append(f"trabado en: {d.get('paso', '?')}")
            if d.get("ruta"):
                partes.append(f"última dirección: {d['ruta']}")
            partes.append(f"pc={d.get('pc')} lr={d.get('lr')}")
        if d.get("encendido_antes_s") is not None:
            partes.append(f"estuvo encendido {d['encendido_antes_s'] // 60} min")
        partes.append(f"versión {e.get('version', '?')}")
        if dormido:
            partes.append("(el Mac estaba dormido: la hora es aproximada)")
        anotar_evento(" | ".join(partes))


def elf_para(version):
    carpeta = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "robotito", "build")
    ruta = os.path.join(carpeta, f"robotito-{version}.elf")
    if not os.path.exists(ruta):  # hasta la 2.7 se llamaban OjosRobotito-<versión>.elf
        ruta = os.path.join(carpeta, f"OjosRobotito-{version}.elf")
    return ruta if os.path.exists(ruta) else None


def funcion_en(elf, pc):
    """Nombre de la función en la dirección pc (con addr2line, si está instalado el compilador de Arduino)."""
    import glob
    a2l = glob.glob(os.path.expanduser("~/Library/Arduino15/packages/arduino/tools/arm-none-eabi-gcc/*/bin/arm-none-eabi-addr2line"))
    if not a2l or not elf or pc in ("0x0", "", None):
        return ""
    try:
        r = subprocess.run([a2l[0], "-f", "-C", "-e", elf, pc], capture_output=True, text=True, timeout=10)
        lineas = r.stdout.split("\n")
        return f"{lineas[0]} ({os.path.basename(lineas[1])})" if len(lineas) > 1 else ""
    except Exception:
        return ""


def comando_salud(horas):
    import csv
    desde = time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(time.time() - horas * 3600))
    filas = []
    if os.path.exists(SALUD_CSV):
        with open(SALUD_CSV) as f:
            filas = [x for x in csv.DictReader(f) if x["fecha"] >= desde]
    print(f"== Salud de Robotito: últimas {horas} h ==")
    if filas:
        con_red = [x for x in filas if x["mac_con_red"] == "1"]
        ok = [x for x in con_red if x["responde"] == "1"]
        print(f"Revisiones: {len(filas)}  ·  respondió {len(ok)} de {len(con_red)} "
              f"({100 * len(ok) / max(1, len(con_red)):.1f}%) con el Mac en red")
        mem = [int(x["memoria_libre"]) for x in ok if x["memoria_libre"].isdigit()]
        memmin = [int(x["memoria_min"]) for x in ok if x["memoria_min"].isdigit()]
        if mem:
            print(f"Memoria libre: ahora {mem[-1]} B · mínima vista {min(memmin or mem)} B "
                  f"(al principio {mem[0]} B)")
        rssi = [int(x["rssi"]) for x in ok if x["rssi"].lstrip("-").isdigit() and x["rssi"] != "0"]
        if rssi:
            print(f"Señal WiFi: promedio {sum(rssi) / len(rssi):.0f} dBm · peor {min(rssi)} dBm "
                  "(mejor que -67 está bien; peor que -80 es mala)")
            tramos = [("excelente", -50), ("muy buena", -60), ("buena", -67), ("regular", -70), ("mala", -80), ("muy mala", -999)]
            cuenta = {n: 0 for n, _ in tramos}
            for v in rssi:
                cuenta[next(n for n, lim in tramos if v >= lim)] += 1
            print("  tiempo en cada calidad: " + " · ".join(
                f"{n} {100 * c / len(rssi):.0f}%" for n, c in cuenta.items() if c))
        lentos = [x for x in ok if x["lento_minuto_ms"].isdigit()]
        if lentos:
            peor = max(lentos, key=lambda x: int(x["lento_minuto_ms"]))
            print(f"Paso más lento: {peor['lento_minuto_ms']} ms en «{peor['lento_minuto_paso']}» ({peor['fecha']})")
        resc = [(x["fecha"], int(x["rescates_i2c"])) for x in ok if (x.get("rescates_i2c") or "").isdigit()]
        if resc:
            subidas = sum(max(0, b[1] - a[1]) for a, b in zip(resc, resc[1:]))
            print(f"Rescates del bus I2C (trabas salvadas sin reiniciar): {subidas} en el período · {resc[-1][1]} desde que encendió")
        ms = sorted(int(x["ms"]) for x in ok if x["ms"].isdigit())
        if ms:
            p90 = ms[math.ceil(len(ms) * 0.9) - 1]   # el 90 % de las respuestas tardó esto o menos
            print(f"Tiempo de respuesta web: mediana {ms[len(ms) // 2]} ms · p90 {p90} ms · máximo {ms[-1]} ms")
        fps = sorted(float(x["fps"]) for x in ok if x.get("fps"))
        if fps:
            print(f"Cuadros por segundo de los ojos: mediana {fps[len(fps) // 2]:.1f} fps · mínimo {fps[0]:.1f} fps")
    else:
        print("(aún no hay datos del vigía)")
    print()
    print("-- Eventos --")
    if os.path.exists(EVENTOS_LOG):
        with open(EVENTOS_LOG) as f:
            ev = [l.rstrip() for l in f if l[:19] >= desde]
        print("\n".join(ev[-40:]) if ev else "(ninguno)")
    else:
        print("(ninguno)")
    print()
    print("-- Historial guardado en Robotito (últimos 20 reinicios) --")
    try:
        hist = pedir("/historial", timeout=8)
    except urllib.error.HTTPError as e:
        print("(Robotito tiene un programa anterior a la 2.3.3: súbele la versión nueva)" if e.code == 404 else f"(error {e.code})")
        return
    except Exception as e:
        print(f"(no pude leerlo: {e})")
        return
    if not isinstance(hist, list) or not hist:
        print("(vacío, o Robotito tiene un programa anterior a la 2.3.3)")
        return
    for h in hist:
        if not h.get("datos"):
            print(f"  ?                 {h['causa']:<16} (sin datos: se cortó la luz o fue el primer arranque)")
            continue
        cuando = time.strftime("%d-%m %H:%M", time.localtime(h["hora"])) if h.get("hora") else "¿hora?"
        linea = f"  {cuando:<11} {h['causa']:<16} encendido {h['encendido_s'] // 60:>5} min · v{h['version']}"
        if h["causa"] in ("watchdog", "error grave"):
            linea += f"\n      trabado en «{h['paso']}»"
            if h.get("ruta"):
                linea += f" (última dirección {h['ruta']})"
            fn = funcion_en(elf_para(h["version"]), h.get("pc"))
            if fn:
                linea += f"\n      función: {fn}"
            elif h.get("alerta") == 0:
                linea += "\n      (la alerta de 8 s no alcanzó a anotar la función)"
        linea += f"\n      memoria mínima {h['memoria_min']} B · WiFi {h['rssi']} dBm · paso más lento {h['lento_ms']} ms en «{h['lento_paso']}»"
        print(linea)
    # ¿Los cuelgues tienen que ver con el WiFi?
    cuelgues = [h for h in hist if h.get("datos") and h["causa"] in ("watchdog", "error grave")]
    con_senal = [h for h in cuelgues if h.get("rssi")]
    if con_senal:
        malos = [h for h in con_senal if h["rssi"] < -72]
        print(f"\nDe {len(con_senal)} cuelgues con dato de señal, {len(malos)} pasaron con WiFi mala (peor que -72 dBm)."
              + (" El WiFi podría estar influyendo." if len(malos) * 2 > len(con_senal) else
                 " La señal no parece ser la causa."))


def comando_chiste(solo_ver):
    historial = leer_historial()
    for _ in range(5 if solo_ver else 1):
        try:
            c = pedir_chiste(historial)
        except Exception as e:
            sys.exit(f"No pude hablar con Ollama en {OLLAMA} ({e}). Abre la app Ollama.")
        if not c:
            print("(el modelo no dio uno que sirva)")
            continue
        print(f"{c[0]}  →  {c[1]}")
        if solo_ver:
            historial = historial + [f"{c[0]} -> {c[1]}"]
            continue
        try:
            print("Robotito lo está mostrando." if mandar_chiste(*c) else
                  "Robotito está ocupado (una alerta u otro chiste, o es de noche).")
        except SinLlave:
            sys.exit("Robotito no reconoce este Mac. Ejecuta: python3 robotito-notificaciones.py emparejar")
        guardar_historial(historial + [f"{c[0]} -> {c[1]}"])


def llave_vision():
    """Pide a Robotito la llave que solo sirve para la visión del Mac (#4) y la guarda en
    config.json como token_vision: así sus paquetes UDP no llevan la llave principal."""
    try:
        llave = pedir("/vision/token").get("token")
    except SinLlave:
        sys.exit("Robotito no reconoce este Mac. Ejecuta: python3 robotito-notificaciones.py emparejar")
    except urllib.error.HTTPError as e:
        sys.exit(f"Robotito no dio la llave de visión ({_error_de(e)}): actualiza su programa")
    except OSError as e:
        sys.exit(f"No encuentro a Robotito: {e}")
    if not isinstance(llave, str) or len(llave) != 32:
        sys.exit("Robotito no dio la llave de visión: actualiza su programa")
    c = leer_config()
    c["token_vision"] = llave
    guardar_config(c)


def main():
    if sys.argv[1:2] == ["emparejar"]:
        emparejar(sys.argv[2] if len(sys.argv) > 2 else None)
        return
    if sys.argv[1:] == ["chiste", "ver"]:
        comando_chiste(solo_ver=True)
        return
    if sys.argv[1:2] == ["salud"]:
        comando_salud(float(sys.argv[2]) if len(sys.argv) > 2 else 24)
        return
    if not LLAVE and sys.argv[1:] != ["apps"]:
        sys.exit("Este Mac aún no está emparejado con Robotito. Ejecuta:\n"
                 "  python3 robotito-notificaciones.py emparejar")
    if sys.argv[1:] == ["llave-vision"]:
        llave_vision()
        return
    if sys.argv[1:] == ["chiste"]:   # no lee notificaciones: sin Acceso total al disco igual anda (#9)
        comando_chiste(solo_ver=False)
        return
    if not os.path.exists(BD):
        sys.exit("No encontré la base de notificaciones de macOS.")
    try:
        bd = conectar()
        vistos = vistos_nuevos()
        _, ultimo = leer_nuevas(bd, None, vistos)   # las que ya estaban no avisan
    except sqlite3.Error as e:
        sys.exit(sin_acceso(e))

    if sys.argv[1:] == ["apps"]:
        for app, n in bd.execute("select a.identifier, count(*) from record r join app a "
                                 "using(app_id) group by 1 order by 2 desc"):
            tipo = TIPOS.get(app.lower(), "campana")
            print(f"{n:5}  {app}  → {tipo}" + (f" ({nombre_app(app)})" if tipo == "campana" else ""))
        return
    if sys.argv[1:] == ["prueba"]:
        b = "com.todesktop.230313mzl4w4u92"
        tipo, texto, app, ic = clasificar(b, "Done • Project UX/UI and logic changes", "", "")
        avisar(tipo, texto, app, icono_app(ic))
        return

    print(f"Escuchando notificaciones (cada {CADA}s). Robotito: {ROBOTITO} (o {ROBOTITO_IP}). Ctrl+C para salir.")
    hora_enviada = 0
    fallos_bd = 0
    chistes = Chistes() if CHISTES else None
    threading.Thread(target=Vigia().correr, daemon=True).start()
    while True:
        time.sleep(CADA)
        if chistes:
            chistes.revisar()
        if time.time() - hora_enviada > 3600:  # cada hora: así sigue bien si cambias de zona u horario de verano
            enviar_hora()
            hora_enviada = time.time()
        try:
            with conectar() as bd:   # conexión nueva cada vez: así ve lo último que escribió macOS
                filas, ultimo = leer_nuevas(bd, ultimo, vistos)
        except sqlite3.Error as e:
            fallos_bd += 1
            if fallos_bd == 1:
                print(hora(), f"✗ No puedo leer la base de notificaciones ({e}); sigo intentando")
            if fallos_bd >= FALLOS_BD_MAX:
                sys.exit(sin_acceso(e))
            continue
        fallos_bd = 0
        nuevo = None
        for bundle, datos in filas:
            bundle = bundle or ""
            app = bundle.lower()
            if app in IGNORAR or app.startswith(IGNORAR_PREFIJOS):
                continue
            try:
                aviso = clasificar(bundle, *leer(datos))
            except Exception as e:   # una notificación rara no debe botar el programa
                print(hora(), f"(no pude leer una notificación de {bundle}: {e!r})")
                continue
            if aviso:
                nuevo = aviso
        if nuevo and en_silencio():
            print(hora(), "(silencio nocturno) se omite:", nuevo[0])
        elif nuevo:  # si llegaron varias juntas, se muestra solo la última
            mensajero.avisar(*nuevo)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\nListo.")
