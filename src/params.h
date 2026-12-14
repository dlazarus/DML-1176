#pragma once
// Especificacion de params CLAP del DML 1176 — congelada en docs/PLAN.md
// (paso 8) con fuentes en docs/RESEARCH.md. El param expone el INDICE DEL
// DIAL (fe del frontal), no dB: los valores del dial "no son dB" [UAD
// plugin manual, Input]. Offsets 4..7 = roquers RATIO independientes (lo
// que permite el modo all-buttons-in del aparato).

enum DmlParams {
  P_INPUT  = 0,   // 0..10, default 5.0 (= "24" del dial, 12 h). Sube HORARIO
                  // (interaccion 14-dic; la serigrafia sigue siendo del aparato).
  P_OUTPUT = 1,   // 0..10, default 5.0. make-up; no afecta a la compresion.
  P_ATTACK = 2,   // 1..7, default 4.0 (12 h en punto, 14-dic). Sin OFF.
  P_RELEASE= 3,   // 1..7, default 4.0 (12 h). 7=50 ms, 1=1.1 s. Sube HORARIO.
  P_RATIO4 = 4,   // bool; default true
  P_RATIO8 = 5,   // bool; default false
  P_RATIO12= 6,   // bool; default false
  P_RATIO20= 7,   // bool; default false
  P_METER  = 8,   // 0 GR / 1 +8 / 2 +4 / 3 OFF; default 0
  // (P_BYPASS existio con id 9: ELIMINADO 14-dic por decision del usuario —
  //  el aparato no tiene LED y el bypass lo gestiona el host/REAPER. GR/VU
  //  suben a 9/10; el stream de estado cambia (11 params + 20 doubles).)
  P_GR     = 9,   // lectura 0..20 dB — NO automatable
  P_VU     = 10,  // lectura dB — NO automatable
  P_N      = 11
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
    case P_ATTACK: return 4.0;   // 12 h en punto (14-dic: default a las 12h)
    case P_RELEASE:return 4.0;   // 12 h en punto
    case P_RATIO4: return 1.0;   // el aparato "normal": solo dentro el 4
    default:       return 0.0;
  }
}
static inline double dml_min(int id) {
  if (id == P_ATTACK || id == P_RELEASE) return 1.0;
  if (id == P_VU) return -60.0;
  return 0.0;
}
static inline double dml_max(int id) {
  switch (id) {
    case P_INPUT: case P_OUTPUT: return 10.0;
    case P_ATTACK: case P_RELEASE: return 7.0;
    case P_METER: return 3.0;
    case P_GR: return 20.0;   // el modelo topa en 40, la escala del cristal acaba en 100 (10 dB)
    case P_VU: return 12.0;
    default: return 1.0;         // booleans
  }
}
// Tabla de definiciones para la extension clap.params (orden = indices P_*)
struct ParamDef { const char *name; double min, max, def; int stepped; int read; };
static const ParamDef PARAM_DEFS[P_N] = {
  /*P_INPUT  */ {"INPUT",    0,  10, 5, 0, 0},
  /*P_OUTPUT */ {"OUTPUT",   0,  10, 5, 0, 0},
  /*P_ATTACK */ {"ATTACK",   1,   7, 4, 0, 0},   // def 4 = 12 h en punto
  /*P_RELEASE*/ {"RELEASE",  1,   7, 4, 0, 0},   // def 4 = 12 h en punto
  /*P_RATIO4 */ {"RATIO 4",  0,   1, 1, 1, 0},
  /*P_RATIO8 */ {"RATIO 8",  0,   1, 0, 1, 0},
  /*P_RATIO12*/ {"RATIO 12", 0,   1, 0, 1, 0},
  /*P_RATIO20*/ {"RATIO 20", 0,   1, 0, 1, 0},
  /*P_METER  */ {"METER",    0,   3, 0, 1, 0},
  /*P_GR     */ {"GR",       0,  20, 0, 0, 1},
  /*P_VU     */ {"VU",     -60,  12, 0, 0, 1},
};

// bitmask del estado de los 4 roquers (4,8,16,32 = 4,8,12,20; 60 = all-in)
static inline int dml_ratio_mask(const double p[P_N]) {
  return (p[P_RATIO4] ? 4 : 0) | (p[P_RATIO8] ? 8 : 0) |
         (p[P_RATIO12] ? 16 : 0) | (p[P_RATIO20] ? 32 : 0);
}
