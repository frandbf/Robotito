#!/usr/bin/env python3
"""Líneas de código cambiadas frente a BASE que ninguna prueba de tests/host ejecuta (#30).

Mull solo puede mutar el código que el compilador genera, y no genera las funciones inline que
nadie llama: una línea nueva ahí, sin prueba, pasaría en verde. La cobertura de clang sí las
registra (con 0 ejecuciones). Uso: sin-probar.py BASE cobertura.lcov
Sale con 1 si alguna línea cambiada de robotito/ tiene cobertura 0. Los archivos que tests/host
no compila (los .ino) no aparecen en la cobertura y no cuentan.
"""
import os
import re
import subprocess
import sys


def lineas_cambiadas(base, raiz):
    salida = subprocess.run(["git", "diff", "-U0", "--no-renames", f"{base}...HEAD", "--", "robotito/"],
                            capture_output=True, text=True, check=True, cwd=raiz).stdout
    cambios, archivo = {}, None
    for linea in salida.splitlines():
        if linea.startswith("+++ "):
            archivo = None if linea == "+++ /dev/null" else linea[6:]
        elif linea.startswith("@@") and archivo:
            m = re.match(r"@@ -\S+ \+(\d+)(?:,(\d+))? @@", linea)
            desde, n = int(m.group(1)), int(m.group(2) or 1)
            cambios.setdefault(archivo, set()).update(range(desde, desde + n))
    return cambios


def sin_ejecutar(lcov, raiz):
    ceros, archivo = {}, None
    for linea in open(lcov):
        if linea.startswith("SF:"):
            archivo = os.path.relpath(os.path.realpath(linea[3:].strip()), raiz)
        elif linea.startswith("DA:") and archivo:
            num, veces = linea[3:].split(",")[:2]
            if int(veces) == 0:
                ceros.setdefault(archivo, set()).add(int(num))
    return ceros


def main():
    base, lcov = sys.argv[1], sys.argv[2]
    raiz = subprocess.run(["git", "rev-parse", "--show-toplevel"], capture_output=True, text=True,
                          check=True).stdout.strip()
    ceros = sin_ejecutar(lcov, os.path.realpath(raiz))
    malas = [(a, n) for a, ns in lineas_cambiadas(base, raiz).items() for n in sorted(ns & ceros.get(a, set()))]
    for archivo, num in malas:
        print(f"::error file={archivo},line={num}::Línea cambiada que ninguna prueba de tests/host ejecuta")
    print(f"Líneas cambiadas sin prueba: {len(malas)}")
    return 1 if malas else 0


if __name__ == "__main__":
    sys.exit(main())
