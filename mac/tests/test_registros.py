"""Lo que el servicio deja en ~/Library/Logs: sin el texto de las notificaciones (remitentes y
títulos), y la salud de Robotito sin crecer para siempre (#9)."""
import time


def test_el_registro_de_un_aviso_no_guarda_el_texto(notif, monkeypatch, capsys):
    monkeypatch.setattr(notif, "pedir", lambda ruta, datos=None, **k: {})
    notif.avisar("email", "Juan Pérez: Sueldos de diciembre", "Mail")
    salida = capsys.readouterr().out
    assert "→ email" in salida and "Mail" in salida
    assert "Juan" not in salida and "Sueldos" not in salida


def test_la_salud_guarda_solo_los_ultimos_30_dias(notif, monkeypatch, tmp_path):
    (tmp_path / "Library" / "Logs").mkdir(parents=True)   # ahí anota también los eventos
    csv = tmp_path / "salud.csv"
    monkeypatch.setattr(notif, "SALUD_CSV", str(csv))
    monkeypatch.setattr(notif, "mac_con_red", lambda: True)
    monkeypatch.setattr(notif, "pedir", lambda ruta, **k: {"version": "2.10.0", "encendido_s": 100})
    vieja = time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(time.time() - 31 * 86400))
    reciente = time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(time.time() - 29 * 86400))
    vacia = "," * (len(notif.COLUMNAS) - 1)
    csv.write_text(",".join(notif.COLUMNAS) + "\n" + vieja + vacia + "\n" + reciente + vacia + "\n")
    notif.Vigia().revisar()
    lineas = csv.read_text().splitlines()
    assert lineas[0] == ",".join(notif.COLUMNAS)
    assert not any(l.startswith(vieja) for l in lineas)
    assert any(l.startswith(reciente) for l in lineas)
    assert len(lineas) == 3   # encabezado, la reciente y la nueva


def test_el_registro_dice_el_tipo_la_app_y_si_lleva_icono(notif, monkeypatch, capsys):
    monkeypatch.setattr(notif, "pedir", lambda ruta, datos=None, **k: {})
    monkeypatch.setattr(notif, "hora", lambda: "12:00:00")
    notif.avisar("email", "x", "Mail")
    notif.avisar("slack", "x")
    notif.avisar("mensaje", "x", "Mensajes", icono=b"png")
    assert capsys.readouterr().out.splitlines() == [
        "12:00:00 → email (Mail) ", "12:00:00 → slack ", "12:00:00 → mensaje (Mensajes) (con ícono)"]


T = 1_765_800_000.0   # una hora fija, en segundos enteros
FMT = "%Y-%m-%d %H:%M:%S"


def fila(notif, segundos):
    return time.strftime(FMT, time.localtime(segundos)) + "," * (len(notif.COLUMNAS) - 1) + "\n"


def test_podar_deja_el_borde_y_saca_lo_anterior(notif, monkeypatch, tmp_path):
    csv = tmp_path / "salud.csv"
    monkeypatch.setattr(notif, "SALUD_CSV", str(csv))
    limite = T - 30 * 86400
    encabezado = ",".join(notif.COLUMNAS) + "\n"
    reciente, borde, antes = fila(notif, T - 60), fila(notif, limite), fila(notif, limite - 10)
    csv.write_text(encabezado + reciente + antes + "basura\n" + borde)
    notif.podar_salud(T)
    assert csv.read_text() == encabezado + reciente + borde
    assert not (tmp_path / "salud.csv.tmp").exists()


def test_podar_sin_csv_no_crea_nada(notif, monkeypatch, tmp_path):
    monkeypatch.setattr(notif, "SALUD_CSV", str(tmp_path / "salud.csv"))
    notif.podar_salud(T)
    assert not (tmp_path / "salud.csv").exists()


def test_el_vigia_poda_al_arrancar_y_despues_una_vez_al_dia(notif, monkeypatch, tmp_path):
    (tmp_path / "Library" / "Logs").mkdir(parents=True)
    monkeypatch.setattr(notif, "SALUD_CSV", str(tmp_path / "salud.csv"))
    monkeypatch.setattr(notif, "mac_con_red", lambda: True)
    monkeypatch.setattr(notif, "pedir", lambda ruta, **k: {"version": "2.10.0", "encendido_s": 100})
    podas = []
    monkeypatch.setattr(notif, "podar_salud", lambda ahora: podas.append(ahora))
    reloj = [T]
    monkeypatch.setattr(notif.time, "time", lambda: reloj[0])
    v = notif.Vigia()
    for s in (0, 30, 86399, 86400, 86430):
        reloj[0] = T + s
        v.revisar()
    assert podas == [T, T + 86400]
