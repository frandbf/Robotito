"""El comando `chiste` (lo usa la visión para el chiste de ánimo) no necesita la base de
notificaciones: sin Acceso total al disco igual tiene que andar (#9)."""


def test_chiste_no_abre_la_base_de_notificaciones(cargar, tmp_path, monkeypatch):
    notif = cargar({"token": "llave-de-prueba", "ip": "192.0.2.1"})
    monkeypatch.setattr(notif, "BD", str(tmp_path / "no-existe.db"))
    monkeypatch.setattr(notif.sys, "argv", ["robotito-notificaciones.py", "chiste"])
    llamadas = []
    monkeypatch.setattr(notif, "comando_chiste", lambda solo_ver: llamadas.append(solo_ver))

    def sin_base():
        raise AssertionError("chiste no debe abrir la base")

    monkeypatch.setattr(notif, "conectar", sin_base)
    notif.main()
    assert llamadas == [False]


def test_chiste_sin_emparejar_avisa_que_hay_que_emparejar(cargar, monkeypatch):
    notif = cargar()
    monkeypatch.setattr(notif.sys, "argv", ["robotito-notificaciones.py", "chiste"])
    monkeypatch.setattr(notif, "comando_chiste", lambda solo_ver: None)
    try:
        notif.main()
    except SystemExit as e:
        assert "emparejar" in str(e.code)
    else:
        raise AssertionError("sin llave tenía que salir")
