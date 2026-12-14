// test/render_gui.cpp — render standalone de la GUI (paso 10; el mini-host
// CLAP completo llega con plugin.cpp en el paso 12). Produce:
//   build/gui_default.png  — defaults del plugin (aguja en reposo)
//   build/gui_preview.png  — estado de prueba A/B con el mockup:
//        in 5, out 5, at 3, re 5, ratio 4, METER GR, VU -6, GR 3 dB
// Comparar con captura 1x del mockup congelado. OJO: html tiene padding:20px
// fuera del modo ?plate, asi que la ventana es 1120x240 y se RECORTA a
// (20,20)-(1100,220) para alinear con el render (difusion medida 18-dic:
// diff medio 1.95 con el recorte; sin recortar, 25):
//   chromium --headless=new --force-device-scale-factor=1 --window-size=1120,240
//     --screenshot=build/mock_ab_raw.png "file://.../mockup/index.html?noscale&in=5&out=5&at=3&re=5&r=4&mode=0&lvl=-6&gr=3"
//   python3 -c "from PIL import Image; Image.open('build/mock_ab_raw.png').crop((20,20,1100,220)).save('build/mock_ab.png')"
// El LED de bypass es diferencia DESEADA (el mockup nunca lo dibuj6).
#include <cstdio>
#include "params.h"

extern "C" int dml1176_render_png(const char *path, const double *v);

int main() {
  double def[P_N];
  for (int i = 0; i < P_N; ++i) def[i] = dml_default(i);
  int rc = 0;
  rc |= dml1176_render_png("build/gui_default.png", nullptr);

  double pv[P_N];
  for (int i = 0; i < P_N; ++i) pv[i] = def[i];
  // Rig de preview (docs/VU-BALLISTICS.md): P_VU son dBu de salida, o sea
  // -2 dBu = -6 VU en modo +4; P_GR = 3 dB de GR = aguja en -3 VU (cae).
  pv[P_VU] = -2.0;
  pv[P_GR] = 3.0;
  rc |= dml1176_render_png("build/gui_preview.png", pv);

  printf("render_gui: %s (%s, %s)\n", rc ? "FALLO" : "OK",
         "build/gui_default.png", "build/gui_preview.png");
  return rc;
}
