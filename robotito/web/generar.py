#!/usr/bin/env python3
"""Comprime las páginas de Robotito y genera los .h que van dentro del programa.

Edita web/control.html o web/config.html y luego corre, desde la carpeta robotito/:

    python3 web/generar.py

Robotito envía la página comprimida (gzip) tal cual y el navegador la descomprime:
así ocupa unos 20 KB menos y el programa sigue cabiendo en la actualización por WiFi.
"""
import gzip
import os

AQUI = os.path.dirname(os.path.abspath(__file__))
PAGINAS = [
    ("control.html", "pagina_web.h", "PAGINA_HTML",
     "Página de control que sirve Robotito en \"/\" (control, emparejamiento y ajustes)"),
    ("config.html", "pagina_config.h", "PAGINA_CONFIG",
     "Página de configuración (modo configuración: red propia de Robotito, http://192.168.4.1)"),
]

for html, h, nombre, descripcion in PAGINAS:
    with open(os.path.join(AQUI, html), "rb") as f:
        crudo = f.read()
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
