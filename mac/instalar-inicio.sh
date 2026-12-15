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
DESTINO="$HOME/Library/Application Support/Robotito"
PLIST="$HOME/Library/LaunchAgents/$ETIQUETA.plist"
LOG="$HOME/Library/Logs/robotito-notificaciones.log"
AQUI="$(cd "$(dirname "$0")" && pwd)"

launchctl bootout "gui/$(id -u)/$ETIQUETA" 2>/dev/null

APP="$DESTINO/Robotito Avisos.app"

if [ "$1" = "quitar" ]; then   # solo lo que arranca el servicio: config.json, la visión y el hook de Claude quedan (#9)
  rm -f "$PLIST"
  rm -rf "$APP"
  echo "Listo: ya no arranca al iniciar el Mac. El emparejamiento sigue en $DESTINO."
  exit 0
fi

mkdir -p "$DESTINO" "$HOME/Library/LaunchAgents"
cp "$AQUI/robotito-notificaciones.py" "$DESTINO/"

NUEVA=0
if [ ! -d "$APP" ]; then   # se crea una sola vez: si se rehace, macOS pide el permiso de nuevo
  osacompile -o "$APP" -e "do shell script \"${ROBOTITO:+ROBOTITO=$ROBOTITO }/usr/bin/python3 -u '$DESTINO/robotito-notificaciones.py' >> '$LOG' 2>&1\""
  plutil -insert LSUIElement -bool true "$APP/Contents/Info.plist"   # sin ícono en el Dock
  codesign --force --deep -s - "$APP" 2>/dev/null
  NUEVA=1
fi

cat > "$PLIST" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>Label</key>              <string>$ETIQUETA</string>
  <key>ProgramArguments</key>
  <array>
    <string>$APP/Contents/MacOS/applet</string>
  </array>
  <key>RunAtLoad</key>          <true/>
  <key>KeepAlive</key>          <true/>
  <key>ThrottleInterval</key>   <integer>30</integer>
</dict>
</plist>
EOF

launchctl bootstrap "gui/$(id -u)" "$PLIST" && echo "Listo: arranca solo al iniciar el Mac (ya está corriendo)."
echo "Registro: $LOG"
if [ $NUEVA -eq 1 ]; then
  echo
  echo "FALTA UN PASO: en la ventana que se abre, pulsa + y elige 'Robotito Avisos'"
  echo "(se abre también su carpeta en Finder; puedes arrastrarla a la lista)."
  open -R "$APP"
  open "x-apple.systempreferences:com.apple.preference.security?Privacy_AllFiles"
fi
