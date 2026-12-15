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
DESTINO="$HOME/Library/Application Support/Robotito"
PLIST="$HOME/Library/LaunchAgents/$ETIQUETA.plist"
LOG="$HOME/Library/Logs/robotito-vision.log"
AQUI="$(cd "$(dirname "$0")" && pwd)"
APP="$DESTINO/Robotito Vision.app"

if [ "$1" = "quitar" ]; then
  launchctl bootout "gui/$(id -u)/$ETIQUETA" 2>/dev/null
  rm -f "$PLIST" "$DESTINO/robotito-vision"
  rm -rf "$APP"
  echo "Listo: robotito-vision ya no arranca al iniciar el Mac."
  exit 0
fi

mkdir -p "$DESTINO" "$HOME/Library/LaunchAgents"
# La visión usa una llave propia, que solo le sirve a ella (#4): se la pide a Robotito
python3 "$AQUI/robotito-notificaciones.py" llave-vision || exit 1
echo "Compilando…"   # a un temporal: si falla, la visión que corre sigue andando (#9)
swiftc -O -o "$DESTINO/robotito-vision.nuevo" "$AQUI/robotito-vision.swift" || { rm -f "$DESTINO/robotito-vision.nuevo"; exit 1; }
launchctl bootout "gui/$(id -u)/$ETIQUETA" 2>/dev/null
mv -f "$DESTINO/robotito-vision.nuevo" "$DESTINO/robotito-vision"

if [ ! -d "$APP" ]; then   # se crea una sola vez: si se rehace, macOS pide el permiso de nuevo
  osacompile -o "$APP" -e "do shell script \"'$DESTINO/robotito-vision' >> '$LOG' 2>&1\""
  plutil -insert LSUIElement -bool true "$APP/Contents/Info.plist"   # sin ícono en el Dock
  codesign --force --deep -s - "$APP" 2>/dev/null
fi

cat > "$PLIST" <<PL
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
PL

launchctl bootstrap "gui/$(id -u)" "$PLIST" && echo "Listo: robotito-vision arranca solo al iniciar el Mac (ya está corriendo)."
echo "Registro: $LOG"
echo "Si macOS pregunta si 'Robotito Vision' puede buscar dispositivos en la red local: Permitir."
