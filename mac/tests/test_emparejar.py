"""`emparejar` muestra lo que Robotito dice cuando no da un código nuevo (#6): esperar un
minuto entre códigos, o el bloqueo por códigos incorrectos."""
import http.server
import io
import urllib.error
import json
import threading

import pytest

from test_encontrar import puerto_libre


@pytest.fixture
def robotito_que_no_da_codigo():
    def encender(error):
        class Atender(http.server.BaseHTTPRequestHandler):
            def do_GET(self):
                if self.path == "/hola":
                    self.responder(200, {"robotito": True, "version": "2.10.0", "nombre": "robotito"})
                else:
                    self.responder(429, {"error": error})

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
        http_ = http.server.ThreadingHTTPServer(("127.0.0.1", puerto), Atender)
        threading.Thread(target=http_.serve_forever, daemon=True).start()
        servidores.append(http_)
        return f"127.0.0.1:{puerto}"

    servidores = []
    yield encender
    for s in servidores:
        s.shutdown()
        s.server_close()


def salida_de_emparejar(notif, destino):
    with pytest.raises(SystemExit) as fin:
        notif.emparejar(destino)
    return str(fin.value.code)


def test_si_hay_que_esperar_para_otro_codigo_lo_dice(cargar, robotito_que_no_da_codigo):
    notif = cargar()
    destino = robotito_que_no_da_codigo("Espera 40 s para pedir otro codigo")
    assert salida_de_emparejar(notif, destino) == "Robotito no da un código nuevo todavía: Espera 40 s para pedir otro codigo"


def test_si_el_emparejamiento_esta_bloqueado_lo_dice(cargar, robotito_que_no_da_codigo):
    notif = cargar()
    destino = robotito_que_no_da_codigo("Demasiados codigos incorrectos: espera 15 min")
    assert "Demasiados codigos incorrectos: espera 15 min" in salida_de_emparejar(notif, destino)


@pytest.mark.parametrize("cuerpo", [b"", b"<html>Error</html>", b'{"otra":1}', b'["error"]'])
def test_si_el_error_no_trae_texto_muestra_el_codigo_http(cargar, cuerpo):
    notif = cargar()
    e = urllib.error.HTTPError("http://robotito/", 429, "Too Many Requests", {}, io.BytesIO(cuerpo))
    assert notif._error_de(e) == "HTTP 429"
