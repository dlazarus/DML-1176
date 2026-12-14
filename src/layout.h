#pragma once
#include <cmath>
#include "params.h"

// Version del plugin: unica fuente. Va al descriptor CLAP y al frontal.
// La placa exportada lleva grabado "v0.1.0" (mockup v47, esquina inferior
// derecha): si se hace bump, regrabar el mockup y re-exportar
// (tools/export_plate.sh).
#define DML_VERSION "0.1.0"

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
// 14-dic: 0.8 (864x160) se vio pequeno en REAPER. Pruebas de tamano con el
// usuario: 1200x222 (10/9) y 1080x200 (1:1 con el plano de diseno; placa 2x
// se reduce justo a la mitad -> nitido). Decision pendiente del usuario.
static const double UI_SCALE = 1.0;                 // ventana 1080x200 (1:1 con el plano)
static const int WIN_W = 1080, WIN_H = 200;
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
// Angulo del puntero segun el mockup ang():
//  - grandes: v 0..10 -> +150..-150 (la escala 0..48/oo crece ANTIHORIO;
//    "24"=v5 a las 12 h; v=6.5 default del mockup).
//  - ATTACK: v<1 (OFF) -> -160; v 1..7 -> -135+45*(v-1) (sube HORARIO).
//  - RELEASE: igual sin OFF (v 1..7).
static inline double knobAngle(int param, double v) {
  if (param == P_ATTACK)  return v < 1 ? -160 : -135 + 45 * (v - 1);
  if (param == P_RELEASE) return -135 + 45 * (dml_clamp(v, 1, 7) - 1);
  return 150 - 300 * (dml_clamp(v, 0, 10) / 10);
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
  return p[id] > 0.5;
}

// --- LED de bypass (extra del plugin; el aparato real no tiene) -------------
// Decision 18-dic: LED pequeno en el canto IZQUIERDO, centrado entre los dos
// tornillos de placa (que el mockup horneo en y 33..48 y 152..167). Sin
// serigrafia: discreto. ILUMINADO = procesando (p[BYPASS]==0); apagado =
// bypass. Clic = alterna bypass (mismo gesto que el 206xqp con su LED).
static const double LED_BYP_X = 16, LED_BYP_Y = 100, LED_BYP_R = 5;
static const double LED_BYP_HIT = 11;               // radio de click generoso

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
// Puntos GR (horneados en placa): angulos desde el eje. Numerados 0..100:
static const double GR_ANG[6] = {-42.35,-36.5,-25.7,-11.7,1.0,15.0}; // 0 20 40 60 80 100
// banda roja: del 0 VU (15°) al +3 (40.56°), del arco hasta r+9.5
static const double RED_A0 = 15.0, RED_A1 = 40.56, RED_W = 9.5;

// Angulo de la aguja (transcripcion de needleAng() del mockup).
//  mode 0 GR: grDb 0..10 dB -> 0..100 de la escala GR
//  mode 1/2 VU: lectura vuDb referenciada a -8 / -4
//  mode 3 OFF: reposo en el extremo izquierdo del arco
static inline double piecewise(double x, const double* xs, const double* ys, int n) {
  if (x <= xs[0]) return ys[0];
  if (x >= xs[n - 1]) return ys[n - 1];
  for (int i = 1; i < n; i++)
    if (x <= xs[i]) { double f = (x - xs[i - 1]) / (xs[i] - xs[i - 1]);
                     return ys[i - 1] + f * (ys[i] - ys[i - 1]); }
  return ys[n - 1];
}
static inline double needleAngle(int mode, double vuDb, double grDb) {
  if (mode == 3) return ARC_AL;
  if (mode == 0) {
    static const double xs[6] = {0,20,40,60,80,100};
    return piecewise(dml_clamp(grDb, 0, 10) * 10, xs, GR_ANG, 6);
  }
  double v = vuDb - (mode == 1 ? -8 : -4);
  return piecewise(v, VU_DB, VU_ANG, 10);
}
