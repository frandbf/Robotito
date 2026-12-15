"""Los avisos salen desde otro hilo (V3): el ciclo no espera a Robotito, y si llegan varios
mientras se manda uno, queda el último."""
import http.server
import json
import threading
import time

import pytest

from test_encontrar import puerto_libre

LLAVE = "a" * 32


@pytest.fixture
def robotito():
    """Un Robotito falso que tarda `demora` s en cada aviso; anota las rutas /n/ que recibe."""
    servidores = []

    def encender(demora=0.0):
        rutas = []

        class Atender(http.server.BaseHTTPRequestHandler):
            def do_GET(self):
                if self.path == "/hola":
                    cuerpo = {"robotito": True}
                else:
                    time.sleep(demora)
                    rutas.append(self.path.split("?")[0])
                    cuerpo = {"ok": True}
                b = json.dumps(cuerpo).encode()
                self.send_response(200)
                self.send_header("Content-Type", "application/json")
                self.send_header("Content-Length", str(len(b)))
                self.end_headers()
                self.wfile.write(b)

            def log_message(self, *args):
                pass

        puerto = puerto_libre()
        s = http.server.ThreadingHTTPServer(("127.0.0.1", puerto), Atender)
        threading.Thread(target=s.serve_forever, daemon=True).start()
        servidores.append(s)
        return f"127.0.0.1:{puerto}", rutas

    yield encender
    for s in servidores:
        s.shutdown()
        s.server_close()


def test_el_hilo_no_impide_terminar_el_programa(cargar, monkeypatch):
    """Daemon: con un aviso a medio mandar (Robotito colgado), Ctrl+C igual termina. Va primero
    y sin hilo real, para que un hilo que no es daemon no deje colgado a pytest al salir."""
    notif = cargar({"token": LLAVE, "ip": "127.0.0.1:1"})
    creados = []
    monkeypatch.setattr(notif.threading, "Thread",
                        lambda **k: creados.append(k) or type("T", (), {"start": lambda s: None})())
    notif.mensajero.avisar("email", "x", "", None)
    notif.mensajero.avisar("email", "y", "", None)
    assert [k["daemon"] for k in creados] == [True]


def esperar(cond, segundos=5):
    fin = time.monotonic() + segundos
    while time.monotonic() < fin and not cond():
        time.sleep(0.02)
    return cond()


def test_el_aviso_llega_sin_que_el_ciclo_espere(cargar, robotito):
    dir_, rutas = robotito(demora=1.0)
    notif = cargar({"token": LLAVE, "ip": dir_})
    t = time.monotonic()
    notif.mensajero.avisar("email", "hola", "", None)
    assert time.monotonic() - t < 0.2
    assert esperar(lambda: rutas == ["/n/email"])


def test_si_llegan_varios_mientras_manda_uno_queda_el_ultimo(cargar, robotito):
    dir_, rutas = robotito(demora=0.5)
    notif = cargar({"token": LLAVE, "ip": dir_})
    notif.mensajero.avisar("email", "1", "", None)
    assert esperar(lambda: notif.mensajero._pendiente is None)   # el primero ya salió
    for tipo in ("slack", "mensaje", "campana"):
        notif.mensajero.avisar(tipo, "x", "", None)
    assert esperar(lambda: len(rutas) == 2)
    time.sleep(0.7)
    assert rutas == ["/n/email", "/n/campana"]


def test_sin_avisos_no_crea_el_hilo_ni_tiene_nada_pendiente(cargar):
    notif = cargar({"token": LLAVE, "ip": "127.0.0.1:1"})
    assert notif.mensajero._hilo is None
    assert notif.mensajero._pendiente is None
