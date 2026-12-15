#!/bin/bash
# Mutación con Mull sobre las líneas de C++ que cambian frente a BASE (solo el código que prueba
# tests/host: Logica.h, Alerta.h, matematica.cpp...). Sale con 1 si queda algún mutante vivo.
# Uso: mutar-cpp.sh BASE        (Linux, con clang++-18 y mull-runner-18 instalados)
set -euo pipefail
BASE=$1
RAIZ=$(git rev-parse --show-toplevel)
TMP=$(mktemp -d)

cat > "$TMP/mull.yml" <<FIN
mutators:
  - cxx_all
excludePaths:
  - .*/tests/host/.*
  - /usr/.*
timeout: 10000
gitDiffRef: $BASE
gitProjectRoot: $RAIZ
FIN
export MULL_CONFIG="$TMP/mull.yml"

cd "$RAIZ/tests/host"

# Primero, que toda línea cambiada la ejecute alguna prueba (Mull no ve las funciones inline que
# nadie llama, porque el compilador no las genera; la cobertura sí, con 0 ejecuciones). #30
clang++-18 -std=c++17 -O0 -ffp-contract=off -fprofile-instr-generate -fcoverage-mapping -I. \
  -o "$TMP/cobertura" principal.cpp probar_*.cpp -lm
LLVM_PROFILE_FILE="$TMP/cobertura.profraw" "$TMP/cobertura" > /dev/null
llvm-profdata-18 merge -o "$TMP/cobertura.profdata" "$TMP/cobertura.profraw"
llvm-cov-18 export -format=lcov -instr-profile="$TMP/cobertura.profdata" "$TMP/cobertura" > "$TMP/cobertura.lcov"
python3 "$RAIZ/.github/scripts/sin-probar.py" "$BASE" "$TMP/cobertura.lcov"

# Mull necesita un comando de compilación por archivo (lo guarda -grecord-command-line).
for f in principal.cpp probar_*.cpp; do
  clang++-18 -std=c++17 -O0 -g -grecord-command-line -ffp-contract=off \
    -fpass-plugin=/usr/lib/mull-ir-frontend-18 -I. -c "$f" -o "$TMP/${f%.cpp}.o"
done
clang++-18 -o "$TMP/pruebas" "$TMP"/*.o -lm
# Las anotaciones de GitHub necesitan rutas relativas al repositorio.
mull-runner-18 --reporters=IDE --reporters=GitHubAnnotations "$TMP/pruebas" | sed "s#file=$RAIZ/#file=#"
