"""Los tipos de aviso que manda el Mac existen en Robotito (NOMBRES_AVISO de robotito/Ojos.h):
el nombre se escribe una vez allá y aquí solo se comprueba (S4)."""
import os
import re

OJOS = os.path.join(os.path.dirname(__file__), "..", "..", "robotito", "Ojos.h")


def avisos_de_robotito():
    with open(OJOS, encoding="utf-8") as f:
        m = re.search(r"NOMBRES_AVISO\[[A-Z_]+\] = \{(.*?)\};", f.read(), re.S)
    return set(re.findall(r'"(\w+)"', m.group(1)))


def test_cada_tipo_que_manda_el_mac_existe_en_robotito(cargar):
    notif = cargar({"token": "a" * 32, "ip": "127.0.0.1:1"})
    tipos = set(notif.TIPOS.values()) | {"campana"}
    assert tipos <= avisos_de_robotito(), tipos - avisos_de_robotito()
