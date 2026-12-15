#!/bin/bash
# Escenarios del script de mutación de C++ en una copia del repositorio (no toca el original).
# Uso: probar-mutacion.sh RUTA/mutar-cpp.sh      (Linux, con clang++-18 y mull-runner-18)
set -uo pipefail
SCRIPT=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
RAIZ=$(git rev-parse --show-toplevel)
TMP=$(mktemp -d)
git clone -q "$RAIZ" "$TMP/repo"
cd "$TMP/repo"
git config user.email prueba@ejemplo && git config user.name prueba
BASE=$(git rev-parse HEAD)
mal=0

esperar() {  # esperar NOMBRE SALIDA_ESPERADA
  bash "$SCRIPT" "$BASE" > "$TMP/salida.txt" 2>&1
  local r=$?
  if [ "$r" = "$2" ]; then echo "bien: $1 (salida $r)"; else echo "MAL: $1: salida $r, se esperaba $2"; tail -5 "$TMP/salida.txt"; mal=1; fi
}

esperar "sin cambios" 0

# Una línea de código que ninguna prueba ejecuta (setDato de la boca): sin prueba, tiene que fallar.
sed -i 's|    if (k >= NUM_DATOS) return;|    if (k >= NUM_DATOS) return;  // tocada|' robotito/Boca.h
git commit -qam "toca una línea sin prueba"
esperar "línea cambiada sin prueba" 1

# Solo un comentario: no hay nada que mutar.
git reset -q --hard "$BASE"
sed -i 's|^// Un plazo medido con millis()|// Un plazo medido con millis() (tocado)|' robotito/Plazo.h
git commit -qam "toca un comentario"
esperar "solo un comentario" 0

rm -rf "$TMP"
exit $mal
