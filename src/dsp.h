#pragma once
// ---------------------------------------------------------------------------
// DML-1176 — modelo DSP v1 (paso 11). Topologia y cifras de docs/RESEARCH.md:
//
//  * COMPRESOR FEEDBACK: el detector se toma DESPUES del elemento de ganancia
//    [ARP §2.1; MASON §3 "sensed after the gain reduction"]. Por eso la GR
//    objetivo se calcula sobre la ENVOLVENTE DE LA SALIDA (pre-makeup).
//  * En regimen permanente, g = k*(out_dB - thr) con detector sobre la salida
//    da pendiente 1/(1+k): con k = eff-1 y eff las ratios MEDIDAS de
//    [MASON §9] (4->5.1, 8->8.2, 12->11.5, 20->20.5) el lazo reproduce la
//    curva del manual UREI 1989 [RESEARCH §6] sin rodilla artificial: la
//    suavidad sale del propio lazo + el softplus de la comparadora.
//  * El umbral SUBE con el ratio [MANUAL (5)].
//  * ATTACK 20..800 us, lo mas rapido a tope horario (v=7) [MANUAL]; OFF
//    (v<1) = sin compresion, solo color [MANUAL Step 8] (el color llega en
//    el paso 13: trafo + THD). Dependencia del ataque con la frecuencia:
//    lore sin cita dura [RESEARCH §5]; se modela con factor (f/F0)^-G sobre
//    la frecuencia estimada por cruces por cero, y se calibrara en el probe
//    probe_times (paso 14). Hooks DML_ATTF / DML_ATTF0.
//  * RELEASE 50 ms..1.1 s, sin OFF, lo mas rapido a tope horario [MANUAL (4);
//    FOTO]. Program-dependent en dos constantes: rapida tras transitorios,
//    lenta tras senal sostenida de alto nivel, con un "transition time" para
//    activar la lenta [PLUGIN "About Program-Dependent Release"].
//  * INPUT manda umbral+y excitacion a la vez; dial 5 ("24", 12 h) ~ unity
//    [MANUAL (1), Step 5]. OUTPUT solo make-up, no afecta a la compresion
//    [PLUGIN "Output"] -> el detector es PRE-makeup.
//  * All-buttons: ratio real entre 12:1 y 20:1 [PLUGIN "All Button Mode"];
//    v1 usa 16.5 y cambia el umbral un pelin; la distorsion "radical" del
//    modo es el paso 13.
//  * Bypass sin clics: rampa 5 ms igual que DML-206xqp.
// Todos los numeros calibrables tienen hook DML_* (getenv en init) para
// calibrar sin recompilar (patron 206xqp).
// ---------------------------------------------------------------------------
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "params.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace dml {

static inline double db2lin(double db) { return std::pow(10.0, db / 20.0); }
static inline double lin2db(double v) { return 20.0 * std::log10(v > 1e-9 ? v : 1e-9); }

// softplus con ancho de rodilla W: ~0 y pendiente 0 bajo el umbral, ~x muy
// por encima; la transicion es la "rodilla progresiva y muy suave" de la
// Fig.1 de Urei 1989 (RESEARCH §6).
static inline double softplus(double x, double W) {
  double t = x / W;
  if (t > 20.0) return x;
  if (t < -20.0) return 0.0;
  return W * std::log1p(std::exp(t));
}

static inline double calEnv(const char *name, double def, double lo, double hi) {
  const char *v = std::getenv(name);
  if (!v || !*v) return def;
  double x = std::strtod(v, nullptr);
  return x < lo ? lo : (x > hi ? hi : x);
}

// ---- ratio efectivo segun los 4 basculantes -------------------------------
// eff medidos [MASON §9]: 4->5.1 8->8.2 12->11.5 20->20.5. Si hay varios
// basculantes (sin ser los 4) v1 usa el de MAYOR ratio: hipotesis — los
// botones en paralelo anaden trayectorias de realimentacion (suben el ratio);
// se confirmara con probe_response (paso 14). Hook DML_MULTIR=0 deja solo el
// max; =1 suma +1 eff por boton extra.
static inline double effRatio(int mask, double multir) {
  if (mask == 0) return 0.0;              // sin botones: sin limitacion
  if (mask == 60) return calEnv("DML_ALLIN_EFF", 16.5, 4.0, 40.0);
  double eff = 0.0; int n = 0;
  if (mask & 4)  { eff = 5.1;  ++n; }
  if (mask & 8)  { eff = 8.2;  ++n; }
  if (mask & 16) { eff = 11.5; ++n; }
  if (mask & 32) { eff = 20.5; ++n; }
  if (n > 1 && multir > 0.0) eff += multir * (n - 1);
  return eff;
}

class Dsp {
public:
  void init(double fs) {
    fs_ = fs;
    // --- hooks de calibracion (getenv una vez; ver RESEARCH §6 y §5) ------
    inDbPerDial_  = calEnv("DML_INGAIN",  2.0, 0.0, 6.0);   // dB por dial INPUT
    outDbPerDial_ = calEnv("DML_OUTGAIN", 2.0, 0.0, 6.0);
    thr0_         = calEnv("DML_THR",   -20.0, -60.0, 0.0); // umbral @ratio4 (dBFS)
    thrPerOct_    = calEnv("DML_THROCT",  3.0,  0.0, 12.0); // umbral sube con ratio
    kneeW_        = calEnv("DML_KNEE",    3.0,  0.5, 30.0); // ancho rodilla (dB) base
    atfExp_       = calEnv("DML_ATTF",    0.5,  0.0, 2.0);  // ataque ~ (f/F0)^-G
    atfF0_        = calEnv("DML_ATTF0",   1000.0, 100.0, 8000.0);
    relSlowX_     = calEnv("DML_RELSLOW", 4.0,  1.0, 16.0); // lenta = tauR x X
    relTransMs_   = calEnv("DML_RELTRANS", 120.0, 10.0, 2000.0); // transition time
    multirX_      = calEnv("DML_MULTIR",  0.0,  0.0, 4.0);
    atkMinUs_     = calEnv("DML_ATKMIN",  20.0, 5.0, 200.0);
    atkMaxUs_     = calEnv("DML_ATKMAX",  800.0, 200.0, 5000.0);
    relMinMs_     = calEnv("DML_RELMIN",  50.0, 10.0, 200.0);
    relMaxMs_     = calEnv("DML_RELMAX",  1100.0, 500.0, 4000.0);
    reset();
  }

  void reset() {
    dL_ = dR_ = 0.0; gL_ = gR_ = 0.0;
    fEst_ = atfF0_; lastSignPos_ = false; crossTauSet_ = false;
    timeSinceCross_ = 0.0;
    aboveMs_ = 0.0; bypassMix_ = 1.0;   // arranca procesando (rampa 5 ms si hay bypass)
    ginSm_ = 0.0; goutSm_ = 0.0;
    vuPow_ = 0.0; gmax_ = 0.0;
  }

  // procesa un bloque. p = params P_N del plugin (dials).
  void process(const double *const *in, double *const *out,
               unsigned n, int nch, const double *p) {
    const int mask = dml_ratio_mask(p);
    const double eff = effRatio(mask, multirX_);
    const bool atkOff = p[P_ATTACK] < 1.0;                 // OFF = sin GR
    // umbral: sube con el ratio [MANUAL (5)]: thr0 + THROCT*log2(eff/eff4)
    double thr = thr0_;
    if (eff > 0.0) thr += thrPerOct_ * std::log2(eff / 5.1);
    // ganancia de entrada: dial 5 = "24" = unity [MANUAL Step 5]
    const double ginTgt = (p[P_INPUT] - 5.0) * inDbPerDial_;
    const double goutTgt = (p[P_OUTPUT] - 5.0) * outDbPerDial_;
    const bool bypass = p[P_BYPASS] > 0.5;

    // --- tiempos por muestra (dependen solo del dial y de fs) --------------
    int atDial = (int)(p[P_ATTACK] + 0.5); if (atDial < 1) atDial = 1;
    if (atDial > 7) atDial = 7;
    int reDial = (int)(p[P_RELEASE] + 0.5); if (reDial < 1) reDial = 1;
    if (reDial > 7) reDial = 7;
    // mapeos log dial->tiempo (extremos = spec MANUAL; hooks DML_ATKMIN/MAX
    // y DML_RELMIN/MAX dejan mover los extremos sin recompilar)
    double atkMs;
    {
      double f = ((double)atDial - 1.0) / 6.0;             // 0=lento..1=rapido
      atkMs = atkMaxUs_ * std::pow(atkMinUs_ / atkMaxUs_, f) * 1e-3;  // ms
      double g = ((double)reDial - 1.0) / 6.0;             // 0=lento..1=rapido
      relTauMs_ = relMaxMs_ * std::pow(relMinMs_ / relMaxMs_, g);     // ms
    }
    const double k = eff > 0.0 ? eff - 1.0 : 0.0;          // lazo: slope=1/(1+k)
    // rodilla: mas suave en ratios bajas (UREI Fig.1: "blanda->dura al subir
    // ratio" [ARP]); W = 3 + 8/eff => 4.6 dB en 4:1, 4.0 en 20:1
    const double W = kneeW_ + 8.0 / (eff > 1.0 ? eff : 1.0);

    // bypass 5 ms (rampa log-equivalente, patron 206xqp)
    const double mixTgt = bypass ? 0.0 : 1.0;
    const double mixK = 1.0 - std::exp(-1.0 / (0.005 * fs_));
    // suavizado de ganancias (muevos de dial sin clics)
    const double gK = 1.0 - std::exp(-1.0 / (0.010 * fs_));

    const double dtMs = 1000.0 / fs_;

    for (unsigned i = 0; i < n; ++i) {
      double l = in[0][i], r = (nch > 1) ? in[1][i] : l;

      bypassMix_ += mixK * (mixTgt - bypassMix_);
      ginSm_  += gK * (ginTgt  - ginSm_);
      goutSm_ += gK * (goutTgt - goutSm_);

      const double gIn = db2lin(ginSm_);
      const double gOut = db2lin(goutSm_);

      // --- dos unidades estereo INDEPENDIENTES (dos FET en el aparato real;
      //     el lazo de cada canal se toma de su propia salida) --------------
      double xl = l * gIn, xr = r * gIn;
      double outl = xl * db2lin(-gL_), outr = xr * db2lin(-gR_);

      // estimador de frecuencia (sobre la suma, pre-makeup): cruces por cero
      double m = 0.5 * (outl + outr);
      if ((m > 0.0) != (lastSignPos_)) {
        lastSignPos_ = (m > 0.0);
        if (crossTauSet_ && timeSinceCross_ > 1e-4) {
          double f = 0.5 / timeSinceCross_;
          if (f > 40.0 && f < 8000.0) {
            double ck = 1.0 - std::exp(-dtMs / 50.0);
            fEst_ += ck * (f - fEst_);
          }
        }
        timeSinceCross_ = 0.0; crossTauSet_ = true;
      }
      timeSinceCross_ += dtMs;

      // ataque efectivo con dependencia de frecuencia (hook DML_ATTF)
      double atkEffMs = atkMs;
      if (atfExp_ > 0.0) {
        double fx = std::pow(fEst_ / atfF0_, -atfExp_);
        if (fx < 0.2) fx = 0.2; if (fx > 8.0) fx = 8.0;
        atkEffMs = atkMs * fx;
      }
      const double kAtk = 1.0 - std::exp(-1.0 / (atkEffMs * 1e-3 * fs_));

      // release: doble constante program-dependent [PLUGIN]
      double relMs = relTauMs_;
      if (aboveMs_ > relTransMs_) relMs *= relSlowX_;
      const double kRel = 1.0 - std::exp(-1.0 / (relMs * 1e-3 * fs_));

      // --- detector sobre la SALIDA (feedback) por canal --------------------
      // envolvente asimetrica sobre |out|; si sube, carga con tauA; si baja,
      // descarga con tauR. (La carga es la que cierra el lazo.)
      double al = std::fabs(outl), ar = std::fabs(outr);
      dL_ += (al > dL_ ? kAtk : kRel) * (al - dL_);
      dR_ += (ar > dR_ ? kAtk : kRel) * (ar - dR_);

      // --- lazo algebraico: g = k * softplus(d_dB - thr) --------------------
      // se descuenta el valor del softplus 2W bajo el umbral (0.127W): la
      // cola exponencial lejana no debe comprimir (a ~14 dB bajo el umbral
      // el aparato no hace practicamente nada; el host_test lo verifica)
      double floorW = 0.127 * W;
      double gtl = k * (softplus(lin2db(dL_) - thr, W) - floorW);
      double gtr = k * (softplus(lin2db(dR_) - thr, W) - floorW);
      if (atkOff || mask == 0) gtl = gtr = 0.0;
      if (gtl < 0.0) gtl = 0.0; if (gtl > 40.0) gtl = 40.0;
      if (gtr < 0.0) gtr = 0.0; if (gtr > 40.0) gtr = 40.0;
      gL_ = gtl; gR_ = gtr;

      // transicion sustain: cronometro de "esta comprimido" (para la release
      // lenta). Se reinicia al salir de compresion.
      double gmax = gL_ > gR_ ? gL_ : gR_;
      if (gmax > 0.5) aboveMs_ += dtMs; else aboveMs_ = 0.0;
      gmax_ = gmax;

      // --- salida final (make-up tras el detector, como el OUTPUT real) ----
      double yl = xl * db2lin(-gL_) * gOut;
      double yr = xr * db2lin(-gR_) * gOut;
      out[0][i] = yl * bypassMix_ + l * (1.0 - bypassMix_);
      out[1][i] = yr * bypassMix_ + r * (1.0 - bypassMix_);

      // --- medidores --------------------------------------------------------
      // VU: media RMS con balistica ~300 ms sobre la salida final (estandar)
      double pow = 0.5 * (out[0][i] * out[0][i] + out[1][i] * out[1][i]);
      double kVu = 1.0 - std::exp(-1.0 / (0.300 * fs_));
      vuPow_ += kVu * (pow - vuPow_);
      // GR: lectura = lazo instantaneo (el aparato sigue la CV del FET)
    }
  }

  // --- lecturas para el plugin/medidor -------------------------------------
  double grDb() const { return gmax_; }             // 0..40 dB (max de canales)
  double vuDb() const { return lin2db(std::sqrt(vuPow_ > 0 ? vuPow_ : 1e-12)); }
  double envDb() const { return lin2db(dL_ > dR_ ? dL_ : dR_); }  // depuración
  double freqEst() const { return fEst_; }
  double slowRelActive() const { return aboveMs_ > relTransMs_ ? 1.0 : 0.0; }

  // acceso del plugin.cpp al estado para save/load (stream)
  struct State { double dL, dR, gL, gR, fEst, aboveMs, bypassMix, ginSm, goutSm, vuPow; };
  State save() const { return {dL_, dR_, gL_, gR_, fEst_, aboveMs_, bypassMix_, ginSm_, goutSm_, vuPow_}; }
  void load(const State &s) { dL_=s.dL; dR_=s.dR; gL_=s.gL; gR_=s.gR; fEst_=s.fEst;
    aboveMs_=s.aboveMs; bypassMix_=s.bypassMix; ginSm_=s.ginSm; goutSm_=s.goutSm; vuPow_=s.vuPow; }

private:
  double fs_ = 44100.0;
  // envolventes y ganancia por canal (lazo feedback)
  double dL_ = 0, dR_ = 0, gL_ = 0, gR_ = 0;
  // estimador de frecuencia
  double fEst_ = 1000.0; bool lastSignPos_ = false; bool crossTauSet_ = false;
  double timeSinceCross_ = 0.0;
  // sustain para release lenta
  double aboveMs_ = 0.0; double relTauMs_ = 141.0;
  // ramps
  double bypassMix_ = 1.0; double ginSm_ = 0.0, goutSm_ = 0.0;
  // medidores
  double vuPow_ = 0.0;
  // calibrables via env (init)
  double inDbPerDial_ = 2.0, outDbPerDial_ = 2.0;
  double thr0_ = -20.0, thrPerOct_ = 3.0, kneeW_ = 3.0;
  double atfExp_ = 0.5, atfF0_ = 1000.0;
  double relSlowX_ = 4.0, relTransMs_ = 120.0, multirX_ = 0.0;
  double atkMinUs_ = 20.0, atkMaxUs_ = 800.0, relMinMs_ = 50.0, relMaxMs_ = 1100.0;
  double gmax_ = 0.0;
};

} // namespace dml
