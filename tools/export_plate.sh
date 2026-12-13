#!/usr/bin/env bash
# tools/export_plate.sh — exporta la placa del mockup congelado a
# src/assets/plate.png (PNG 2x = 2160x400, panel 1080x200) con Chromium
# headless.
# Si no hay Chromium, mantiene la placa ya versionada en git.
set -euo pipefail
cd "$(dirname "$0")/.."

CH=""
for c in chromium chromium-browser google-chrome; do
  command -v "$c" >/dev/null 2>&1 && { CH="$c"; break; }
done
FLAT=""
if [ -z "$CH" ] && command -v flatpak >/dev/null 2>&1 && \
   flatpak info org.chromium.Chromium >/dev/null 2>&1; then
  FLAT=1
fi
if [ -z "$CH" ] && [ -z "$FLAT" ]; then
  echo "aviso: chromium no encontrado; se conserva src/assets/plate.png existente"
  exit 0
fi

OUT=src/assets/plate.png
mkdir -p src/assets
# El Chromium flatpak escribe en su propio /tmp: se exporta a $HOME y se mueve.
TMP="$HOME/.plate-export-tmp.png"
URL="file://$(pwd)/mockup/index.html?plate&noscale"
ARGS=(--headless=new --no-sandbox --disable-gpu --hide-scrollbars
      --force-device-scale-factor=2 --window-size=1080,200
      --screenshot="$TMP" "$URL")
if [ -n "$CH" ]; then "$CH" "${ARGS[@]}"; else
  flatpak run --command=chromium org.chromium.Chromium "${ARGS[@]}"
fi
mv "$TMP" "$OUT"
echo "placa exportada: $OUT"
