"""Encontrar a Robotito cuando le cambia la IP (#2), con servidores HTTP de prueba en 127.0.0.1."""
import http.server
import json
import os
import socket
import stat
import subprocess
import threading

import pytest

LLAVE = "llave-de-prueba"


def puerto_libre():
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


class Servidor:
    """Un aparato en 127.0.0.1:puerto. robotito=True responde como Robotito; si no, como una
    impresora (404 a todo). Anota las llaves que le mandan."""

    def __init__(self, puerto, robotito):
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

    def encender(puerto, robotito=True):
        s = Servidor(puerto, robotito)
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
