#!/usr/bin/env python3
"""Comprime las páginas de Robotito y genera los .h que van dentro del programa.

Edita web/control.html o web/config.html y luego corre, desde la carpeta robotito/:

    python3 web/generar.py

Robotito envía la página comprimida (gzip) tal cual y el navegador la descomprime:
así ocupa unos 20 KB menos y el programa sigue cabiendo en la actualización por WiFi.
"""
import gzip
import json
import os
import re
import sys

AQUI = os.path.dirname(os.path.abspath(__file__))


def nombres(arreglo):
    """Los nombres de un arreglo de Ojos.h (NOMBRES_EXPRESION, NOMBRES_AVISO), en orden."""
    with open(os.path.join(AQUI, "..", "Ojos.h"), encoding="utf-8") as f:
        m = re.search(arreglo + r"\[[A-Z_]+\] = \{(.*?)\};", f.read(), re.S)
    return re.findall(r'"([^"]*)"', m.group(1))


def poner_expresiones(html):
    """Las expresiones de la página salen de Ojos.h: se escriben una sola vez (S4). Cada una
    necesita su ícono en ICONO, y en ICONO no puede sobrar ninguno."""
    lista = nombres("NOMBRES_EXPRESION")
    iconos = set(re.findall(r"(\w+):\"", re.search(r"const ICONO=\{(.*?)\};", html).group(1)))
    if iconos != set(lista):
        sys.exit(f"web/control.html: ICONO no calza con Ojos.h (faltan {sorted(set(lista) - iconos)}, "
                 f"sobran {sorted(iconos - set(lista))})")
    avisos = set(nombres("NOMBRES_AVISO"))
    malos = [v for v in re.findall(r'<option value="(\w+)"', re.search(r'<select id="nt">.*?</select>', html).group(0))
             if v not in avisos]
    if malos:
        sys.exit(f"web/control.html: avisos que Robotito no conoce: {malos}")
    with open(os.path.join(AQUI, "..", "..", "README.md"), encoding="utf-8") as f:
        readme = re.search(r"- \d+ expresiones: (.*?)\.\n", f.read(), re.S).group(1)
    if re.findall(r"`(\w+)`", readme) != lista or f"- {len(lista)} expresiones" not in open(f.name, encoding="utf-8").read():
        sys.exit("README.md: la lista de expresiones no calza con Ojos.h")
    return html.replace("/*EXPRESIONES*/", json.dumps(lista, separators=(",", ":")))
PAGINAS = [
    ("control.html", "pagina_web.h", "PAGINA_HTML",
     "Página de control que sirve Robotito en \"/\" (control, emparejamiento y ajustes)"),
    ("config.html", "pagina_config.h", "PAGINA_CONFIG",
     "Página de configuración (modo configuración: red propia de Robotito, http://192.168.4.1)"),
]

for html, h, nombre, descripcion in PAGINAS:
    with open(os.path.join(AQUI, html), "rb") as f:
        crudo = f.read()
    if html == "control.html":
        crudo = poner_expresiones(crudo.decode("utf-8")).encode("utf-8")
    # El mismo HTML da siempre los mismos bytes (el .h no cambia si la página no cambia): mtime=0
    # fija la fecha, y el byte 9 (el sistema operativo, que cada zlib pone distinto) va en 0xff.
    comprimido = bytearray(gzip.compress(crudo, compresslevel=9, mtime=0))
    comprimido[9] = 0xFF
    filas = [", ".join(f"0x{b:02x}" for b in comprimido[i:i + 20]) for i in range(0, len(comprimido), 20)]
    with open(os.path.join(AQUI, "..", h), "w") as f:
        f.write(f"// {descripcion}\n")
        f.write(f"// GENERADO por web/generar.py desde web/{html}: no lo edites a mano.\n")
        f.write(f"// {len(crudo)} bytes de HTML, {len(comprimido)} comprimidos (gzip).\n")
        f.write("#pragma once\n\n")
        f.write(f"static const uint8_t {nombre}[] = {{\n  " + ",\n  ".join(filas) + "\n};\n")
        f.write(f"static const size_t {nombre}_LARGO = sizeof({nombre});\n")
    print(f"{h}: {len(crudo)} → {len(comprimido)} bytes")
