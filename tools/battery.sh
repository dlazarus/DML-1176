#!/usr/bin/env bash
# tools/battery.sh — batería de escucha a ciegas para la calibración (paso 15).
#
#   ./tools/battery.sh [pista.wav] [outdir]
#
# Sin pista: usa la pista sintética interna de probe_wav (bombo/bajo/caja, 4 s).
# Con pista: la convierte a f32le estéreo con ffmpeg y la procesa tal cual
# (respeta su sample rate).
#
# Genera una tanda de recetas clásicas del 1176 (véase docs/RESEARCH.md:
# combos del MDPI §3.1, "Dr Pepper", all-in, graves) como WAV y un INDEX.txt
# con la clave + métricas medidas (RMS, pico, GR media).
#
# Variables de entorno:
#   BLIND=1      baraja y nombra los archivos bat01..batNN: escuchas y puntúas
#                SIN saber qué es cada uno; la clave queda en INDEX.txt
#                (no abrirlo hasta terminar).
#   DRY=0        quita el control "dry" (bypass) que viene incluido por defecto.
#   COMBOS="..." lista propia, una receta por línea separada por ';', campos
#                "nombre|IN|AT|RE|R4R8R12R20|OUT" (OUT = OUTPUT/make-up).
#
# Los WAV de salida NO van al git: por defecto van a /tmp/dml-bateria.
set -euo pipefail
cd "$(dirname "$0")/.."

IN="${1:-}"
OUT="${2:-/tmp/dml-bateria}"
if [ ! -x build/probe_wav ]; then echo "compila antes: ./build.sh"; exit 2; fi
mkdir -p "$OUT"
rm -f "$OUT"/*.wav "$OUT/INDEX.txt"

SR=44100
RAW=""
if [ -n "$IN" ]; then
  if [ ! -f "$IN" ]; then echo "no existe la pista: $IN"; exit 2; fi
  SR=$(ffprobe -v error -select_streams a:0 -show_entries stream=sample_rate \
        -of csv=p=0 "$IN" 2>/dev/null || echo 44100)
  RAW="$OUT/.battery_input.f32"
  ffmpeg -v error -y -i "$IN" -f f32le -acodec pcm_f32le -ac 2 -ar "$SR" "$RAW"
fi

# Recetas por defecto: nombre|IN|AT|RE|R4R8R12R20|OUT  (añade BYP a la máscara
# para bypass; dials 0..10 IN/OUT; AT 0..7, RE 1..7; dígitos = basculantes).
# El OUT de cada receta está compensado (+2 dB/dial sobre 5) para que el RMS
# medido en la pista sintética quede ≈ -18 dBFS, al nivel del dry: sin eso la
# escucha a ciegas elegiría el más fuerte, no el que suena mejor. Con TU pista
# puede desequilibrar algo; el INDEX.txt trae el RMS de cada bat para verificar.
DEFAULT_COMBOS="dry(bypass)|5|3|5|1000BYP|5"
DEFAULT_COMBOS+=";clasico A3R5 r4|7|3|5|1000|9"          # MDPI §3.1
DEFAULT_COMBOS+=";suave A5R6 r4|5|5|6|1000|10"           # roza el umbral
DEFAULT_COMBOS+=";A1R7 r4|7|1|7|1000|8"                  # MDPI §3.1
DEFAULT_COMBOS+=";r8 A2R5|6|2|5|0100|10"
DEFAULT_COMBOS+=";r12 A4R3|6|4|3|0010|10"
DEFAULT_COMBOS+=";duro r20 A3R5|8|3|5|0001|10"
DEFAULT_COMBOS+=";all-in A3R5|7|3|5|1111|10"             # radical
DEFAULT_COMBOS+=";DrPepper r4|9|4|5|1000|9"              # IN alto, A~10h R~2h
DEFAULT_COMBOS+=";graves A7R7 r4|6|7|7|1000|10"
DEFAULT_COMBOS+=";pumping A1R1 r4|8|1|1|1000|10"
if [ "${DRY:-1}" = "0" ]; then
  DEFAULT_COMBOS="${DEFAULT_COMBOS#dry\(bypass\)|5|3|5|1000BYP|5;}"
fi
COMBOS="${COMBOS:-$DEFAULT_COMBOS}"

# Lista de trabajo (una receta por línea), con barajar opcional
LISTA="$OUT/.combos"
printf '%s\n' "$COMBOS" | tr ';' '\n' > "$LISTA"
if [ "${BLIND:-0}" = "1" ]; then
  shuf "$LISTA" > "$LISTA.shuf"; mv "$LISTA.shuf" "$LISTA"
fi

printf "%-6s %-22s %4s %3s %3s %6s %5s %8s %7s %7s\n" \
       archivo nombre IN AT RE ratio OUT "RMS dB" "pico" "GRmed" | tee "$OUT/INDEX.txt"
printf -- "----------------------------------------------------------------------\n" >> "$OUT/INDEX.txt"

i=0
while IFS='|' read -r name pin pat pre pratio pout; do
  [ -z "${name// /}" ] && continue
  i=$((i+1))
  r4=0; r8=0; r12=0; r20=0
  [ "${pratio:0:1}" = "1" ] && r4=1
  [ "${pratio:1:1}" = "1" ] && r8=1
  [ "${pratio:2:1}" = "1" ] && r12=1
  [ "${pratio:3:1}" = "1" ] && r20=1
  byp=0; case "$pratio" in *BYP*) byp=1;; esac
  if [ "${BLIND:-0}" = "1" ]; then f="bat$(printf %02d $i)"; else f="b$(printf %02d $i)_${name// /_}"; fi
  met=$(env DML_WAV_OUT="$OUT/$f.wav" DML_WAV_SR="$SR" ${RAW:+DML_WAV_RAW="$RAW"} \
        BAT_IN="$pin" BAT_AT="$pat" BAT_RE="$pre" \
        BAT_R4="$r4" BAT_R8="$r8" BAT_R12="$r12" BAT_R20="$r20" \
        BAT_OUT="$pout" BAT_BYP="$byp" ./build/probe_wav)
  ratiostr="$((r4*4+r8*8+r12*12+r20*20))"
  [ $((r4+r8+r12+r20)) -eq 4 ] && ratiostr="all-in"
  [ $((r4+r8+r12+r20)) -eq 0 ] && ratiostr="ninguno"
  printf "%-6s %-22s %4s %3s %3s %6s %5s %s\n" \
         "$f" "$name" "$pin" "$pat" "$pre" "$ratiostr" "$pout" "$met" \
         | tee -a "$OUT/INDEX.txt"
done < "$LISTA"
rm -f "$LISTA" "$RAW"

echo
echo "Batería lista en $OUT — escucha los batNN.wav SIN abrir INDEX.txt,"
echo "puntúa 1..5 cada uno y luego abre la clave. Si BLIND=0 los nombres"
echo "van en claro; con BLIND=1 la escucha es a ciegas."
