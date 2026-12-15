"""`llave-vision` pide a Robotito la llave que solo sirve para la visión del Mac y la guarda en
config.json (#4), sin tocar lo demás."""
import http.server
import json
import threading

import pytest

from test_encontrar import puerto_libre

LLAVE = "a" * 32
LLAVE_VISION = "b" * 32


@pytest.fixture
def robotito():
    """robotito(vision) enciende un Robotito falso; vision es lo que responde /vision/token:
    (código, JSON). Devuelve la dirección y la lista de (ruta, llave) que recibió."""
    servidores = []

    def encender(vision):
        vistas = []

        class Atender(http.server.BaseHTTPRequestHandler):
            def do_GET(self):
                vistas.append((self.path, self.headers.get("X-Robotito-Token")))
                if self.path == "/hola":
                    self.responder(200, {"robotito": True})
                else:
                    self.responder(*vision)

            def responder(self, codigo, datos):
                cuerpo = json.dumps(datos).encode()
                self.send_response(codigo)
                self.send_header("Content-Type", "application/json")
                self.send_header("Content-Length", str(len(cuerpo)))
                self.end_headers()
                self.wfile.write(cuerpo)

            def log_message(self, *args):
                pass

        puerto = puerto_libre()
        s = http.server.ThreadingHTTPServer(("127.0.0.1", puerto), Atender)
        threading.Thread(target=s.serve_forever, daemon=True).start()
        servidores.append(s)
        return f"127.0.0.1:{puerto}", vistas

    yield encender
    for s in servidores:
        s.shutdown()
        s.server_close()


def test_guarda_la_llave_de_vision_sin_tocar_lo_demas(cargar, robotito):
    dir_, vistas = robotito((200, {"token": LLAVE_VISION}))
    notif = cargar({"token": LLAVE, "ip": dir_, "camara": {"clave": "x"}})
    notif.llave_vision()
    c = notif.leer_config()
    assert c["token_vision"] == LLAVE_VISION
    assert c["token"] == LLAVE and c["camara"] == {"clave": "x"} and c["ip"] == dir_
    assert ("/vision/token", LLAVE) in vistas   # la pide con la llave del emparejamiento


@pytest.mark.parametrize("codigo, datos, dice", [
    (200, {}, "Robotito no dio la llave de visión: actualiza su programa"),
    (200, {"token": "corta"}, "Robotito no dio la llave de visión: actualiza su programa"),
    (404, {"error": "No encontrado"}, "Robotito no dio la llave de visión (No encontrado): actualiza su programa"),
    (401, {"error": "emparejar"}, "Robotito no reconoce este Mac. Ejecuta: python3 robotito-notificaciones.py emparejar"),
])
def test_si_robotito_no_la_da_lo_dice_y_no_guarda_nada(cargar, robotito, codigo, datos, dice):
    dir_, _ = robotito((codigo, datos))
    notif = cargar({"token": LLAVE, "ip": dir_})
    with pytest.raises(SystemExit) as fin:
        notif.llave_vision()
    assert str(fin.value.code) == dice
    assert "token_vision" not in notif.leer_config()


def test_si_no_encuentra_a_robotito_lo_dice(cargar):
    notif = cargar({"token": LLAVE, "ip": f"127.0.0.1:{puerto_libre()}", "host": "127.0.0.1:1"})
    with pytest.raises(SystemExit) as fin:
        notif.llave_vision()
    assert str(fin.value.code).startswith("No encuentro a Robotito: no responde en ")


def test_el_comando_llave_vision_la_guarda(cargar, robotito, monkeypatch):
    dir_, _ = robotito((200, {"token": LLAVE_VISION}))
    notif = cargar({"token": LLAVE, "ip": dir_})
    monkeypatch.setattr(notif.sys, "argv", ["robotito-notificaciones.py", "llave-vision"])
    notif.main()
    assert notif.leer_config()["token_vision"] == LLAVE_VISION
