"""Si la base de notificaciones deja de poder leerse (por ejemplo, se revocó el Acceso total al
disco), el servicio lo anota y sale para que launchd lo reinicie, en vez de seguir vivo y mudo (#9)."""
import sqlite3

import pytest


MENSAJE = ("macOS no me deja leer las notificaciones (authorization denied).\n"
           "Abre Ajustes del Sistema → Privacidad y seguridad → Acceso total al disco,\n"
           "activa la app desde donde lo ejecutas (Terminal o 'Robotito Avisos').")
ANOTA = "✗ No puedo leer la base de notificaciones (authorization denied); sigo intentando\n"


class Corte(Exception):
    """La prueba corta aquí el ciclo principal si el servicio no salió solo."""


def correr_servicio(cargar, tmp_path, monkeypatch, lecturas):
    """lecturas: una por vuelta del ciclo, True si esa lectura de la base funciona. La primera
    conexión (la del arranque) siempre funciona. Al acabarse las lecturas, corta con Corte."""
    notif = cargar({"token": "llave-de-prueba", "ip": "192.0.2.1"})
    bd = tmp_path / "db"
    bd.write_bytes(b"")
    monkeypatch.setattr(notif, "BD", str(bd))
    monkeypatch.setattr(notif, "CHISTES", False)
    monkeypatch.setattr(notif, "enviar_hora", lambda: None)
    monkeypatch.setattr(notif.threading, "Thread", lambda **k: type("T", (), {"start": lambda s: None})())
    monkeypatch.setattr(notif.sys, "argv", ["robotito-notificaciones.py"])

    def base():
        c = sqlite3.connect(":memory:")
        c.executescript("create table record(rec_id INTEGER PRIMARY KEY, app_id, uuid, data); create table app(app_id, identifier);")
        return c

    pendientes = [True] + list(lecturas)

    def conectar():
        if pendientes.pop(0):
            return base()
        raise sqlite3.OperationalError("authorization denied")

    monkeypatch.setattr(notif, "conectar", conectar)

    def dormir(s):
        if len(pendientes) == 0:
            raise Corte

    monkeypatch.setattr(notif.time, "sleep", dormir)
    return notif


def test_sin_acceso_a_la_base_lo_anota_y_sale_al_minuto(cargar, tmp_path, monkeypatch, capsys):
    notif = correr_servicio(cargar, tmp_path, monkeypatch, [False] * 30)  # 30 vueltas de 2 s
    with pytest.raises(SystemExit) as fin:
        notif.main()
    assert fin.value.code == MENSAJE
    assert capsys.readouterr().out.count(ANOTA) == 1


def test_antes_del_minuto_sigue_intentando(cargar, tmp_path, monkeypatch, capsys):
    notif = correr_servicio(cargar, tmp_path, monkeypatch, [False] * 29)
    with pytest.raises(Corte):
        notif.main()
    assert capsys.readouterr().out.count(ANOTA) == 1


def test_un_fallo_se_anota_al_tiro(cargar, tmp_path, monkeypatch, capsys):
    notif = correr_servicio(cargar, tmp_path, monkeypatch, [False])
    with pytest.raises(Corte):
        notif.main()
    assert ANOTA in capsys.readouterr().out


def test_fallos_sueltos_no_lo_botan(cargar, tmp_path, monkeypatch, capsys):
    notif = correr_servicio(cargar, tmp_path, monkeypatch, [False] * 29 + [True] + [False] * 29)
    with pytest.raises(Corte):
        notif.main()
    assert capsys.readouterr().out.count(ANOTA) == 2  # dos rachas
