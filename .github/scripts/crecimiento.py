#!/usr/bin/env python3
"""Chequeo de crecimiento de la campaña "una vez y solo una vez" (#14).

Compara una rama con su base, sin archivo de límites: lo que crece se justifica en el mismo PR.

  crecimiento.py lineas BASE HEAD
      Suma, por área y por tipo (code o tests), las líneas agregadas menos las borradas.
      Falla si el código de producción de un área crece más de lo que justifican los commits.
      Los tests se informan, pero crecer en tests no falla.

  crecimiento.py bin BASE HEAD NOMBRE BYTES_ANTES BYTES_DESPUES
      Falla si el .bin crece más de lo que justifican los commits.

Para justificar un crecimiento, un commit de la rama lleva una línea (trailer) así:
  Grows: robotito code 40 el tipo Plazo reemplaza comparaciones a mano
  Grows: bin +600 B el tipo Plazo
El número es el máximo permitido; varias líneas para lo mismo se suman.
"""
import os
import re
import subprocess
import sys

AREAS = ("robotito", "camara", "mac", "carcasa", "herramientas", "docs")

# Archivos generados: ya se comprueban contra su fuente (job "Archivos generados al día").
GENERADOS = (
    re.compile(r"^robotito/pagina_\w+\.h$"),
    re.compile(r"^carcasa/(stl|visor)/"),
)

TRAILER_LINEAS = re.compile(r"^Grows:\s*(\w+)\s+(code|tests)\s+\+?(\d+)\s+\S", re.M)
TRAILER_BIN = re.compile(r"^Grows:\s*bin\s+\+?(\d+)\s*B\b", re.M)


def git(*args):
    return subprocess.run(("git",) + args, check=True, capture_output=True, text=True).stdout


def clasificar(ruta):
    """(área, tipo) de un archivo; (None, None) para los generados y los sueltos que no son .md.
    Las carpetas que no son áreas (como .github) dan un área que la tabla no recorre."""
    if any(g.search(ruta) for g in GENERADOS):
        return None, None
    if ruta.startswith("tests/host/"):
        return "robotito", "tests"
    partes = ruta.split("/")
    if len(partes) == 1:
        return ("docs", "code") if ruta.endswith(".md") else (None, None)
    nombre = partes[-1]
    es_test = "tests" in partes[1:-1] or re.match(r"(test_.*\.py|.*_test\.\w+|conftest\.py)$", nombre)
    return partes[0], ("tests" if es_test else "code")


def crecimiento_lineas(base, head):
    """{(área, tipo): líneas netas}. Los binarios (numstat con "-") no cuentan."""
    neto = {}
    for fila in git("diff", "--numstat", "--no-renames", f"{base}...{head}").splitlines():
        mas, menos, ruta = fila.split("\t", 2)
        if mas == "-":
            continue
        clave = clasificar(ruta)
        if clave[0] is None:
            continue
        neto[clave] = neto.get(clave, 0) + int(mas) - int(menos)
    return neto


def mensajes(base, head):
    return git("log", "--format=%B", f"{base}..{head}")


def permitido_lineas(texto):
    total = {}
    for area, tipo, n in TRAILER_LINEAS.findall(texto):
        total[(area, tipo)] = total.get((area, tipo), 0) + int(n)
    return total


def permitido_bin(texto):
    return sum(int(n) for n in TRAILER_BIN.findall(texto))


def resumen(lineas):
    ruta = os.environ.get("GITHUB_STEP_SUMMARY")
    if ruta:
        with open(ruta, "a", encoding="utf-8") as f:
            f.write("\n".join(lineas) + "\n")
    print("\n".join(lineas))


def revisar_lineas(neto, permitido):
    """Devuelve (filas de la tabla, errores)."""
    filas, errores = [], []
    for area in AREAS:
        for tipo in ("code", "tests"):
            n = neto.get((area, tipo), 0)
            ok = permitido.get((area, tipo), 0)
            if n == 0 and ok == 0:
                continue
            if tipo == "code" and n > ok:
                estado = "❌"
                errores.append(
                    f"{area} {tipo} crece {n} líneas y los commits justifican {ok}. Si es necesario, "
                    f"agrega a un commit la línea: Grows: {area} {tipo} {n} <por qué>"
                )
            else:
                estado = "✅"
            filas.append(f"| {area} | {tipo} | {n:+d} | {ok} | {estado} |")
    return filas, errores


def main(argv):
    if len(argv) >= 3 and argv[0] == "lineas":
        base, head = argv[1], argv[2]
        filas, errores = revisar_lineas(crecimiento_lineas(base, head), permitido_lineas(mensajes(base, head)))
        tabla = ["### Crecimiento por área", "", "| Área | Tipo | Líneas | Justificadas | |", "|---|---|---|---|---|"]
        resumen(tabla + (filas or ["| — | — | 0 | 0 | ✅ |"]))
    elif len(argv) == 6 and argv[0] == "bin":
        base, head, nombre, antes, despues = argv[1], argv[2], argv[3], int(argv[4]), int(argv[5])
        ok = permitido_bin(mensajes(base, head))
        delta = despues - antes
        errores = []
        if delta > ok:
            errores.append(
                f"El .bin ({nombre}) crece {delta} bytes ({antes} → {despues}) y los commits justifican {ok}. "
                f"Si es necesario, agrega a un commit la línea: Grows: bin +{delta} B <por qué>"
            )
        resumen([f"### .bin {nombre}: {antes} → {despues} bytes ({delta:+d}; justificados {ok})"])
    else:
        print(__doc__)
        return 2
    for e in errores:
        print(f"::error::{e}")
    return 1 if errores else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
