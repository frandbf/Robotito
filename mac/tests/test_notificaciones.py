"""robotito-notificaciones.py: config, texto para la pantalla y qué aviso corresponde a cada app."""
import os
import stat


# ---- config.json ---------------------------------------------------------------------

def test_sin_config_usa_los_valores_por_defecto(notif):
    assert notif.ROBOTITO == "robotito.local"
    assert notif.ROBOTITO_IP == ""
    assert notif.LLAVE == ""


def test_lee_host_ip_y_llave_del_config(cargar):
    m = cargar({"host": "robotito-4f2a.local", "ip": "192.168.1.50", "token": "abc"})
    assert (m.ROBOTITO, m.ROBOTITO_IP, m.LLAVE) == ("robotito-4f2a.local", "192.168.1.50", "abc")


def test_las_variables_de_entorno_mandan_sobre_el_config(cargar, monkeypatch):
    monkeypatch.setenv("ROBOTITO", "otro.local")
    monkeypatch.setenv("ROBOTITO_IP", "192.168.1.9")
    m = cargar({"host": "robotito-4f2a.local", "ip": "192.168.1.50"})
    assert (m.ROBOTITO, m.ROBOTITO_IP) == ("otro.local", "192.168.1.9")


def test_config_corrupto_es_como_no_tenerlo(cargar, tmp_path):
    ruta = tmp_path / "Library" / "Application Support" / "Robotito" / "config.json"
    ruta.parent.mkdir(parents=True)
    ruta.write_text("{no es json")
    assert cargar().leer_config() == {}


def test_guardar_config_solo_para_tu_usuario(notif):
    notif.guardar_config({"token": "secreto"})
    assert notif.leer_config() == {"token": "secreto"}
    assert stat.S_IMODE(os.stat(notif.CONFIG).st_mode) == 0o600
    assert not os.path.exists(notif.CONFIG + ".tmp")


# ---- Texto para la pantalla ------------------------------------------------------------

def test_limpiar_cambia_simbolos_y_quita_emojis(notif):
    assert notif.limpiar("Hola • mundo…") == "Hola - mundo..."
    assert notif.limpiar("Listo ✅ 🎉") == "Listo"
    assert notif.limpiar("“Comillas” ‘simples’") == "\"Comillas\" 'simples'"


def test_limpiar_conserva_las_letras_de_la_fuente(notif):
    assert notif.limpiar("¿Mañana? ¡Sí! 20°") == "¿Mañana? ¡Sí! 20°"
    assert notif.limpiar("Façade déjà") == "Facade déja"  # é está en la fuente; ç y à no


def test_limpiar_acepta_listas_none_y_numeros(notif):
    assert notif.limpiar(["Hola", None, "mundo"]) == "Hola mundo"
    assert notif.limpiar(None) == ""
    assert notif.limpiar(42) == "42"
    assert notif.limpiar("  muchos   espacios\n") == "muchos espacios"


def test_recortar_corta_en_una_palabra(notif):
    assert notif.recortar("corto", 10) == "corto"
    assert notif.recortar("uno dos tres cuatro", 12) == "uno dos.."
    assert notif.recortar("Palabraenorme sin espacios", 10) == "Palabrae.."
    assert notif.recortar("hola: mundo largo", 9) == "hola.."


# ---- Qué aviso corresponde a cada notificación ---------------------------------------------

def test_email_usa_el_titulo(notif):
    assert notif.clasificar("com.apple.mail", "Ana Pérez", "Reunión", "texto") == \
        ("email", "Ana Pérez", "", None)


def test_slack_prefiere_el_subtitulo_salvo_canales_internos(notif):
    assert notif.clasificar("com.tinyspeck.slackmacgap", "#general", "Juan", "")[1] == "Juan"
    assert notif.clasificar("com.tinyspeck.slackmacgap", "#general", "_x", "")[1] == "#general"


def test_claude_solo_avisa_con_sus_frases(notif):
    app = "com.anthropic.claudefordesktop"
    assert notif.clasificar(app, "Claude", "", "Hola") is None
    assert notif.clasificar(app, "Tarea", "", "Esperando tu respuesta") == ("claude", "Tarea", "", None)


def test_chrome_reconoce_el_sitio(notif):
    assert notif.clasificar("com.google.chrome", "Ana", "mail.google.com", "") == ("email", "Ana", "", None)
    assert notif.clasificar("com.google.chrome", "Hola", "ejemplo.com", "") == \
        ("campana", "Hola", "Chrome", "com.google.chrome")


def test_titulo_en_ingles_se_traduce(notif, monkeypatch):
    monkeypatch.setattr(notif, "ruta_app", lambda bundle: None)  # sin buscar apps del Mac
    assert notif.clasificar("com.todesktop.230313mzl4w4u92", "Done: Tarea", "", "") == \
        ("campana", "Listo: Tarea", "Cursor", "com.todesktop.230313mzl4w4u92")


def test_app_desconocida_usa_su_nombre(notif, monkeypatch):
    monkeypatch.setattr(notif, "ruta_app", lambda bundle: None)
    assert notif.clasificar("com.ejemplo.fotos", "Fotos", "", "Nueva foto") == \
        ("campana", "Nueva foto", "Fotos", "com.ejemplo.fotos")


def test_texto_largo_cabe_con_el_prefijo(notif):
    tipo, texto, _, _ = notif.clasificar("com.apple.mail", "palabra " * 20, "", "")
    assert len("Email de " + texto) <= notif.LARGO_MENSAJE
