#!/bin/bash
# robotito-vigia.sh — Avisa a Robotito cuando llega un email, un Slack o un mensaje.
#
# Cada pocos segundos lee los numeritos rojos (insignias) de las apps del Dock.
# Si el número de una app sube, le manda el aviso a Robotito por WiFi.
#
# Uso:   bash robotito-vigia.sh            (Ctrl+C para detenerlo)
#        bash robotito-vigia.sh prueba     (manda un aviso de cada tipo y termina)
#
# La primera vez macOS pide permiso: Ajustes del Sistema → Privacidad y seguridad →
# Accesibilidad → activa la app desde donde lo ejecutas (Terminal).

# Usa el Robotito y la llave guardados al emparejar (python3 robotito-notificaciones.py emparejar)
CONFIG="$HOME/Library/Application Support/Robotito/config.json"
leer_config() { /usr/bin/python3 -c "import json,sys;print(json.load(open(sys.argv[1])).get('$1',''))" "$CONFIG" 2>/dev/null; }
LLAVE="$(leer_config token)"
ROBOTITO="${ROBOTITO:-$(leer_config host)}"
ROBOTITO="${ROBOTITO:-robotito.local}"   # o la IP, ej: ROBOTITO=192.168.1.50 bash robotito-vigia.sh
if [ -z "$LLAVE" ]; then
  echo "Este Mac aún no está emparejado. Ejecuta: python3 robotito-notificaciones.py emparejar"
  exit 1
fi
CADA=4                                    # segundos entre revisiones
DURACION=12000                            # ms que el aviso queda en pantalla

# Nombre de la app en el Dock | tipo de aviso (email, slack, mensaje)
APPS="Mail|email
Microsoft Outlook|email
Spark|email
Slack|slack
WhatsApp|mensaje
Mensajes|mensaje
Messages|mensaje
Telegram|mensaje"

avisar() {  # $1 = tipo, $2 = texto
  if curl -sf -m 4 -o /dev/null -H "X-Robotito-Token: $LLAVE" -G --data-urlencode "t=$2" --data "ms=$DURACION" "http://$ROBOTITO/n/$1"; then
    echo "$(date +%H:%M:%S)  → $1: $2"
  else
    echo "$(date +%H:%M:%S)  ✗ No pude hablar con Robotito en $ROBOTITO"
  fi
}

# Devuelve líneas "App|insignia" de las apps del Dock que tienen número
leer_insignias() {
  osascript <<'EOF'
tell application "System Events" to tell process "Dock"
  set salida to ""
  repeat with e in UI elements of list 1
    try
      set b to value of attribute "AXStatusLabel" of e
      if b is not missing value then set salida to salida & name of e & "|" & b & linefeed
    end try
  end repeat
  return salida
end tell
EOF
}

tipo_de() { printf '%s\n' "$APPS" | awk -F'|' -v a="$1" '$1==a {print $2; exit}'; }

if [ "$1" = "prueba" ]; then
  avisar email "Juan Pérez";  sleep 6
  avisar slack "#general";    sleep 6
  avisar mensaje "Mamá"
  exit 0
fi

if ! leer_insignias >/dev/null 2>&1; then
  echo "macOS no me deja leer el Dock todavía."
  echo "Abre Ajustes del Sistema → Privacidad y seguridad → Accesibilidad,"
  echo "activa Terminal (ciérrala y ábrela de nuevo) y vuelve a ejecutar este script."
  exit 1
fi

echo "Vigilando el Dock (cada ${CADA}s). Robotito: $ROBOTITO. Ctrl+C para salir."
antes=""      # "App|número" de la revisión anterior
primera=1
while true; do
  ahora=""
  while IFS='|' read -r app n; do
    [ -z "$app" ] && continue
    tipo=$(tipo_de "$app")
    [ -z "$tipo" ] && continue
    case "$n" in ''|*[!0-9]*) n=0 ;; esac   # "•" (sin leer, sin número) cuenta como 0
    ahora="$ahora$app|$n"$'\n'
    previo=$(printf '%s' "$antes" | awk -F'|' -v a="$app" '$1==a {print $2; exit}')
    if [ $primera -eq 0 ] && [ "$n" -gt "${previo:-0}" ]; then
      avisar "$tipo" "$app: $n sin leer"
    fi
  done <<< "$(leer_insignias 2>/dev/null)"
  antes="$ahora"
  primera=0
  sleep "$CADA"
done
