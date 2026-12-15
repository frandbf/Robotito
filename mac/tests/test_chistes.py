"""El chiste que Robotito no aceptó (409, ocupado) se reintenta en 5 minutos, no en cada vuelta (#9)."""


def preparar(notif, monkeypatch, respuestas):
    reloj = [1000.0]
    monkeypatch.setattr(notif.time, "time", lambda: reloj[0])
    monkeypatch.setattr(notif, "en_silencio", lambda: False)
    enviados = []

    def mandar(pregunta, remate):
        enviados.append((pregunta, remate))
        return respuestas.pop(0)

    monkeypatch.setattr(notif, "mandar_chiste", mandar)
    c = notif.Chistes()
    c.listo = ("¿Qué hace un robot?", "Robotadas")
    return c, reloj, enviados


def test_ocupado_no_reintenta_en_cada_vuelta(notif, monkeypatch):
    c, reloj, enviados = preparar(notif, monkeypatch, [False, True])
    c.revisar()                      # 409: ocupado
    for _ in range(149):             # 298 s de vueltas cada 2 s
        reloj[0] += 2
        c.revisar()
    assert len(enviados) == 1
    reloj[0] += 2                    # 300 s justos: ahora sí
    c.revisar()
    assert len(enviados) == 2 and c.listo is None


def test_un_chiste_recien_hecho_se_manda_al_tiro(notif, monkeypatch):
    c, reloj, enviados = preparar(notif, monkeypatch, [True])
    c.revisar()
    assert enviados == [("¿Qué hace un robot?", "Robotadas")] and c.listo is None
