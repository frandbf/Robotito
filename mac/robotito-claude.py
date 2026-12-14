#!/usr/bin/env python3
"""Robotito acompaña a Claude Code (hooks en ~/.claude/settings.json).

    python3 robotito-claude.py pensando     le escribiste a Claude (UserPromptSubmit)
    python3 robotito-claude.py trabajando   Claude usa una herramienta (PreToolUse)
    python3 robotito-claude.py listo        Claude terminó de responder (Stop)

pensando → cara «pensando» · trabajando → «concentrado» · listo → «feliz» un momento.
Cada cara dura un rato y vuelve sola, por si Claude se corta sin avisar. Usa la llave y la
dirección que guardó robotito-notificaciones.py al emparejar. Nunca demora a Claude: si
Robotito no responde en 2 s (o es de noche, u ocupado con un aviso), no pasa nada.
"""
import json
import os
import sys
import time
import urllib.request

CARPETA = os.path.expanduser("~/Library/Application Support/Robotito")
CONFIG = os.path.join(CARPETA, "config.json")
ESTADO = os.path.join(CARPETA, "claude-estado.json")

#            expresión     dura (ms)  no repetir antes de (s)
CARAS = {
    "pensando":   ("pensando",    120000, 0),
    "trabajando": ("concentrado", 300000, 45),   # muchas herramientas seguidas: un pedido cada 45 s
    "listo":      ("feliz",       2500,   0),
}


def main():
    evento = sys.argv[1] if len(sys.argv) > 1 else ""
    if evento not in CARAS:
        sys.exit("uso: robotito-claude.py pensando|trabajando|listo")
    expresion, ms, cada = CARAS[evento]
    try:
        with open(CONFIG) as f:
            cfg = json.load(f)
    except (OSError, ValueError):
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
    for host in dict.fromkeys(h for h in (cfg.get("ip"), cfg.get("host")) if h):
        req = urllib.request.Request(f"http://{host}/reaccion?e={expresion}&ms={ms}")
        req.add_header("X-Robotito-Token", cfg.get("token", ""))
        try:
            urllib.request.urlopen(req, timeout=2).read()
            return
        except urllib.error.HTTPError:
            return  # respondió (409 ocupado / de noche): listo
        except Exception:
            continue


if __name__ == "__main__":
    main()
