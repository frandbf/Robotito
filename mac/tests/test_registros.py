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


# ---- A7: los fps en el CSV del vigía y el p90 en `salud` ------------------------------------

COLUMNAS_2_10 = ["fecha", "responde", "ms", "mac_con_red", "version", "encendido_s", "memoria_libre",
                 "memoria_min", "rssi", "lento_minuto_ms", "lento_minuto_paso", "reinicios_cuelgue",
                 "ultimo_reinicio", "expresion", "rescates_i2c"]


def vigia_con(notif, monkeypatch, tmp_path, estado):
    (tmp_path / "Library" / "Logs").mkdir(parents=True, exist_ok=True)
    csv = tmp_path / "salud.csv"
    monkeypatch.setattr(notif, "SALUD_CSV", str(csv))
    monkeypatch.setattr(notif, "mac_con_red", lambda: True)
    monkeypatch.setattr(notif, "pedir", lambda ruta, **k: estado)
    return csv


def leer_csv(csv):
    import csv as modulo
    with open(csv) as f:
        return list(modulo.DictReader(f))


def test_el_vigia_anota_los_fps_de_los_ojos(notif, monkeypatch, tmp_path):
    csv = vigia_con(notif, monkeypatch, tmp_path, {"version": "2.10.0", "encendido_s": 100, "fps": 11.3})
    notif.Vigia().revisar()
    assert leer_csv(csv)[-1].get("fps") == "11.3"


def test_un_csv_de_antes_sigue_y_gana_la_columna_de_fps(notif, monkeypatch, tmp_path):
    csv = vigia_con(notif, monkeypatch, tmp_path, {"version": "2.10.0", "encendido_s": 100, "fps": 9.5})
    reciente = time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(time.time() - 3600))
    csv.write_text(",".join(COLUMNAS_2_10) + "\n" + reciente + ",1,150" + "," * (len(COLUMNAS_2_10) - 3) + "\n")
    notif.Vigia().revisar()
    filas = leer_csv(csv)
    assert [f["fecha"] for f in filas][0] == reciente and filas[0]["ms"] == "150"
    assert filas[-1].get("fps") == "9.5"


def test_salud_muestra_el_p90_del_tiempo_de_respuesta_y_los_fps(notif, monkeypatch, tmp_path, capsys):
    """20 respuestas: el p90 es la 18.ª (190 ms), no la 17.ª ni la 19.ª. Una fila sin fps (de un
    CSV de antes) no cuenta para los fps."""
    csv = vigia_con(notif, monkeypatch, tmp_path, [])
    monkeypatch.setattr(notif, "EVENTOS_LOG", str(tmp_path / "eventos.log"))
    ahora = time.strftime("%Y-%m-%d %H:%M:%S")
    cols = notif.COLUMNAS
    filas = []
    for i, ms in enumerate([100, 105, 110, 115, 120, 125, 130, 135, 140, 145,
                            150, 155, 160, 170, 175, 180, 185, 190, 300, 900]):
        f = dict.fromkeys(cols, "")
        f.update(fecha=ahora, responde="1", ms=str(ms), mac_con_red="1", fps=("" if i == 0 else f"{8 + i * 0.5:.1f}"))
        filas.append(",".join(f[c] for c in cols))
    csv.write_text(",".join(cols) + "\n" + "\n".join(filas) + "\n")
    notif.comando_salud(24)
    salida = capsys.readouterr().out
    assert "Tiempo de respuesta web: mediana 150 ms · p90 190 ms · máximo 900 ms\n" in salida
    assert "Cuadros por segundo de los ojos: mediana 13.0 fps · mínimo 8.5 fps\n" in salida


def test_un_csv_con_otro_encabezado_no_se_toca(notif, monkeypatch, tmp_path):
    csv = tmp_path / "salud.csv"
    monkeypatch.setattr(notif, "SALUD_CSV", str(csv))
    reciente = time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(time.time() - 3600))
    csv.write_text("fecha,otra,cosa\n" + reciente + ",1,2\n")
    notif.podar_salud(time.time())
    assert csv.read_text().splitlines()[0] == "fecha,otra,cosa"
