#!/bin/bash
# Escenarios del chequeo de crecimiento (crecimiento.py) en un repo de juguete.
# Uso: probar-crecimiento.sh RUTA/crecimiento.py. Sale con 1 si algún escenario no da lo esperado.
set -u
C=$(cd "$(dirname "$1")" && pwd)/$(basename "$1"); MALOS=0; R=$(mktemp -d); cd $R; git init -q -b main; git config user.email t@t; git config user.name t
mkdir -p robotito mac/tests carcasa/stl tests/host
seq 10 > robotito/a.ino; seq 5 > mac/x.py; seq 3 > README.md; seq 4 > carcasa/stl/p.stl; seq 2 > robotito/pagina_web.h
git add -A; git commit -qm base; BASE=$(git rev-parse HEAD)
caso() { # nombre, esperado(0/1), comandos...
  local nom=$1 esp=$2; shift 2; git switch -q -c "c$RANDOM" $BASE; eval "$@"
  python3 $C lineas $BASE HEAD >/dev/null 2>&1; local r=$?
  [ $r -eq $esp ] && echo "ok   $nom (salida $r)" || { echo "MAL  $nom (salida $r, esperaba $esp)"; MALOS=$((MALOS+1)); }
}
caso "robotito crece sin trailer"             1 'seq 5 >> robotito/a.ino; git commit -qam x'
caso "robotito crece con trailer justo"       0 'seq 5 >> robotito/a.ino; git commit -qam "x" -m "Grows: robotito code 5 hace falta"'
caso "robotito crece más que el trailer"      1 'seq 5 >> robotito/a.ino; git commit -qam "x" -m "Grows: robotito code 3 hace falta"'
caso "dos trailers se suman"                  0 'seq 3 >> robotito/a.ino; git commit -qam "x" -m "Grows: robotito code 2 uno"; seq 2 >> robotito/a.ino; git commit -qam "y" -m "Grows: robotito code 3 otro"'
caso "trailer de otra área no sirve"          1 'seq 5 >> robotito/a.ino; git commit -qam "x" -m "Grows: mac code 5 otra"'
caso "trailer sin motivo no sirve"            1 'seq 5 >> robotito/a.ino; git commit -qam "x" -m "Grows: robotito code 5"'
caso "solo tests crecen (mac/tests)"          0 'mkdir -p mac/tests; seq 9 > mac/tests/test_x.py; git add -A; git commit -qm x'
caso "solo tests crecen (tests/host)"         0 'mkdir -p tests/host; seq 9 > tests/host/t.cpp; git add -A; git commit -qm x'
caso "reemplazar líneas no es crecer"       0 'seq 11 20 > robotito/a.ino; git commit -qam x'
caso "test suelto (mac/test_y.py) es test"   0 'seq 9 > mac/test_y.py; git add -A; git commit -qm x'
caso "apoyo en mac/tests/ es test"         0 'mkdir -p mac/tests; seq 9 > mac/tests/ayuda.py; git add -A; git commit -qm x'
caso "conftest.py es test"                 0 'seq 9 > mac/conftest.py; git add -A; git commit -qm x'
caso "achicar no necesita trailer"            0 'seq 3 > robotito/a.ino; git commit -qam x'
caso "mover de robotito a mac: mac crece"     1 'git mv robotito/a.ino mac/a.ino; git commit -qm x'
caso "generados no cuentan"                   0 'seq 50 >> carcasa/stl/p.stl; seq 50 >> robotito/pagina_web.h; git commit -qam x'
caso "binarios no cuentan"                  0 'printf "\\0\\1\\2" > robotito/x.bin; git add -A; git commit -qm x'
caso "README cuenta como docs"                1 'seq 5 >> README.md; git commit -qam x'
caso "fuera de las áreas no cuenta"           0 'mkdir -p .github; seq 50 > .github/x.yml; git add -A; git commit -qm x'
# La tabla muestra tests/host como tests de robotito.
git switch -q -c tabla $BASE; mkdir -p tests/host; seq 9 > tests/host/t.cpp; git add -A; git commit -qm x
if python3 $C lineas $BASE HEAD 2>/dev/null | grep -q '^| robotito | tests | +9 |'; then echo "ok   tabla: tests/host es robotito tests"
else echo "MAL  tabla: tests/host es robotito tests"; MALOS=$((MALOS+1)); fi
# Si main avanzó después de crear la rama, solo cuenta lo que trae la rama (diff con "...").
git switch -q -c rama $BASE; git commit -q --allow-empty -m x
git switch -q main; seq 3 > robotito/a.ino; git commit -qam "main achica"; NUEVA=$(git rev-parse HEAD); git switch -q rama
if python3 $C lineas $NUEVA HEAD >/dev/null 2>&1; then echo "ok   main avanzó: la rama no crece"
else echo "MAL  main avanzó: la rama no crece"; MALOS=$((MALOS+1)); fi
git switch -q main; git reset -q --hard $BASE

bincaso() { local nom=$1 esp=$2 a=$3 d=$4 msg=$5; git switch -q -c "b$RANDOM" $BASE; git commit -q --allow-empty -m x -m "$msg"
  python3 $C bin $BASE HEAD v $a $d >/dev/null 2>&1; local r=$?
  [ $r -eq $esp ] && echo "ok   $nom (salida $r)" || { echo "MAL  $nom (salida $r, esperaba $esp)"; MALOS=$((MALOS+1)); }; }
bincaso "bin crece sin trailer"       1 1000 1008 "nada"
bincaso "bin crece con trailer justo" 0 1000 1008 "Grows: bin +8 B motivo"
bincaso "bin crece más que trailer"   1 1000 1100 "Grows: bin +8 B motivo"
bincaso "bin igual"                   0 1000 1000 "nada"
bincaso "bin achica"                  0 1000 900  "nada"
rm -rf $R
exit $((MALOS > 0))
