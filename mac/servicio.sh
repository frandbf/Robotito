# servicio.sh — Lo que comparten instalar-inicio.sh e instalar-vision.sh: una mini app que
# corre un comando, registrada en launchd, que la arranca al iniciar sesión y la reinicia si
# se cae. Se usa con `source`, después de fijar ETIQUETA y APP.

DESTINO="$HOME/Library/Application Support/Robotito"
PLIST="$HOME/Library/LaunchAgents/$ETIQUETA.plist"
AQUI="$(cd "$(dirname "$0")" && pwd)"

detener_servicio() { launchctl bootout "gui/$(id -u)/$ETIQUETA" 2>/dev/null; }

quitar_servicio() {
  detener_servicio
  rm -f "$PLIST"
  rm -rf "$APP"
}

# crear_app COMANDO: crea la mini app una sola vez (si se rehace, macOS pide los permisos de
# nuevo). Deja NUEVA=1 si la creó.
crear_app() {
  NUEVA=0
  [ -d "$APP" ] && return
  osacompile -o "$APP" -e "do shell script \"$1\""
  plutil -insert LSUIElement -bool true "$APP/Contents/Info.plist"   # sin ícono en el Dock
  codesign --force --deep -s - "$APP" 2>/dev/null
  NUEVA=1
}

# registrar_servicio: escribe el plist de launchd y lo arranca. Sale con 0 si quedó corriendo.
registrar_servicio() {
  mkdir -p "$HOME/Library/LaunchAgents"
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
  launchctl bootstrap "gui/$(id -u)" "$PLIST"
}
