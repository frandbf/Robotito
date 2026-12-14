#!/bin/bash
# Mutación con mutmut sobre las líneas de mac/*.py que cambian frente a BASE (sin contar
# mac/tests). Sale con distinto de 0 si queda algún mutante vivo.
# Uso: mutar-mac.sh BASE        (con mutmut[patch]==2.5.1 y pytest instalados)
set -uo pipefail
BASE=$1
cd "$(git rev-parse --show-toplevel)"
TMP=$(mktemp -d)

git diff "$BASE"...HEAD -- 'mac/*.py' ':(exclude)mac/tests' > "$TMP/cambios.patch"
ARCHIVOS=$(git diff --name-only "$BASE"...HEAD -- 'mac/*.py' ':(exclude)mac/tests' | paste -sd, -)
if [ -z "$ARCHIVOS" ]; then
  echo "Ningún archivo de mac/ cambió: no hay nada que mutar."
  exit 0
fi

# mutmut modifica los archivos en su lugar (y los restaura): no correr con cambios sin guardar.
mutmut run --paths-to-mutate "$ARCHIVOS" --tests-dir mac/tests --use-patch-file "$TMP/cambios.patch" \
  --runner "python -m pytest -x -q -p no:cacheprovider mac/tests" --no-progress
r=$?
mutmut results
if [ $r -ne 0 ]; then
  echo "::error::Quedan mutantes vivos (o fallaron) en las líneas cambiadas de mac/. Cada uno:"
  mutmut show all
fi
exit $r
