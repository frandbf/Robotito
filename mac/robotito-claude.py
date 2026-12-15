#!/usr/bin/env python3
"""Robotito acompaña a Claude Code (hooks en ~/.claude/settings.json).

    python3 robotito-claude.py pensando     le escribiste a Claude (UserPromptSubmit)
    python3 robotito-claude.py trabajando   Claude usa una herramienta (PreToolUse)
    python3 robotito-claude.py listo        Claude terminó de responder (Stop)

pensando → cara «pensando» · trabajando → «concentrado» · listo → «feliz» un momento.
Cada cara dura un rato y vuelve sola, por si Claude se corta sin avisar. Habla con Robotito
con el mismo cliente de robotito-notificaciones.py (debe estar en la misma carpeta), con la
llave y la dirección que guardó al emparejar. Nunca demora a Claude: el pedido sale de un
proceso aparte y el hook vuelve al tiro. Si Robotito no responde en 2 s (o es de noche, u
ocupado con un aviso), no pasa nada.
"""
import json
import os
import runpy
import sys
import time

CARPETA = os.path.expanduser("~/Library/Application Support/Robotito")
ESTADO = os.path.join(CARPETA, "claude-estado.json")

#            expresión     dura (ms)  no repetir antes de (s)
CARAS = {
    "pensando":   ("pensando",    120000, 0),
    "trabajando": ("concentrado", 300000, 45),   # muchas herramientas seguidas: un pedido cada 45 s
    "listo":      ("feliz",       2500,   0),
}


def en_segundo_plano(tarea):
    """Corre tarea() en un proceso aparte y vuelve al tiro: Claude Code espera a que el hook
    termine y cierre su salida, y resolver el nombre .local puede tardar 5 s (#9)."""
    if os.fork():
        return
    os.setsid()
    nulo = os.open(os.devnull, os.O_RDWR)
    for fd in (1, 2):   # Claude Code espera a que se cierren la salida y los errores
        os.dup2(nulo, fd)
    try:
        tarea()
    finally:
        os._exit(os.EX_OK)


def main():
    evento = sys.argv[1] if len(sys.argv) > 1 else ""
    if evento not in CARAS:
        sys.exit("uso: robotito-claude.py pensando|trabajando|listo")
    expresion, ms, cada = CARAS[evento]
    robotito = runpy.run_path(os.path.join(os.path.dirname(os.path.abspath(__file__)), "robotito-notificaciones.py"))
    if not robotito["LLAVE"]:
        return  # sin emparejar
    try:
        with open(ESTADO) as f:
            antes = json.load(f)
    except (OSError, ValueError):
        antes = {}
    ahora = time.time()
    if cada and antes.get("evento") == evento and ahora - antes.get("t", 0) < cada:
        return
    try:
        with open(ESTADO, "w") as f:
            json.dump({"evento": evento, "t": ahora}, f)
    except OSError:
        pass

    def avisar():
        try:
            robotito["pedir"](f"/reaccion?e={expresion}&ms={ms}", timeout=2)
        except Exception:
            pass  # no responde, ocupado (409) o de noche: no importa

    en_segundo_plano(avisar)


if __name__ == "__main__":
    main()
