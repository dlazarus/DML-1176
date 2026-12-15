#pragma once
#include <cmath>
#include "params.h"

// Version del plugin: unica fuente. Va al descriptor CLAP y al frontal.
// La placa exportada lleva grabado "v0.1.0" (mockup v47 + regrabado 14-dic, esquina inferior
// derecha): si se hace bump, regrabar el mockup y re-exportar
// (tools/export_plate.sh).
#define DML_VERSION "0.2.2"

// ---------------------------------------------------------------------------
// Layout compartido (dibujo, hit-test del raton y render PNG del test).
//
// Unidades de DISENO = px CSS del mockup CONGELADO v47 (mockup/index.html):
// panel 1080x200 (5.4:1 = 2U real 483x89 mm). El fondo es la placa exportada
// (src/assets/plate.png, 2x = 2160x400) y lo dinamico (punteros, roquers,
// aguja, LED) se pinta en vector encima. Metodo: docs/GUI-METHOD.md.
//
// OJO: el handoff del 17-dic citaba otras coordenadas (IN en 222,110...):
// eran de un borrador intermedio. La verdad geometrica es el mockup v47;
// todo aqui esta transcrito de el (verificado 18-dic).
// ---------------------------------------------------------------------------

static const double DESIGN_W = 1080, DESIGN_H = 200;
// 14-dic: 0.8 (864x160) se vio pequeno en REAPER. Probadas por el usuario
// 1200x222 (10/9) y 1080x200 (1:1 con el plano): DECIDIDO 1200x222 como
// punto de partida (ver .autopilot/decisions.md).
static const double UI_SCALE = 1200.0 / 1080.0;     // ventana 1200x222
static const int WIN_W = 1200, WIN_H = 222;
static const int PLATE_SCALE = 2;                   // plate.png es 2x del diseno

// Angulo de reloj: 0 = 12 h, POSITIVO = horario (como el pt() del mockup:
// x=cx+r*sin(a), y=cy-r*cos(a)).
#define D2R_M (3.14159265358979323846 / 180.0)
static inline void polar(double cx, double cy, double r, double aDeg,
                         double* x, double* y) {
  double a = aDeg * D2R_M;
  *x = cx + r * sin(a); *y = cy - r * cos(a);
}

// --- perillas (centro, radio falda rS, radio copa rC, del mockup) ----------
struct KnobUI { int param; double cx, cy, rS, rC; int big; };
static const KnobUI KNOBS[4] = {
  {P_INPUT,   145, 106, 52, 25, 1},
  {P_OUTPUT,  364, 106, 52, 25, 1},
  {P_ATTACK,  538,  62, 28, 21, 0},
  {P_RELEASE, 538, 151, 28, 21, 0},
};
// Angulo del puntero (mockup ang(), misma convencion):
//  - grandes DECISION 14-dic: v 0..10 -> -150..+150, o sea MAS = HORARIO
//    ("girar a la derecha = mas ganancia", criterio del usuario; antes era
//    fiel al aparato: 0..48/oo crecia ANTIHORIO, +150..-150). OJO: la
//    serigrafia del frontal conserva la escala del aparato (crece al
//    levogiro), asi que el puntero ya no "señala" el numero impreso: vale
//    24 a las 12 h (default) y ahi coincide; fuera de ahi es decorativo.
//    El arrastre invierte su signo (gui.cpp) para que el puntero siga
//    siguiendo el raton como antes, y la rueda del host (arriba=+valor)
//    queda ahora con giro visual horario = mas.
//  - ATTACK/RELEASE: v 1..7 -> -135+45*(v-1) (sube HORARIO; sin OFF 14-dic).
static inline double knobAngle(int param, double v) {
  if (param == P_ATTACK || param == P_RELEASE)
    return -135 + 45 * (dml_clamp(v, 1, 7) - 1);
  return -150 + 300 * (dml_clamp(v, 0, 10) / 10);
}
// Puntero grande: raya blanca SOLO en la falda: del centro sale un rect de
// ancho 4 y alto rS-3 (origen de giro = centro de la copa); la parte de
// radio < rC+3 es transparente (gradiente). Puntero pequeno: circulito de
// r=3.25 (aro #e8e6de 1.6px) a radio rC-8 del centro.
static const double PTR_W = 4, PTR_INNER = 3;       // r0 = rC + PTR_INNER
static const double DOT_R = 3.25, DOT_RING = 1.6, DOT_RAD_OFF = 8; // rC-8
// (serigrafia estatica: puntos cada 25° a r=61 / 45° a r=37 y cifras, ya
//  horneados en la placa; no se repintan)

// --- roquers: basculantes RATIO y METER (top-left, del mockup) --------------
// RATIO de arriba abajo: 20 (bit32) 12 (16) 8 (8) 4 (4). METER: GR +8 +4 OFF.
struct RockUI { int param; double x, y, w, h; };
static const RockUI ROCKS[8] = {
  {P_RATIO20, 629,  36, 26, 26},
  {P_RATIO12, 629,  71, 26, 26},
  {P_RATIO8,  629, 107, 26, 26},
  {P_RATIO4,  629, 142, 26, 26},
  {P_METER,   989,  36, 20, 26},   // valor 0 = GR (arriba)
  {P_METER,   989,  71, 20, 26},   // 1 = +8
  {P_METER,   989, 107, 20, 26},   // 2 = +4
  {P_METER,   989, 142, 20, 26},   // 3 = OFF
};
// indices de ROCKS para los METER: 4+valor (P_METER 0..3)
static inline int rock_down(const double* p, int i) {
  int id = ROCKS[i].param;
  if (id == P_METER) return (int)(p[P_METER] + 0.5) == i - 4;
  // 16-dic (decision usuario): 2+ roquers de ratio = ALL IN -> se pintan los 4
  // pulsados, aunque el estado del host/automatizacion solo traiga dos. Asi la
  // placa nunca muestra una combinacion que el DSP no esta aplicando (ver
  // dml_ratio_snap en params.h y el snap en Dsp::process).
  if (dml_is_ratio(id) && dml_ratio_snap(dml_ratio_mask(p)) == 60) return 1;
  return p[id] > 0.5;
}

// (El LED de bypass existio aqui; ELIMINADO 14-dic por decision del usuario:
//  el aparato no lleva ningun LED y el bypass lo gestiona el host/REAPER.)

// --- medidor (coords del PANEL; lo de dentro, en coords del CRISTAL) -------
static const double MFR_X = 743, MFR_Y = 12, MFR_W = 194, MFR_H = 148;
static const double GLASS_X = 751, GLASS_Y = 20, GLASS_W = 178, GLASS_H = 132;
static const double FACE_FRAC = 0.565;   // cara ambar: 56.5% alto; negro abajo
// Eje/pivote de la aguja OCULTO en el centro de la banda negra (spec v39):
static const double PVX = 89, PVY = 103;           // coords del cristal
static const double NEEDLE_LEN = 86, NEEDLE_W = 3.2, NEEDLE_TIP = 0.6;
// Tornillo de cierre del protector (NO es el eje; horneado en la placa):
static const double HUB_CX = 89, HUB_CY = 84, HUB_R = 7;

// Arco aplanado = circulo centro (89,319) R=286 en coords del cristal.
// Rayo desde el pivote: r(a) = -216*cos a + sqrt(46656*cos^2 a + 35140).
static inline double meterArcR(double aDeg) {
  double c = cos(aDeg * D2R_M);
  return -216 * c + sqrt(46656 * c * c + 35140);
}
static const double ARC_AL = -42.4, ARC_AR = 42.4;  // extremos, misma altura

// Escala VU mayor: [angulo, es roja, radio de la cifra] — las cifras ya
// estan horneadas en la placa; la tabla define la mapping de la aguja.
static const double VU_ANG[10] = {-40.56,-31.0,-23.05,-15.0,-5.5,
                                   5.5,15.0,23.05,31.0,40.56};
// VU dB correspondientes: -20 -10 -7 -5 -3 -1 0 +1 +2 +3 (rojo desde +1)
static const double VU_DB[10]  = {-20,-10,-7,-5,-3,-1,0,1,2,3};
// marcas menores (sin cifras): -2 = angulo 0 exacto
static const double VU_MIN[9] = {-35.8,-27.0,-19.0,-10.25,0,10.25,19.0,27.0,35.8};
// Puntos 0..100 (horneados en placa): son el **% de desvio a fondo de escala**
// del vúmetro, NO una escala de dB de GR [FOTO docs/ref/vumeter*.jpg: 100 cae
// bajo el 0 VU]. El GR se lee en la escala VU de arriba (1 dB GR = 1 division),
// ver docs/VU-BALLISTICS.md. La tabla queda aqui solo como registro geometrico.
[[maybe_unused]] static const double GR_PCT_ANG[6] = {-42.35,-36.5,-25.7,-11.7,1.0,15.0}; // 0 20 40 60 80 100 %

// banda roja: del 0 VU (15°) al +3 (40.56°), del arco hasta r+9.5
static const double RED_A0 = 15.0, RED_A1 = 40.56, RED_W = 9.5;

// Angulo de la aguja (transcrito del mockup) — docs/VU-BALLISTICS.md:
//  mode 0 GR : la aguja CAE desde 0 VU (aguja en -GR dB) [UREI 4.6 "the needle
//              deflects downscale"], 1 dB GR = 1 division VU [UREI 5.3.3/AXT]
//  mode 1 +8 : 0 VU = +8 dBm -> aguja = vuDbu - 8
//  mode 2 +4 : 0 VU = +4 dBm -> aguja = vuDbu - 4  (misma salida: 4 dB mas
//              arriba que en +8 [UREI 3.3.1: "push +8, the indication drops 4 dB"])
//  mode 3 OFF: sin corriente -> tope mecanico, justo debajo del -20 [cal Urei]
static inline double piecewise(double x, const double* xs, const double* ys, int n) {
  if (x <= xs[0]) return ys[0];
  if (x >= xs[n - 1]) return ys[n - 1];
  for (int i = 1; i < n; i++)
    if (x <= xs[i]) { double f = (x - xs[i - 1]) / (xs[i] - xs[i - 1]);
                     return ys[i - 1] + f * (ys[i] - ys[i - 1]); }
  return ys[n - 1];
}
static inline double needleAngle(int mode, double vuDbu, double grDb) {
  if (mode == 3) return ARC_AL;                       // OFF: aparcada en el tope
  // Paso 21 (15-dic): en GR se admite grDb NEGATIVO (v por encima del 0 VU,
  // hacia la banda roja): el all-in aplica un "voltaje extra" al galvanometro
  // y lo desvia a la derecha ("swing wildly and often rest at maximum"
  // [ACCESS][MANUAL]; videos del usuario). piecewise clampa los dos topes:
  // derecho = +3 (fin de la banda roja, 40.56 deg), izquierdo = -20.
  double v = (mode == 0) ? -grDb
                         : vuDbu - (mode == 1 ? 8.0 : 4.0);
  return piecewise(v, VU_DB, VU_ANG, 10);             // clampa: -20..+3
}
