#!/bin/bash
# instalar-vision.sh — Compila robotito-vision y hace que arranque solo al iniciar sesión.
#
#   bash instalar-vision.sh            instala (o actualiza, si cambiaste el .swift)
#   bash instalar-vision.sh quitar     lo desinstala
#
# Lo envuelve en una mini app "Robotito Vision" (como "Robotito Avisos") para que macOS le
# pregunte una sola vez el permiso de "Red local", y lo registra en launchd, que lo reinicia
# si se cae. Necesita la cámara en config.json (ver robotito-vision.swift).

ETIQUETA="cl.robotito.vision"
APP="$HOME/Library/Application Support/Robotito/Robotito Vision.app"
LOG="$HOME/Library/Logs/robotito-vision.log"
source "$(dirname "$0")/servicio.sh"

if [ "$1" = "quitar" ]; then
  quitar_servicio
  rm -f "$DESTINO/robotito-vision"
  echo "Listo: robotito-vision ya no arranca al iniciar el Mac."
  exit 0
fi

mkdir -p "$DESTINO"
# La visión usa una llave propia, que solo le sirve a ella (#4): se la pide a Robotito
python3 "$AQUI/robotito-notificaciones.py" llave-vision || exit 1
echo "Compilando…"   # a un temporal: si falla, la visión que corre sigue andando (#9)
swiftc -O -o "$DESTINO/robotito-vision.nuevo" "$AQUI/robotito-vision.swift" || { rm -f "$DESTINO/robotito-vision.nuevo"; exit 1; }
detener_servicio
mv -f "$DESTINO/robotito-vision.nuevo" "$DESTINO/robotito-vision"
crear_app "'$DESTINO/robotito-vision' >> '$LOG' 2>&1"
registrar_servicio && echo "Listo: robotito-vision arranca solo al iniciar el Mac (ya está corriendo)."
echo "Registro: $LOG"
echo "Si macOS pregunta si 'Robotito Vision' puede buscar dispositivos en la red local: Permitir."
