#!/bin/bash
# huella-instaladores.sh — Corre los instaladores del Mac de DIR (instalar, reinstalar, quitar,
# y con ROBOTITO=) en un HOME falso, con launchctl, osacompile y swiftc falsos, y escribe los
# archivos que dejan, su contenido y las llamadas. Dos huellas iguales = mismo comportamiento.
# Uso: huella-instaladores.sh DIR SALIDA   (p. ej. mac/ de main y de una rama)
DIR=$1; OUT=$2; T=$(mktemp -d); F=$T/falsos; mkdir -p $F "$T/home"
log=$T/llamadas
for h in launchctl plutil codesign open; do printf '#!/bin/bash\necho "%s $*" >> "%s"\n' $h "$log" > $F/$h; done
printf '#!/bin/bash\necho "osacompile $*" >> "%s"; mkdir -p "$2/Contents/MacOS"; touch "$2/Contents/Info.plist"\n' "$log" > $F/osacompile
printf '#!/bin/bash\nwhile [ $# -gt 0 ]; do [ "$1" = "-o" ] && o="$2"; shift; done; echo swiftc >> "%s"; echo bin > "$o"\n' "$log" > $F/swiftc
printf '#!/bin/bash\necho "python3 $(basename "$1") $2" >> "%s"\n' "$log" > $F/python3
chmod +x $F/*
corre(){ echo "== $*" >> $log; (cd /; env -i HOME="$T/home" PATH="$F:/usr/bin:/bin" $EXTRA bash "$DIR/$1" $2 >> $log 2>&1); echo "salida $?" >> $log
  (cd "$T/home" && find . -type f | sort | while read f; do echo "-- $f"; cat "$f"; done) >> $log; }
corre instalar-inicio.sh; corre instalar-inicio.sh; corre instalar-vision.sh; corre instalar-vision.sh
corre instalar-vision.sh quitar; corre instalar-inicio.sh quitar
rm -rf "$T/home"; mkdir "$T/home"; EXTRA=ROBOTITO=r.local corre instalar-inicio.sh
sed "s#$T#T#g; s#$DIR#DIR#g" $log > $OUT; rm -rf $T
