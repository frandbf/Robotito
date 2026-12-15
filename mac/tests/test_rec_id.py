"""macOS guarda las notificaciones en `record (rec_id INTEGER PRIMARY KEY, ...)`, sin AUTOINCREMENT:
si se borra la más reciente, la siguiente reusa su rec_id. El servicio no debe perderla (#9)."""
import plistlib
import sqlite3

import pytest

ESQUEMA = """
create table app (app_id INTEGER PRIMARY KEY, identifier VARCHAR);
create table record (rec_id INTEGER PRIMARY KEY, app_id INTEGER, uuid BLOB, data BLOB,
  request_date REAL, request_last_date REAL, delivered_date REAL, presented Bool, style INTEGER,
  snooze_fire_date REAL);
insert into app values (1, 'com.tinyspeck.slackmacgap');
"""


class Corte(Exception):
    pass


def notificacion(bd, uuid, titulo):
    datos = plistlib.dumps({"req": {"titl": titulo, "body": "hola"}}, fmt=plistlib.FMT_BINARY)
    bd.execute("insert into record (app_id, uuid, data) values (1, ?, ?)", (uuid, datos))
    bd.commit()


def borrar(bd, uuid):
    bd.execute("delete from record where uuid = ?", (uuid,))
    bd.commit()


@pytest.fixture
def servicio(cargar, tmp_path, monkeypatch):
    notif = cargar({"token": "llave-de-prueba", "ip": "192.0.2.1"})
    ruta = tmp_path / "db"
    bd = sqlite3.connect(ruta)
    bd.executescript(ESQUEMA)
    monkeypatch.setattr(notif, "BD", str(ruta))
    monkeypatch.setattr(notif, "CHISTES", False)
    monkeypatch.setattr(notif, "enviar_hora", lambda: None)
    monkeypatch.setattr(notif, "en_silencio", lambda: False)
    monkeypatch.setattr(notif, "icono_app", lambda b: None)
    monkeypatch.setattr(notif.threading, "Thread", lambda **k: type("T", (), {"start": lambda s: None})())
    monkeypatch.setattr(notif.sys, "argv", ["robotito-notificaciones.py"])
    avisos = []
    monkeypatch.setattr(notif.mensajero, "avisar", lambda tipo, texto, app="", icono=None: avisos.append(texto))

    def correr(pasos):
        """pasos: una función por vuelta del ciclo, que cambia la base antes de esa lectura."""
        pendientes = list(pasos)

        def dormir(s):
            if not pendientes:
                raise Corte
            pendientes.pop(0)(bd)

        monkeypatch.setattr(notif.time, "sleep", dormir)
        with pytest.raises(Corte):
            notif.main()
        return avisos

    return correr


def test_una_notificacion_que_reusa_el_rec_id_no_se_pierde(servicio):
    avisos = servicio([
        lambda bd: notificacion(bd, b"a", "Ana"),
        lambda bd: borrar(bd, b"a"),               # la cerraste
        lambda bd: notificacion(bd, b"b", "Beto"),  # SQLite le da el mismo rec_id que tenía la de Ana
    ])
    assert len(avisos) == 2 and "Beto" in avisos[1]


def test_sqlite_de_verdad_reusa_el_rec_id(tmp_path):
    bd = sqlite3.connect(tmp_path / "x")
    bd.executescript(ESQUEMA)
    notificacion(bd, b"a", "Ana")
    borrar(bd, b"a")
    notificacion(bd, b"b", "Beto")
    assert bd.execute("select rec_id from record").fetchall() == [(1,)]


def test_la_misma_notificacion_no_avisa_dos_veces(servicio):
    avisos = servicio([
        lambda bd: notificacion(bd, b"a", "Ana"),
        lambda bd: None,
        lambda bd: notificacion(bd, b"b", "Beto"),
        lambda bd: None,
    ])
    assert len(avisos) == 2


def test_las_que_ya_estaban_al_arrancar_no_avisan(servicio, tmp_path):
    bd = sqlite3.connect(tmp_path / "db")
    notificacion(bd, b"vieja", "Vieja")
    avisos = servicio([lambda bd: None, lambda bd: notificacion(bd, b"n", "Nueva")])
    assert len(avisos) == 1 and "Nueva" in avisos[0]


def test_tras_borrar_todas_la_siguiente_avisa(servicio):
    def muchas(bd):
        for i in range(60):
            notificacion(bd, b"m%d" % i, "Vieja %d" % i)

    def borrar_todas_y_llega_una(bd):
        bd.execute("delete from record")
        notificacion(bd, b"nueva", "Nueva")   # rec_id 1 otra vez

    avisos = servicio([muchas, borrar_todas_y_llega_una])
    assert avisos[-1].count("Nueva") == 1 and len(avisos) == 2   # una por vuelta: la última de las 60, y la nueva


def test_no_recuerda_uuids_sin_limite(notif):
    import sqlite3 as s
    bd = s.connect(":memory:")
    bd.executescript(ESQUEMA)
    for i in range(500):
        notificacion(bd, b"u%d" % i, "N")
    vistos = notif.vistos_nuevos()
    nuevas, ultimo = notif.leer_nuevas(bd, 0, vistos)
    assert ultimo == 500 and len(nuevas) == 500
    assert len(vistos) == 200 and b"u499" in vistos and b"u0" not in vistos   # olvida las más viejas


def test_al_arrancar_parte_del_tope(notif):
    import sqlite3 as s
    bd = s.connect(":memory:")
    bd.executescript(ESQUEMA)
    for i in range(80):
        notificacion(bd, b"u%d" % i, "N")
    vistos = notif.vistos_nuevos()
    nuevas, ultimo = notif.leer_nuevas(bd, None, vistos)
    assert ultimo == 80 and len(nuevas) == 50   # desde 50 antes del tope: rec_id 31 a 80
