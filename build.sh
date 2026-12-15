#!/usr/bin/env bash
# DML 1176 — construir (y opcionalmente instalar) el plugin CLAP.
#   ./build.sh           -> build/DML-1176.clap + build/clap_host_test
#   ./build.sh install   -> además copia a ~/.clap/
# Mientras no existan las fuentes del plugin (fases 1-2: mockup +
# investigación), se limita a preparar el SDK CLAP y avisar.
set -euo pipefail
cd "$(dirname "$0")"

# 1) Cabeceras CLAP (solo headers, sin dependencias)
if [ ! -f third_party/clap/include/clap/entry.h ]; then
  echo "Clonando SDK CLAP (1.2.9)..."
  git clone --depth 1 --branch 1.2.9 https://github.com/free-audio/clap third_party/clap
fi

# 2) ¿Hay plugin ya? (llega en la fase 3/4 del plan)
if [ ! -f src/plugin.cpp ]; then
  echo "SDK CLAP listo. Aún no hay fuentes del plugin (fase mockup/investigación)."
  echo "La maqueta vive en mockup/index.html (abrir en el navegador)."
  exit 0
fi

# 3) Compilar
mkdir -p build
cd build
cmake -DCMAKE_BUILD_TYPE=Release .. >/dev/null
make -j"$(nproc)"

# 4) Prueba rápida sin DAW: bateria DSP + probes (si existen) + mini-host (la
#    última línea es la del mini-host, que tiene que acabar en
#    "RESULTADO: TODO OK")
[ -x "./dsp_test" ] && ./dsp_test | tail -1
for p in probe_response probe_times probe_clicks probe_wav probe_meter probe_levels; do
  [ -x "./$p" ] && ./"$p" | tail -1
done
./clap_host_test DML-1176.clap | tail -1

# 5) Instalación opcional
if [ "${1:-}" = "install" ]; then
  mkdir -p "$HOME/.clap"
  rm -f "$HOME/.clap/dml1176.clap"   # nombre antiguo (minúsculas, pre-rename)
  cp -f DML-1176.clap "$HOME/.clap/"
  echo "Instalado en ~/.clap/DML-1176.clap"
fi
