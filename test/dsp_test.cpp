// test/dsp_test.cpp — bateria del modelo DSP v1 (paso 11). Sin CLAP: usa
// src/dsp.h directamente. La bateria CLAP completa (params, stream, GUI)
// llega en test/host.cpp (paso 12). Verdad de campo: ./build/dsp_test acaba
// en "RESULTADO: TODO OK".
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
#include "params.h"
#include "dsp.h"

static int fails = 0;
static void CHECK(bool ok, const char *what) {
  printf("  [%s] %s\n", ok ? "OK" : "FALLO", what);
  if (!ok) ++fails;
}

static const double FS = 44100.0;

struct Res { double grEnd, rmsEnd, maxJump; bool nan; };

// procesa un bloque de senal con params fijos
struct SigGen {
  double amp = 0.2, freq = 1000.0, amp2 = -1.0, atSec = -1.0, gateOffSec = -1.0;
  double ph = 0, t = 0;
  void fill(double *l, double *r, unsigned n) {
    for (unsigned i = 0; i < n; ++i) {
      double a = amp;
      if (atSec >= 0 && t >= atSec && amp2 >= 0) a = amp2;
      if (gateOffSec >= 0 && t >= gateOffSec) a = 0.0;
      double s = a * std::sin(ph);
      ph += 2 * M_PI * freq / FS; t += 1.0 / FS;
      l[i] = s; if (r) r[i] = s;
    }
  }
};

static Res run(dml::Dsp &d, const double p[P_N], SigGen &sg, double secs) {
  const unsigned N = 256;
  unsigned nblk = (unsigned)(secs * FS / N);
  std::vector<double> iL(N), iR(N), oL(N), oR(N);
  const double *inp[2] = {iL.data(), iR.data()};
  double *outp[2] = {oL.data(), oR.data()};
  Res r{0, 0, 0, false};
  double prev = 0;
  for (unsigned b = 0; b < nblk; ++b) {
    sg.fill(iL.data(), iR.data(), N);
    d.process(inp, outp, N, 2, p);
    for (unsigned i = 0; i < N; ++i) {
      double dj = std::fabs(outp[0][i] - prev); prev = outp[0][i];
      if (dj > r.maxJump) r.maxJump = dj;
      if (std::isnan(outp[0][i]) || std::isnan(outp[1][i])) r.nan = true;
    }
  }
  r.grEnd = d.grDb(); r.rmsEnd = d.vuDb();
  return r;
}

static void setDefaults(double p[P_N]) {
  for (int i = 0; i < P_N; ++i) p[i] = dml_default(i);
}

// tiempo (s) desde t0 hasta que GR >= frac del valor final. Dos pasadas: la
// primera fija el valor final estable gfin; la segunda mide el cruce.
static double grRiseTime(const double p[P_N], double amp, double t0, double frac) {
  double gfin = 0;
  for (int pass = 0; pass < 2; ++pass) {
    dml::Dsp d; d.init(FS);
    SigGen sg; sg.amp = 0.0; sg.amp2 = amp; sg.atSec = t0;
    const unsigned N = 64; unsigned nb = (unsigned)(1.0 * FS / N);  // ~1.5 ms de resolucion
    std::vector<double> iL(N), iR(N), oL(N), oR(N);
    const double *inp[2] = {iL.data(), iR.data()}; double *outp[2] = {oL.data(), oR.data()};
    double t90 = -1;
    for (unsigned b = 0; b < nb; ++b) {
      sg.fill(iL.data(), iR.data(), N);
      d.process(inp, outp, N, 2, p);
      double t = (b + 1) * (double)N / FS;
      if (pass == 1) {
        if (t > t0 && gfin > 0.5 && d.grDb() >= frac * gfin && t90 < 0)
          t90 = t - t0;
      } else if (t >= t0 + 0.9) {
        gfin = d.grDb();   // valor final estable al final de la primera pasada
      }
    }
    if (pass == 1) return t90 < 0 ? 1.0 : t90;
  }
  return -1.0;
}

int main() {
  printf("== DML-1176 dsp_test (sr=%.0f) ==\n", FS);
  double p[P_N];
  setDefaults(p);
  bool all = true;   // acumulador de NaN global

  // 1) silencio -> salida 0 y GR 0
  {
    dml::Dsp d; d.init(FS);
    SigGen sg; sg.amp = 0.0;
    Res r = run(d, p, sg, 0.1);
    CHECK(r.grEnd < 1e-3 && r.rmsEnd < -70.0, "silencio: GR ~0 y RMS < -70");
    all = all && !r.nan;
  }

  // 2) bypass: salida == entrada con dial INPUT=10 y senal caliente
  {
    dml::Dsp d; d.init(FS);
    setDefaults(p); p[P_INPUT] = 10; p[P_BYPASS] = 1;
    SigGen sgRamp; sgRamp.amp = 0.0;
    Res r = run(d, p, sgRamp, 0.4);   // solo la rampa de bypass
    // senal final y error residual
    SigGen sg; sg.amp = 0.5;
    const unsigned N = 256;
    std::vector<double> iL(N), iR(N), oL(N), oR(N);
    const double *inp[2] = {iL.data(), iR.data()}; double *outp[2] = {oL.data(), oR.data()};
    double err = 0;
    for (int k = 0; k < 4; ++k) {
      sg.fill(iL.data(), iR.data(), N);
      d.process(inp, outp, N, 2, p);
      for (unsigned i = 0; i < N; ++i)
        err = std::max(err, std::fabs(outp[0][i] - iL[i]));
    }
    printf("    (bypass: error residual %.2e)\n", err);
    CHECK(err < 1e-3, "bypass: salida == entrada (err < 1e-3)");
    all = all && !r.nan;
  }

  // 3) GR monotonica con el INPUT (0..10)
  {
    double prevGr = -1; bool mono = true;
    for (double dial = 0; dial <= 10.001; dial += 1.0) {
      dml::Dsp d; d.init(FS);
      setDefaults(p); p[P_INPUT] = dial;
      SigGen sg; sg.amp = 0.2;
      Res r = run(d, p, sg, 1.0);
      if (r.grEnd < prevGr - 1e-9) mono = false;
      prevGr = r.grEnd;
      all = all && !r.nan;
    }
    CHECK(mono, "GR monotonica creciente con INPUT");
  }

  // 4) pendiente LOCAL ratio 4 ~ 1/5.1 [MASON §9]: DOS niveles por encima de
  //    la rodilla (thr0=-20 dBFS con dial INPUT=5): picos -14 y -2 dBFS.
  //    El lazo g=k*(out-thr) da pendiente 1/(1+k), k=eff-1=4.1.
  {
    dml::Dsp d; d.init(FS);
    setDefaults(p); p[P_INPUT] = 5; p[P_OUTPUT] = 5;
    SigGen a; a.amp = 0.8; SigGen b; b.amp = 2.0;
    Res ra = run(d, p, a, 3.0), rb = run(d, p, b, 3.0);
    double inA = 20 * std::log10(0.8), inB = 20 * std::log10(2.0);
    double slope = (rb.rmsEnd - ra.rmsEnd) / (inB - inA);
    printf("    (ratio4: pendiente local %.3f dB/dB; esperada ~0.196)\n", slope);
    CHECK(slope > 0.10 && slope < 0.32, "pendiente local ratio 4 dentro 0.10..0.32");
    all = all && !ra.nan && !rb.nan;
  }

  // 5) ratio 20 aplasta mas que 4
  {
    auto slopeFor = [&](int bit) {
      dml::Dsp d; d.init(FS);
      setDefaults(p);
      p[P_RATIO4] = p[P_RATIO8] = p[P_RATIO12] = p[P_RATIO20] = 0;
      p[bit] = 1; p[P_INPUT] = 5;
      SigGen a; a.amp = 0.2; SigGen b; b.amp = 0.8;
      Res ra = run(d, p, a, 3.0), rb = run(d, p, b, 3.0);
      return (rb.rmsEnd - ra.rmsEnd) / (20 * std::log10(0.8 / 0.2));
    };
    double s4 = slopeFor(P_RATIO4), s20 = slopeFor(P_RATIO20);
    printf("    (slope4=%.3f  slope20=%.3f)\n", s4, s20);
    CHECK(s20 < s4, "ratio 20 tiene menor pendiente que ratio 4");
  }

  // 6) ATTACK OFF = sin GR (pero pasa senal)
  {
    dml::Dsp d; d.init(FS);
    setDefaults(p); p[P_INPUT] = 10; p[P_ATTACK] = 0;
    SigGen sg; sg.amp = 0.5;
    Res r = run(d, p, sg, 1.0);
    CHECK(r.grEnd == 0.0, "ATTACK OFF: GR 0 exacto");
    CHECK(r.rmsEnd > -40, "ATTACK OFF: sigue pasando senal (color)");
    all = all && !r.nan;
  }

  // 7) 0 basculantes = sin limitacion
  {
    dml::Dsp d; d.init(FS);
    setDefaults(p); p[P_RATIO4] = 0; p[P_INPUT] = 10;
    SigGen sg; sg.amp = 0.5;
    Res r = run(d, p, sg, 1.0);
    CHECK(r.grEnd == 0.0, "0 basculantes: GR 0");
  }

  // 8) tiempos de ataque: at=7 rapido, at=1 lento (1 kHz)
  {
    setDefaults(p); p[P_INPUT] = 8; p[P_ATTACK] = 7; p[P_RELEASE] = 7;
    double fast = grRiseTime(p, 0.3, 0.05, 0.9);
    setDefaults(p); p[P_INPUT] = 8; p[P_ATTACK] = 1; p[P_RELEASE] = 7;
    double slow = grRiseTime(p, 0.3, 0.05, 0.9);
    printf("    (t90: at7=%.2f ms, at1=%.2f ms)\n", fast * 1e3, slow * 1e3);
    CHECK(fast >= 0 && fast < 0.010, "at=7: 90% GR en <10 ms");
    CHECK(slow > 0 && slow < 0.100 && slow > fast * 1.5, "at=1: >1.5x mas lento, <100 ms");
  }

  // 9) release re=5: decaimiento del orden del dial (50ms..1.1s x4 slow)
  {
    dml::Dsp d; d.init(FS);
    setDefaults(p); p[P_INPUT] = 8; p[P_ATTACK] = 7; p[P_RELEASE] = 5;
    SigGen sg; sg.amp = 0.3; sg.gateOffSec = 1.0;
    const unsigned N = 256; unsigned nb = (unsigned)(4.0 * FS / N);
    std::vector<double> iL(N), iR(N), oL(N), oR(N);
    const double *inp[2] = {iL.data(), iR.data()}; double *outp[2] = {oL.data(), oR.data()};
    double g0 = 0, tDecay = -1;
    for (unsigned b = 0; b < nb; ++b) {
      sg.fill(iL.data(), iR.data(), N);
      d.process(inp, outp, N, 2, p);
      double t = (b + 1) * (double)N / FS;
      if (t > 0.9 && t <= 1.0) g0 = d.grDb();
      if (tDecay < 0 && t > 1.0 && g0 > 1.0 && d.grDb() < 0.1 * g0) tDecay = t - 1.0;
    }
    printf("    (re=5: GR sostenida %.1f dB; 90%% decay en %.0f ms; slow=%d)\n",
           g0, tDecay * 1e3, (int)d.slowRelActive());
    CHECK(g0 > 3.0, "re=5: GR sostenida > 3 dB");
    CHECK(tDecay > 0.05 && tDecay < 3.0, "re=5: decaimiento entre 50 ms y 3 s");
  }

  // 10) program-dependent: transitorio corto suelta MAS rapido que sostenido
  {
    // burst de 5 ms vs tono de 2 s, mismo nivel; medir GR 100 ms despues
    auto grAfter = [&](double burstSec) {
      dml::Dsp d; d.init(FS);
      setDefaults(p); p[P_INPUT] = 8; p[P_ATTACK] = 7; p[P_RELEASE] = 5;
      SigGen sg; sg.amp = 0.3; sg.gateOffSec = burstSec;
      Res r = run(d, p, sg, burstSec + 0.30);
      return d.grDb();
    };
    double gShort = grAfter(0.005), gLong = grAfter(2.0);
    printf("    (GR a +300 ms: burst 5ms=%.2f dB, sostenido 2s=%.2f dB)\n", gShort, gLong);
    CHECK(gShort < gLong, "transitorio suelta mas rapido que sostenido (lenta activa)");
  }

  // 11) sin clics: toggle bypass en caliente -> saltos maximos acotados
  {
    dml::Dsp d; d.init(FS);
    setDefaults(p); p[P_INPUT] = 8;
    SigGen sg; sg.amp = 0.5;
    const unsigned N = 256; unsigned nb = (unsigned)(2.0 * FS / N);
    std::vector<double> iL(N), iR(N), oL(N), oR(N);
    const double *inp[2] = {iL.data(), iR.data()}; double *outp[2] = {oL.data(), oR.data()};
    double maxJump = 0, prev = 0; bool nan = false;
    for (unsigned b = 0; b < nb; ++b) {
      double t = (b + 1) * (double)N / FS;
      p[P_BYPASS] = ((int)(t * 10) % 2) ? 1 : 0;   // toggle cada 100 ms
      sg.fill(iL.data(), iR.data(), N);
      d.process(inp, outp, N, 2, p);
      for (unsigned i = 0; i < N; ++i) {
        maxJump = std::max(maxJump, std::fabs(outp[0][i] - prev));
        prev = outp[0][i];
        if (std::isnan(outp[0][i])) nan = true;
      }
    }
    printf("    (toggle bypass: max salto %.4f; natural 1k@0.5=%.4f)\n",
           maxJump, 2 * M_PI * 1000 * 0.5 / FS);
    CHECK(!nan && maxJump < 0.25, "toggle bypass sin clics (salto < 0.25)");
    all = all && !nan;
  }

  // 12) save/load: estado continuo (salidas identicas al continuar)
  {
    double pA[P_N]; setDefaults(pA); pA[P_INPUT] = 8;
    dml::Dsp a; a.init(FS);
    SigGen sgA; sgA.amp = 0.25;
    Res ra1 = run(a, pA, sgA, 0.5);
    dml::Dsp::State st = a.save();
    dml::Dsp b; b.init(FS); b.load(st);
    SigGen sgB = sgA;   // misma fase/tiempo continuada
    std::vector<double> iL(256), iR(256), oA(256), oB(256), oB2(256);
    const double *inA[2] = {iL.data(), iL.data()}; double *outA[2] = {oA.data(), oA.data()};
    const double *inB[2] = {iL.data(), iL.data()}; double *outB[2] = {oB.data(), oB.data()};
    double maxDiff = 0, ph = sgA.ph, t = sgA.t;
    for (int blk = 0; blk < 8; ++blk) {
      SigGen s1; s1.amp = 0.25; s1.ph = ph; s1.t = t; s1.fill(iL.data(), iR.data(), 256);
      ph = s1.ph; t = s1.t;
      a.process(inA, outA, 256, 2, pA);
      b.process(inB, outB, 256, 2, pA);
      for (int i = 0; i < 256; ++i) maxDiff = std::max(maxDiff, std::fabs(oA[i] - oB[i]));
    }
    printf("    (save/load: max diferencia %.2e)\n", maxDiff);
    CHECK(maxDiff < 1e-12, "save/load: estado exacto");
  }

  // 13) todo sin NaN
  CHECK(all, "sin NaN en ninguna corrida");

  printf("%s\n", fails ? "RESULTADO: FALLOS" : "RESULTADO: TODO OK");
  return fails ? 1 : 0;
}
