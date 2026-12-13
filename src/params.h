#pragma once
// Especificacion de params CLAP del DML 1176 — congelada en docs/PLAN.md
// (paso 8) con fuentes en docs/RESEARCH.md. El param expone el INDICE DEL
// DIAL (fe del frontal), no dB: los valores del dial "no son dB" [UAD
// plugin manual, Input]. Offsets 4..7 = roquers RATIO independientes (lo
// que permite el modo all-buttons-in del aparato).

enum DmlParams {
  P_INPUT  = 0,   // 0..10, default 5.0 (= "24" del dial, 12 h). Sube ANTIHORIO.
  P_OUTPUT = 1,   // 0..10, default 5.0. make-up; no afecta a la compresion.
  P_ATTACK = 2,   // 0..7, default 3.0. 0=OFF (sin GR, solo color). Sube HORARIO.
  P_RELEASE= 3,   // 1..7, default 5.0. Sin OFF. 7=50 ms, 1=1.1 s. Sube HORARIO.
  P_RATIO4 = 4,   // bool; default true
  P_RATIO8 = 5,   // bool; default false
  P_RATIO12= 6,   // bool; default false
  P_RATIO20= 7,   // bool; default false
  P_METER  = 8,   // 0 GR / 1 +8 / 2 +4 / 3 OFF; default 0
  P_BYPASS = 9,   // 0/1; default 0. Extra del plugin (el aparato no tiene).
  P_GR     = 10,  // lectura 0..20 dB — NO automatable
  P_VU     = 11,  // lectura dB — NO automatable
  P_N      = 12
};

static inline double dml_clamp(double v, double lo, double hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}
static inline int dml_is_ratio(int id)  { return id >= P_RATIO4 && id <= P_RATIO20; }
static inline int dml_is_read(int id)   { return id == P_GR || id == P_VU; }
static inline double dml_default(int id) {
  switch (id) {
    case P_INPUT:  return 5.0;
    case P_OUTPUT: return 5.0;
    case P_ATTACK: return 3.0;
    case P_RELEASE:return 5.0;
    case P_RATIO4: return 1.0;   // el aparato "normal": solo dentro el 4
    default:       return 0.0;
  }
}
static inline double dml_min(int id) { return id == P_RELEASE ? 1.0 : 0.0; }
static inline double dml_max(int id) {
  switch (id) {
    case P_INPUT: case P_OUTPUT: return 10.0;
    case P_ATTACK: case P_RELEASE: return 7.0;
    case P_METER: return 3.0;
    case P_GR: return 20.0;
    case P_VU: return 12.0;
    default: return 1.0;         // booleans y bypass
  }
}
// bitmask del estado de los 4 roquers (4,8,16,32 = 4,8,12,20; 60 = all-in)
static inline int dml_ratio_mask(const double p[P_N]) {
  return (p[P_RATIO4] ? 4 : 0) | (p[P_RATIO8] ? 8 : 0) |
         (p[P_RATIO12] ? 16 : 0) | (p[P_RATIO20] ? 32 : 0);
}
