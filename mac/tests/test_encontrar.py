"""Encontrar a Robotito cuando le cambia la IP (#2), con servidores HTTP de prueba en 127.0.0.1."""
import http.server
import json
import os
import socket
import stat
import subprocess
import threading
import time

import pytest

LLAVE = "llave-de-prueba"


def puerto_libre():
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


class Servidor:
    """Un aparato en 127.0.0.1:puerto. robotito=True responde como Robotito; si no, como una
    impresora (404 a todo). Anota las llaves que le mandan."""

    def __init__(self, puerto, robotito, demora=0):
        self.llaves = []
        self.rutas = []
        servidor = self

        class Atender(http.server.BaseHTTPRequestHandler):
            def do_GET(self):
                servidor.llaves.append(self.headers.get("X-Robotito-Token"))
                servidor.rutas.append(self.path)
                if not robotito:
                    self.responder(404, b"<html>Impresora</html>", "text/html")
                elif self.path == "/hola":
                    self.responder(200, b'{"robotito":true,"version":"2.10.0","nombre":"robotito"}')
                elif self.headers.get("X-Robotito-Token") != LLAVE:
                    self.responder(401, b'{"error":"emparejar"}')
                else:
                    time.sleep(demora)
                    self.responder(200, b'{"ok":true}')

            do_POST = do_GET

            def responder(self, codigo, cuerpo, tipo="application/json"):
                self.send_response(codigo)
                self.send_header("Content-Type", tipo)
                self.send_header("Content-Length", str(len(cuerpo)))
                self.end_headers()
                self.wfile.write(cuerpo)

            def log_message(self, *args):
                pass

        self.http = http.server.ThreadingHTTPServer(("127.0.0.1", puerto), Atender)
        threading.Thread(target=self.http.serve_forever, daemon=True).start()

    def apagar(self):
        self.http.shutdown()
        self.http.server_close()


@pytest.fixture
def aparatos():
    encendidos = []

    def encender(puerto, robotito=True, demora=0):
        s = Servidor(puerto, robotito, demora)
        encendidos.append(s)
        return s

    yield encender
    for s in encendidos:
        s.apagar()


def test_si_la_ip_vieja_ahora_es_otro_aparato_encuentra_a_robotito_por_su_nombre(cargar, aparatos):
    a, b = puerto_libre(), puerto_libre()
    robot = aparatos(a)
    m = cargar({"host": f"localhost:{b}", "ip": f"127.0.0.1:{a}", "token": LLAVE})
    assert m.pedir("/estado") == {"ok": True}  # el nombre no responde: llega por la IP guardada

    robot.apagar()               # en la noche, el router le da otra IP a Robotito...
    impresora = aparatos(a, robotito=False)  # ...y la vieja, a una impresora
    m.reloj = lambda: 10**9  # y pasa un rato sin avisos
    aparatos(b)
    assert m.pedir("/estado") == {"ok": True}
    assert LLAVE not in impresora.llaves


def test_no_manda_la_llave_a_una_ip_guardada_que_no_es_robotito(cargar, aparatos):
    a = puerto_libre()
    impresora = aparatos(a, robotito=False)
    m = cargar({"host": "robotito-que-no-existe.invalid", "ip": f"127.0.0.1:{a}", "token": LLAVE})
    with pytest.raises(OSError, match=rf"^no responde en 127\.0\.0\.1:{a} ni robotito-que-no-existe\.invalid \(127\.0\.0\.1:{a} no es Robotito; robotito-que-no-existe"):
        m.pedir("/estado")
    assert LLAVE not in impresora.llaves


def test_si_robotito_no_reconoce_la_llave_pide_emparejar(cargar, aparatos):
    a = puerto_libre()
    aparatos(a)
    m = cargar({"host": "robotito-que-no-existe.invalid", "ip": f"127.0.0.1:{a}", "token": "otra"})
    with pytest.raises(m.SinLlave):
        m.pedir("/estado")


# ---- La mini app de inicio ---------------------------------------------------------------

MAC = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def comando_de_la_mini_app(tmp_path, entorno_extra=None):
    """Corre instalar-inicio.sh con HOME temporal y sin tocar launchd: devuelve el comando que
    osacompile metería en la mini app."""
    falsos = tmp_path / "falsos"
    falsos.mkdir()
    anotado = tmp_path / "osacompile.txt"
    programas = {
        "osacompile": f'printf "%s" "$4" > "{anotado}"; mkdir -p "$2/Contents"; touch "$2/Contents/Info.plist"',
        "launchctl": "true", "plutil": "true", "codesign": "true", "open": "true",
    }
    for nombre, cuerpo in programas.items():
        p = falsos / nombre
        p.write_text("#!/bin/bash\n" + cuerpo + "\n")
        p.chmod(p.stat().st_mode | stat.S_IEXEC)
    entorno = {"HOME": str(tmp_path), "PATH": f"{falsos}:/usr/bin:/bin"}
    entorno.update(entorno_extra or {})
    subprocess.run(["bash", os.path.join(MAC, "instalar-inicio.sh")], env=entorno, check=True,
                   capture_output=True)
    return anotado.read_text()


def test_la_mini_app_no_fija_un_nombre_para_robotito(tmp_path):
    comando = comando_de_la_mini_app(tmp_path)
    assert "robotito-notificaciones.py" in comando
    assert "ROBOTITO=" not in comando  # así manda el host guardado al emparejar


def test_la_mini_app_respeta_el_nombre_si_lo_das_al_instalar(tmp_path):
    comando = comando_de_la_mini_app(tmp_path, {"ROBOTITO": "192.168.1.50"})
    assert "ROBOTITO=192.168.1.50 " in comando


# ---- Lo que cuesta encontrarlo (#33) --------------------------------------------------------

def test_confirma_una_ip_una_sola_vez(cargar, aparatos):
    a = puerto_libre()
    robot = aparatos(a)
    m = cargar({"host": "robotito-que-no-existe.invalid", "ip": f"127.0.0.1:{a}", "token": LLAVE})
    for t in (1000, 1059, 1119):  # 59 s después sigue confirmada; 60 s sin respuesta, no
        m.reloj = lambda: t
        m.pedir("/estado")
    assert robot.rutas == ["/hola", "/estado", "/estado", "/hola", "/estado"]


def test_si_la_ip_deja_de_responder_la_vuelve_a_confirmar(cargar, aparatos):
    a, b = puerto_libre(), puerto_libre()
    robot = aparatos(a)
    m = cargar({"host": f"localhost:{b}", "ip": f"127.0.0.1:{a}", "token": LLAVE})
    m.pedir("/estado")
    robot.apagar()
    aparatos(b)
    m.pedir("/estado")  # por el nombre
    impresora = aparatos(a, robotito=False)
    m._ip_conocida = f"127.0.0.1:{a}"  # como si el nombre volviera a dar esa IP
    m.pedir("/estado")
    assert LLAVE not in impresora.llaves


def test_con_ip_guardada_prueba_la_ip_antes_que_el_nombre(cargar, aparatos):
    a, b = puerto_libre(), puerto_libre()
    por_ip, por_nombre = aparatos(a), aparatos(b)
    m = cargar({"host": f"localhost:{b}", "ip": f"127.0.0.1:{a}", "token": LLAVE})
    m.pedir("/estado")
    assert "/estado" in por_ip.rutas
    assert por_nombre.rutas == []


# ---- robotito-claude.py (hooks de Claude Code) ----------------------------------------------

def correr_hook_de_claude(tmp_path, monkeypatch, config, evento="listo"):
    import importlib.util
    import sys
    monkeypatch.setenv("HOME", str(tmp_path))
    ruta = tmp_path / "Library" / "Application Support" / "Robotito" / "config.json"
    ruta.parent.mkdir(parents=True, exist_ok=True)
    ruta.write_text(json.dumps(config))
    spec = importlib.util.spec_from_file_location("robotito_claude", os.path.join(MAC, "robotito-claude.py"))
    modulo = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(modulo)
    monkeypatch.setattr(sys, "argv", ["robotito-claude.py", evento])
    monkeypatch.setattr(modulo, "en_segundo_plano", lambda tarea: tarea())  # sin fork dentro de pytest
    modulo.main()


def test_el_hook_de_claude_encuentra_a_robotito_si_la_ip_vieja_es_otro_aparato(tmp_path, monkeypatch, aparatos):
    a, b = puerto_libre(), puerto_libre()
    impresora = aparatos(a, robotito=False)
    robot = aparatos(b)
    correr_hook_de_claude(tmp_path, monkeypatch, {"host": f"localhost:{b}", "ip": f"127.0.0.1:{a}", "token": LLAVE})
    assert LLAVE not in impresora.llaves
    assert LLAVE in robot.llaves


def test_el_hook_de_claude_sin_emparejar_no_molesta_a_robotito(tmp_path, monkeypatch, aparatos):
    a = puerto_libre()
    robot = aparatos(a)
    correr_hook_de_claude(tmp_path, monkeypatch, {"host": f"127.0.0.1:{a}"})
    assert robot.llaves == []


def test_el_hook_de_claude_no_espera_mas_de_2_s(tmp_path, monkeypatch, aparatos):
    a = puerto_libre()
    aparatos(a, demora=2.6)  # Robotito ocupado: tarda en responder
    inicio = time.monotonic()
    correr_hook_de_claude(tmp_path, monkeypatch, {"host": f"localhost:{a}", "token": LLAVE})
    assert time.monotonic() - inicio < 2.5


# ---- robotito-vigia.sh (insignias del Dock) -------------------------------------------------

def correr_vigia_prueba(tmp_path, config):
    """bash robotito-vigia.sh prueba, con HOME temporal y sleep falso (no espera los 12 s)."""
    ruta = tmp_path / "Library" / "Application Support" / "Robotito" / "config.json"
    ruta.parent.mkdir(parents=True, exist_ok=True)
    ruta.write_text(json.dumps(config))
    falsos = tmp_path / "falsos"
    falsos.mkdir(exist_ok=True)
    (falsos / "sleep").write_text("#!/bin/bash\ntrue\n")
    (falsos / "sleep").chmod(0o755)
    entorno = {"HOME": str(tmp_path), "PATH": f"{falsos}:/usr/bin:/bin"}
    return subprocess.run(["bash", os.path.join(MAC, "robotito-vigia.sh"), "prueba"], env=entorno,
                          capture_output=True, text=True, timeout=60)


def test_el_vigia_llega_por_la_ip_guardada_si_el_nombre_no_resuelve(tmp_path, aparatos):
    a = puerto_libre()
    robot = aparatos(a)
    correr_vigia_prueba(tmp_path, {"host": "robotito-que-no-existe.invalid", "ip": f"127.0.0.1:{a}", "token": LLAVE})
    assert [r.split("?")[0] for r in robot.rutas if r.startswith("/n/")] == ["/n/email", "/n/slack", "/n/mensaje"]
    assert "t=Juan+P%C3%A9rez" in robot.rutas[1]


def test_el_vigia_no_manda_la_llave_a_una_ip_que_no_es_robotito(tmp_path, aparatos):
    a, b = puerto_libre(), puerto_libre()
    impresora, robot = aparatos(a, robotito=False), aparatos(b)
    correr_vigia_prueba(tmp_path, {"host": f"localhost:{b}", "ip": f"127.0.0.1:{a}", "token": LLAVE})
    assert LLAVE not in impresora.llaves
    assert sorted(r.split("?")[0] for r in robot.rutas if r.startswith("/n/")) == ["/n/email", "/n/mensaje", "/n/slack"]


def test_el_vigia_sin_emparejar_no_arranca(tmp_path):
    salida = correr_vigia_prueba(tmp_path, {})
    assert salida.returncode == 1
    assert "emparejar" in salida.stdout


def test_quitar_deja_el_emparejamiento_y_lo_de_los_otros_servicios(tmp_path):
    comando_de_la_mini_app(tmp_path)   # instala
    soporte = tmp_path / "Library" / "Application Support" / "Robotito"
    (soporte / "config.json").write_text('{"token": "x"}')
    (soporte / "chistes.json").write_text("[]")
    (soporte / "robotito-claude.py").write_text("")
    (soporte / "Robotito Vision.app").mkdir()
    plist = tmp_path / "Library" / "LaunchAgents" / "cl.robotito.notificaciones.plist"
    assert plist.exists() and (soporte / "Robotito Avisos.app").exists()
    entorno = {"HOME": str(tmp_path), "PATH": f"{tmp_path / 'falsos'}:/usr/bin:/bin"}
    subprocess.run(["bash", os.path.join(MAC, "instalar-inicio.sh"), "quitar"], env=entorno,
                   check=True, capture_output=True)
    assert not plist.exists()
    assert not (soporte / "Robotito Avisos.app").exists()
    for queda in ("config.json", "chistes.json", "robotito-claude.py", "robotito-notificaciones.py",
                  "Robotito Vision.app"):
        assert (soporte / queda).exists(), queda


def test_el_hook_de_claude_vuelve_al_tiro_aunque_robotito_tarde(tmp_path, aparatos):
    """Como lo corre Claude Code: un proceso aparte, con su salida en un pipe. Vuelve en menos de
    1 s aunque Robotito tarde 3 s (o el nombre .local tarde 5 s en resolverse), y la cara igual
    llega (#9)."""
    a = puerto_libre()
    robot = aparatos(a, demora=3)
    ruta = tmp_path / "Library" / "Application Support" / "Robotito" / "config.json"
    ruta.parent.mkdir(parents=True, exist_ok=True)
    ruta.write_text(json.dumps({"ip": f"127.0.0.1:{a}", "token": LLAVE}))
    inicio = time.monotonic()
    subprocess.run(["python3", os.path.join(MAC, "robotito-claude.py"), "listo"],
                   env={"HOME": str(tmp_path), "PATH": "/usr/bin:/bin"}, capture_output=True, timeout=30)
    assert time.monotonic() - inicio < 1.0
    for _ in range(100):
        if any(r.startswith("/reaccion?e=feliz") for r in robot.rutas):
            break
        time.sleep(0.1)
    assert LLAVE in robot.llaves
