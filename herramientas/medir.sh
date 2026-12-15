#!/bin/bash
# Mide los caminos lentos de Robotito con el robot encendido en la red: p50 y p90 de varias corridas.
#
#   herramientas/medir.sh                       página, /estado, /n/email y reinicio
#   herramientas/medir.sh --ota robotito.bin    además, la actualización por WiFi (instala ese .bin;
#                                               pide el código de la pantalla en cada una)
#   herramientas/medir.sh -n 30                 más corridas de los caminos rápidos (por defecto 20)
#
# Toma la IP y la llave de ~/Library/Application Support/Robotito/config.json (o de las variables
# ROBOTITO_IP y ROBOTITO_LLAVE). Ojo: /n/email muestra un aviso con sonido, el reinicio apaga los
# ojos unos segundos y --ota instala el .bin que le des (usa uno compilado con tus claves reales:
# uno de ejemplo le quitaría MQTT).
set -uo pipefail
export LC_ALL=C  # punto decimal en curl, awk y sort, sea cual sea el idioma del Mac

N=20; N_LENTO=5; N_OTA=3; BIN=""
while [ $# -gt 0 ]; do
  case $1 in
    -n) N=$2; shift 2 ;;
    --ota) BIN=$2; shift 2 ;;
    *) sed -n '2,12p' "$0"; exit 2 ;;
  esac
done

CONFIG="$HOME/Library/Application Support/Robotito/config.json"
dato() { python3 -c "import json,sys;print(json.load(open(sys.argv[1])).get(sys.argv[2],''))" "$CONFIG" "$1" 2>/dev/null; }
IP=${ROBOTITO_IP:-$(dato ip)}
LLAVE=${ROBOTITO_LLAVE:-$(dato token)}
[ -n "$IP" ] && [ -n "$LLAVE" ] || { echo "Falta la IP o la llave (config.json o ROBOTITO_IP/ROBOTITO_LLAVE)."; exit 1; }
URL="http://$IP"

ahora() { perl -MTime::HiRes=time -e 'printf "%.3f\n", time'; }
# p50 y p90 por rango más cercano, en ms, de los segundos que llegan por la entrada.
resumen() { sort -n | awk -v nombre="$1" '{v[NR]=$1*1000} END {
  if (!NR) { printf "| %s | sin datos | | |\n", nombre; exit }
  i50=int(NR*0.5); if (i50<NR*0.5) i50++; i90=int(NR*0.9); if (i90<NR*0.9) i90++;
  printf "| %s | %d | %.0f | %.0f |\n", nombre, NR, v[i50], v[i90] }'; }
pedir() { curl -s -m 10 -o /dev/null -w '%{http_code} %{time_total}\n' -H "X-Robotito-Token: $LLAVE" "$@"; }
responde() { curl -s -m 1 -o /dev/null "$URL/hola"; }
# Espera a que /hola deje de responder (se apagó) y luego a que vuelva; imprime los segundos desde $1.
volver() {
  local desde=$1 limite=$(( $(date +%s) + 120 ))
  while responde && [ "$(date +%s)" -lt "$limite" ]; do sleep 0.1; done
  until responde; do [ "$(date +%s)" -lt "$limite" ] || { echo "no volvió en 120 s" >&2; return 1; }; sleep 0.25; done
  echo "$(ahora) - $desde" | bc
}

responde || { echo "Robotito no responde en $URL"; exit 1; }
echo "Midiendo $URL ($(curl -s -m 3 "$URL/hola" | python3 -c 'import json,sys;print("versión", json.load(sys.stdin)["version"])'))"
echo
echo "| Camino | Corridas | p50 (ms) | p90 (ms) |"
echo "|---|---|---|---|"

for i in $(seq "$N"); do curl -s -m 10 --compressed -o /dev/null -w '%{time_total}\n' "$URL/"; done | resumen "Página de control (GET /)"
for i in $(seq "$N"); do pedir "$URL/estado" | awk '$1==200 {print $2}'; done | resumen "GET /estado"
for i in $(seq "$N"); do pedir "$URL/n/email?t=Medicion&ms=1000" | awk '$1==200 {print $2}'; sleep 1.2; done | resumen "GET /n/email"
pedir "$URL/n/fin" >/dev/null

for i in $(seq "$N_LENTO"); do
  t0=$(ahora); pedir "$URL/reiniciar" >/dev/null && volver "$t0"; sleep 3
done | resumen "Reinicio hasta que /hola responde"

if [ -n "$BIN" ]; then
  OTA=$(mktemp); FALLAS=0
  for i in $(seq "$N_OTA"); do
    pedir "$URL/confirmar" >/dev/null  # Robotito muestra un código: se confirma en persona (#4)
    read -r -p "OTA $i: escribe el código que muestra Robotito: " CODIGO </dev/tty
    pedir "$URL/confirmar?codigo=${CODIGO//[^0-9]/}" >/dev/null
    t0=$(ahora)
    r=$(curl -s -m 300 -o /dev/null -w '%{http_code} %{time_total}' -H "X-Robotito-Token: $LLAVE" \
          -H "Content-Type: application/octet-stream" --data-binary @"$BIN" "$URL/ota")
    ultima=$(curl -s -m 1 -H "X-Robotito-Token: $LLAVE" "$URL/ota/ultima")  # antes del reinicio (1,5 s)
    [ "${r%% *}" = 200 ] || { echo "OTA $i falló: HTTP ${r%% *} a los ${r#* } s; /ota/ultima: $ultima" >&2; FALLAS=$((FALLAS + 1)); continue; }
    total=$(volver "$t0") || continue
    echo "${r#* } $total $ultima" >> "$OTA"
    sleep 5
  done
  awk '{print $1}' "$OTA" | resumen "OTA: subir el .bin (POST /ota)"
  awk '{print $2}' "$OTA" | resumen "OTA: de empezar a subir a que /hola responde"
  echo
  echo "OTA fallidas: $FALLAS de $N_OTA."
  echo "/ota/ultima de cada corrida que salió bien:"
  awk '{ $1=""; $2=""; print " " $0 }' "$OTA"
  rm -f "$OTA"
fi
