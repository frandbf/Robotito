#!/bin/bash
# instalar-inicio.sh — Hace que robotito-notificaciones.py arranque solo al iniciar sesión.
#
#   bash instalar-inicio.sh            instala (o actualiza, si cambiaste el .py)
#   bash instalar-inicio.sh quitar     lo desinstala (deja el emparejamiento y lo de la visión)
#
# Copia el programa a ~/Library/Application Support/Robotito (así funciona aunque el
# disco del repositorio no esté montado), lo envuelve en una mini app "Robotito Avisos"
# y la registra en launchd, que la reinicia si se cae.
#
# macOS exige "Acceso total al disco" para leer las notificaciones: se le da SOLO a
# esa mini app (Ajustes del Sistema → Privacidad y seguridad → Acceso total al disco).
#
# ROBOTITO=nombre-o-ip bash instalar-inicio.sh fija a qué Robotito habla; sin eso usa el que
# guardó el emparejamiento (config.json), que sigue funcionando si le cambia la IP.

ETIQUETA="cl.robotito.notificaciones"
APP="$HOME/Library/Application Support/Robotito/Robotito Avisos.app"
LOG="$HOME/Library/Logs/robotito-notificaciones.log"
source "$(dirname "$0")/servicio.sh"

if [ "$1" = "quitar" ]; then   # solo lo que arranca el servicio: config.json, la visión y el hook de Claude quedan (#9)
  quitar_servicio
  echo "Listo: ya no arranca al iniciar el Mac. El emparejamiento sigue en $DESTINO."
  exit 0
fi

detener_servicio
mkdir -p "$DESTINO"
cp "$AQUI/robotito-notificaciones.py" "$DESTINO/"
crear_app "${ROBOTITO:+ROBOTITO=$ROBOTITO }/usr/bin/python3 -u '$DESTINO/robotito-notificaciones.py' >> '$LOG' 2>&1"
registrar_servicio && echo "Listo: arranca solo al iniciar el Mac (ya está corriendo)."
echo "Registro: $LOG"
if [ $NUEVA -eq 1 ]; then
  echo
  echo "FALTA UN PASO: en la ventana que se abre, pulsa + y elige 'Robotito Avisos'"
  echo "(se abre también su carpeta en Finder; puedes arrastrarla a la lista)."
  open -R "$APP"
  open "x-apple.systempreferences:com.apple.preference.security?Privacy_AllFiles"
fi
