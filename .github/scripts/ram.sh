#!/bin/bash
# La memoria dinámica (malloc) va desde el fin de .bss (__end__) hasta el bloque del diagnóstico
# (DIR_DIAG en robotito/Diagnostico.h). Cada conexión de WiFiNINA pide 1.500 B, y WiFiNINA no
# revisa si malloc falló (#40); las pantallas de los ojos piden 512 B cada una al arrancar.
# En el robot llegó a usar ~9,7 KB: con el bloque en 0x20005800 (9.924 B) se colgaba.
# Falla si quedan menos de RAM_MIN bytes. Uso: ram.sh <robotito.ino.elf>
set -euo pipefail
ELF=$1
MIN=${RAM_MIN:-12288}
NM=$(ls ~/.arduino15/packages/arduino/tools/arm-none-eabi-gcc/*/bin/arm-none-eabi-nm \
        ~/Library/Arduino15/packages/arduino/tools/arm-none-eabi-gcc/*/bin/arm-none-eabi-nm 2>/dev/null | head -1 || true)
fin=$("$NM" "$ELF" | awk '$3 == "__end__" { print $1 }')
diag=$(grep -oE 'DIR_DIAG = 0x[0-9A-Fa-f]+' "$(dirname "$0")/../../robotito/Diagnostico.h" | grep -oE '0x[0-9A-Fa-f]+')
[ -n "$fin" ] && [ -n "$diag" ] || { echo "::error::No encontré __end__ en el .elf o DIR_DIAG en Diagnostico.h"; exit 1; }
libre=$(( diag - 0x$fin ))
echo "Memoria dinámica: $libre bytes (de 0x$fin a $diag; mínimo $MIN)"
if [ "$libre" -lt "$MIN" ]; then
  echo "::error::Quedan $libre bytes para malloc antes del bloque del diagnóstico (mínimo $MIN): .bss creció o DIR_DIAG bajó."
  exit 1
fi
