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

// --- paso 13: THD por Goertzel (ventana de 1 s = periodos enteros) ---------
static double goertzelAmp(const std::vector<double> &x, size_t n, double f, double fs) {
  double w = 2 * M_PI * f / fs, c = 2 * std::cos(w), s0 = 0, s1 = 0, s2 = 0;
  for (size_t i = 0; i < n; ++i) { s0 = x[i] + c * s1 - s2; s2 = s1; s1 = s0; }
  double re = s1 - s2 * std::cos(w), im = s2 * std::sin(w);
  return 2.0 * std::sqrt(re * re + im * im) / (double)n;
}
static double thdOf(const std::vector<double> &y, double f, double fs) {
  size_t n = (size_t)fs;              // ultima ventana de 1 s (periodos exactos)
  std::vector<double> tail(y.end() - (long)n, y.end());
  double h1 = goertzelAmp(tail, n, f, fs), s = 0;
  for (int h = 2; h <= 5; ++h) { double a = goertzelAmp(tail, n, h * f, fs); s += a * a; }
  return h1 > 1e-12 ? std::sqrt(s) / h1 : 0.0;
}
// captura la salida izq. de una senal sostenida (parametros fijos)
static std::vector<double> capture(dml::Dsp &d, const double p[P_N],
                                   double amp, double freq, double secs) {
  const unsigned N = 256;
  unsigned nb = (unsigned)(secs * FS / N);
  std::vector<double> iL(N), oL(N), oR(N);
  const double *inp[2] = {iL.data(), iL.data()};
  double *outp[2] = {oL.data(), oR.data()};
  std::vector<double> y; y.reserve((size_t)(secs * FS));
  SigGen sg; sg.amp = amp; sg.freq = freq;
  for (unsigned b = 0; b < nb; ++b) {
    sg.fill(iL.data(), iL.data(), N);
    d.process(inp, outp, N, 2, p);
    y.insert(y.end(), oL.begin(), oL.end());
  }
  return y;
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

  // 2) (retirado 14-dic: era "bypass transparente"; P_BYPASS salio del
  //    plugin — lo gestiona el host. Se conserva el numero para no renumerar)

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

  // 6) sin botones (mask 0) = sin GR pero pasa senal. Desde 14-dic (ATTACK
  //    sin OFF) es la UNICA via "sin compresion", igual que el aparato
  {
    dml::Dsp d; d.init(FS);
    setDefaults(p); p[P_INPUT] = 10; p[P_RATIO4] = 0;
    SigGen sg; sg.amp = 0.5;
    Res r = run(d, p, sg, 1.0);
    CHECK(r.grEnd == 0.0, "ratio 0: GR 0 exacto");
    CHECK(r.rmsEnd > -40, "ratio 0: sigue pasando senal (color)");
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

  // 8) ataque: at=7 aplasta el transitorio desde el primer ciclo; at=1 lo
  //    deja pasar (el pico sobrevive). OJO: medir "t90 de la GR" con el
  //    overshoot del lazo (realista: el 1176 tiene overshoot documentado) es
  //    ambiguo porque el spike cruza el 90% pronto en ambos dials. La
  //    metrica fiel es la SUPERVIVENCIA DEL PICO de salida tras el paso.
  {
    auto peakAfter = [&](int dial) {
      dml::Dsp d; d.init(FS);
      setDefaults(p); p[P_INPUT] = 8; p[P_ATTACK] = dial; p[P_RELEASE] = 7;
      SigGen sg; sg.amp = 0.0; sg.amp2 = 0.3; sg.atSec = 0.05;
      const unsigned N = 64;
      std::vector<double> iL(N), iR(N), oL(N), oR(N);
      const double *inp[2] = {iL.data(), iR.data()};
      double *outp[2] = {oL.data(), oR.data()};
      double pk = 0;
      for (unsigned b = 0; b < (unsigned)(0.065 * FS / N); ++b) {  // primeros
        sg.fill(iL.data(), iR.data(), N);                          // ~15 ms
        d.process(inp, outp, N, 2, p);
        double t = (b + 1) * (double)N / FS;
        if (t > 0.05 && t < 0.065)
          for (unsigned i = 0; i < N; ++i) pk = std::max(pk, std::fabs(oL[i]));
      }
      return pk;
    };
    double pk7 = peakAfter(7), pk1 = peakAfter(1);
    printf("    (pico post-paso: at7=%.3f, at1=%.3f; entrada 0.3xGIN8=0.599)\n", pk7, pk1);
    CHECK(pk7 < 0.45, "at=7: transitorio aplastado (pico < 0.45)");
    CHECK(pk1 > pk7 * 1.4, "at=1: deja pasar el transitorio (pico > 1.4x at=7)");
  }

  // 8b) tau63 de la CV RESUELTO POR DIAL (regresion del bug del slew, 15-dic).
  //     Con el slew limitando la SUBIDA, la CV subia en rampa lineal de
  //     cvslew dB/muestra y TODOS los dials daban tau63 ~330 us: el ATTACK no
  //     diferenciaba (dial 7 spec 20 us ~16x mas lento) y se colaban
  //     transitorios en compresion agresiva [QUEJA USUARIO 15-dic]. El cap de
  //     subida ahora solo actua en la guardia de 2 ms tras cambio de param.
  //     Medida muestra a muestra (process N=1, grDb() = CV cruda).
  {
    auto tau63Us = [&](int dial) {
      dml::Dsp d; d.init(FS);
      double q[P_N]; setDefaults(q);
      q[P_INPUT] = 8; q[P_ATTACK] = dial; q[P_RELEASE] = 7;
      std::vector<double> iL(1), oL(1), oR(1);
      const double *inp[2] = {iL.data(), iL.data()};
      double *outp[2] = {oL.data(), oR.data()};
      double gfin = 0, t63 = -1, gPrev = 0, tPrev = 0, ph = 0;
      const double t0 = 0.05;
      for (int pass = 0; pass < 2; ++pass) {
        d.reset(); t63 = -1; gPrev = 0; tPrev = 0; ph = M_PI / 2.0;
        // 15-dic: el tono ARRANCA EN EL PICO: la demanda del lazo existe desde
        // el primer sample y el tau63 mide la CV sin la rampa del cuarto de
        // periodo (a 1 kHz esa rampa son 250 us y enmascaraba por completo).
        if (pass == 0) gfin = 0;   // OJO: gfin NO se resetea en la 1 (la 0 lo
                                   // fija; si no, gfin>0.5 muere y t63=9999)
        for (unsigned n = 0; n < (unsigned)(1.2 * FS); ++n) {
          double t = (n + 1) / FS;
          iL[0] = (t > t0 ? 0.3 : 0.0) * std::sin(ph);
          ph += 2 * M_PI * 1000.0 / FS;
          if (ph > 2 * M_PI) ph -= 2 * M_PI;
          d.process(inp, outp, 1, 2, q);
          double g = d.grDb();
          if (pass == 0) { if (t >= t0 + 1.0) gfin = g; continue; }
          if (t > t0 && t63 < 0 && gfin > 0.5 && g >= 0.632 * gfin && gPrev < 0.632 * gfin)
            t63 = (tPrev - t0) + (t - tPrev) * (0.632 * gfin - gPrev) / (g - gPrev);
          gPrev = g; tPrev = t;
        }
      }
      return t63 < 0 ? 9999.0 : t63 * 1e6;
    };
    double t7 = tau63Us(7), t4 = tau63Us(4), t1 = tau63Us(1);
    printf("    (tau63 CV @1kHz pico-start: at7=%.0f us, at4=%.0f us, at1=%.0f us; spec 20/126/800)\n",
           t7, t4, t1);
    // 15-dic (2): CRITERIO de calibracion = tono desde el pico a 100 Hz con
    // ATTF=0 (sonda calib.cpp): dial 1 = 816 us (spec 800 [MANUAL], tabla
    // DML_ATKTAB). A 1 kHz la lectura sube (~1.4 ms) por el decaimiento de la
    // senoide durante el ataque lento: los margenes de aqui son honestos a
    // 1 kHz, no el criterio de spec. Dial 7 queda ~5 us: MAS rapido que spec
    // a proposito (forzar 20 us enlentecia el detector y colaba transitorios
    // -- queja del usuario 15-dic; el aparato real also superrapido).
    CHECK(t7 < 12.0, "at=7: tau63 < 12 us (superrapido, captura de transitorios intacta)");
    CHECK(t1 > 900.0 && t1 < 2200.0, "at=1: tau63 @1kHz en 0.9..2.2 ms (calibrado a 816 us con criterio 100Hz; queja 15-dic: era demasiado rapido)");
    CHECK(t4 > t7 && t1 > t4, "tau63 monotono con el dial (7<4<1)");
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

  // 9b) tau63 RAPIDO por dial clavado a spec [MANUAL 50..1100 ms] (16-dic,
  //     tabla DML_RELTAB). Protocolo limpio (sonda relcalib.cpp): tono de
  //     110 ms con GR asentada -> cronometro sustain 110 < DML_RELTRANS 120
  //     y CONGELADO al cortar (fix: la presencia usa la ENTRADA BRUTA; el
  //     trafo retenia ~12 ms y cruzaba el umbral al cortar). t63 = tiempo
  //     tras el corte hasta GR <= 36.8% de la de partida. Ata los extremos:
  //     si alguien mueve la tabla o la congelacion, salta.
  {
    auto relT63 = [&](int dial) {
      dml::Dsp d; d.init(FS);
      double q[P_N]; setDefaults(q);
      q[P_INPUT] = 8; q[P_ATTACK] = 7; q[P_RELEASE] = dial;
      const double t0 = 0.05, tOff = t0 + 0.110;
      std::vector<double> iL(1), oL(1), oR(1);
      const double *inp[2] = {iL.data(), iL.data()};
      double *outp[2] = {oL.data(), oR.data()};
      double ph = M_PI / 2.0, gPrev = 0, tPrev = 0, g0 = 0, t63 = -1;
      bool got0 = false;
      for (unsigned n = 0; (double)n / FS < tOff + 12.0; ++n) {
        double t = (n + 1) / FS;
        iL[0] = (t > t0 && t <= tOff) ? 0.3 * std::sin(ph) : 0.0;
        ph += 2 * M_PI * 1000.0 / FS; if (ph > 2 * M_PI) ph -= 2 * M_PI;
        d.process(inp, outp, 1, 2, q);
        double g = d.grDb();
        if (t > tOff) {
          if (!got0) { g0 = g; gPrev = g; tPrev = t; got0 = true; }
          if (t63 < 0 && g <= 0.368 * g0 && gPrev > 0.368 * g0)
            t63 = (tPrev - tOff) + (t - tPrev) * (gPrev - 0.368 * g0) / (gPrev - g);
          gPrev = g; tPrev = t;
        }
      }
      return t63 * 1e3;
    };
    double r7 = relT63(7), r1 = relT63(1);
    printf("    (tau63 release rapido: dial7=%.0f ms (spec 50), dial1=%.0f ms (spec 1100))\n", r7, r1);
    CHECK(r7 > 35.0 && r7 < 65.0, "release dial 7: tau63 rapido en 35..65 ms (spec 50)");
    CHECK(r1 > 850.0 && r1 < 1350.0, "release dial 1: tau63 rapido en 0.85..1.35 s (spec 1100)");
    CHECK(r1 > 4.0 * r7, "release: dial1 > 4x dial7 (escalera real)");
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

  // 11) (retirado 14-dic: era "toggle bypass sin clics"; con P_BYPASS fuera
  //     del plugin, los toggles en caliente se cubren en probe_clicks)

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

  // === paso 13: transformador + THD =========================================
  // 14) color del trafo a 1 kHz, SIN compresion (ratio 0; antes ATTACK=OFF):
  //     spec "0.5% THD limitando" [MANUAL Specifications] -> calibrado ~0.5%
  //     a -10.5 dBFS. Sin botones el lazo no distorsiona: THD SOLO trafo+salida.
  double thd1k = 0;
  {
    dml::Dsp d; d.init(FS);
    setDefaults(p); p[P_INPUT] = 5; p[P_RATIO4] = 0;   // dial 5 unity, lazo OFF
    std::vector<double> y = capture(d, p, 0.3, 1000.0, 2.5);
    thd1k = thdOf(y, 1000.0, FS);
    printf("    (color trafo: THD 1k@0.3=%.2f%%)\n", thd1k * 100);
    CHECK(thd1k > 0.001 && thd1k < 0.02, "color trafo 1 kHz: 0.1%..2% THD (spec ~0.5%)");
  }

  // 15) el trafo satura MAS en graves (flujo phi ∝ V/f [MASON §3]):
  //     THD(60 Hz) >> THD(1 kHz) con misma excitacion y sin GR.
  {
    dml::Dsp d; d.init(FS);
    setDefaults(p); p[P_INPUT] = 5; p[P_RATIO4] = 0;
    std::vector<double> y = capture(d, p, 0.3, 60.0, 3.0);
    double t60 = thdOf(y, 60.0, FS);
    printf("    (trafo: THD 60Hz=%.1f%% vs 1k=%.2f%%; ratio %.0fx)\n",
           t60 * 100, thd1k * 100, t60 / (thd1k > 0 ? thd1k : 1e-9));
    CHECK(t60 > 3.0 * thd1k && t60 < 0.35, "graves saturan mas (THD60 > 3x THD1k)");
  }

  // 16) "INPUT sube la distorsion" [PLUGIN "Input" Note]: dial 9 (+8 dB)
  //     multiplica la excitacion del trafo por ~2.5 -> THD x ~6.
  {
    dml::Dsp d; d.init(FS);
    setDefaults(p); p[P_INPUT] = 9; p[P_RATIO4] = 0;
    std::vector<double> y = capture(d, p, 0.3, 1000.0, 2.5);
    double t9 = thdOf(y, 1000.0, FS);
    printf("    (INPUT 9: THD=%.1f%% vs INPUT 5: %.2f%%)\n", t9 * 100, thd1k * 100);
    CHECK(t9 > 4.0 * thd1k, "INPUT sube la distorsion (>4x)");
  }

  // 17) "grit" [ARP §2.2]: settings agresivos (at/re al maximo + ratio 20 +
  //     INPUT alto) a 60 Hz: el lazo atenúa intra-ciclo + trafo -> THD alta.
  //     Cita: 1.58% THD medida en settings agresivos [AES142 §1] — aqui el
  //     grave la sube mucho mas; comparamos 60 Hz vs 1 kHz mismos ajustes.
  {
    double t60 = 0, t1k = 0;
    for (double f : {60.0, 1000.0}) {
      dml::Dsp d; d.init(FS);
      setDefaults(p); p[P_INPUT] = 8; p[P_ATTACK] = 7; p[P_RELEASE] = 7; p[P_RATIO20] = 1;
      std::vector<double> y = capture(d, p, 0.5, f, 3.0);
      double t = thdOf(y, f, FS);
      if (f < 100) t60 = t; else t1k = t;
    }
    printf("    (grit at7/re7/r20/in8: THD 60Hz=%.1f%%, 1kHz=%.1f%%)\n", t60 * 100, t1k * 100);
    CHECK(t60 > 0.05, "grit 60 Hz: THD > 5% (distorsiona intra-ciclo)");
    CHECK(t60 > t1k, "grit: los graves distorsionan mas que 1 kHz");
  }

  // === paso 13: all-buttons-in =================================================
  // 18) lag de transitorios: all-in ataca MAS lento que 20:1 solo al mismo
  //     dial (DML_ALLINATK=2.5) [PLUGIN "All Button Mode": "lag en el ataque
  //     de los transitorios iniciales"]. medido a at=1 (diferencia visible).
  {
    double gAllIn, g20;
    {
      setDefaults(p); p[P_INPUT] = 8; p[P_ATTACK] = 1; p[P_RELEASE] = 5;
      p[P_RATIO4] = p[P_RATIO8] = p[P_RATIO12] = p[P_RATIO20] = 1;   // all-in
      gAllIn = grRiseTime(p, 0.3, 0.05, 0.9);
    }
    {
      setDefaults(p); p[P_RATIO4] = 0; p[P_RATIO20] = 1;
      p[P_INPUT] = 8; p[P_ATTACK] = 1; p[P_RELEASE] = 5;
      g20 = grRiseTime(p, 0.3, 0.05, 0.9);
    }
    printf("    (all-in lag: t90=%.1f ms vs r20 t90=%.1f ms)\n", gAllIn * 1e3, g20 * 1e3);
    CHECK(gAllIn > 1.15 * g20, "all-in: ataque con lag (>1.15x que 20:1)");
  }

  // 19) "la distorsion sube radicalmente" en all-in [PLUGIN]: a 100 Hz con
  //     ATTACK=OFF (mismo color puro), all-in THD >> ratio 12 solo.
  {
    double tAll = 0, t12 = 0;
    for (int allin = 1; allin >= 0; --allin) {
      dml::Dsp d; d.init(FS);
      setDefaults(p); p[P_INPUT] = 6;   // 14-dic: sin OFF; lazo activo (all-in vs r12)
      p[P_RATIO4] = p[P_RATIO8] = p[P_RATIO20] = 0;
      p[P_RATIO12] = 1;
      if (allin) p[P_RATIO4] = p[P_RATIO8] = p[P_RATIO20] = 1;
      std::vector<double> y = capture(d, p, 0.25, 100.0, 3.0);
      double t = thdOf(y, 100.0, FS);
      if (allin) tAll = t; else t12 = t;
    }
    printf("    (all-in THD 100Hz=%.1f%% vs r12=%.2f%%)\n", tAll * 100, t12 * 100);
    CHECK(tAll > 2.5 * t12 && tAll > 0.08, "all-in: distorsion sube radicalmente");
  }

  // 20) medidor all-in "descansando en maximo" [PLUGIN]: lectura GR por
  //     encima de la CV real (+8 dB de bias, DML_ALLINMTR), con inercia.
  {
    dml::Dsp d; d.init(FS);
    setDefaults(p); p[P_INPUT] = 6; p[P_ATTACK] = 3; p[P_RELEASE] = 5;
    p[P_RATIO4] = p[P_RATIO8] = p[P_RATIO12] = p[P_RATIO20] = 1;
    SigGen sg; sg.amp = 0.25;
    Res r = run(d, p, sg, 1.5);
    double cv = d.grDb(), needle = d.grMeterDb();
    printf("    (all-in medidor: CV=%.1f dB, aguja=%.1f dB)\n", cv, needle);
    CHECK(needle > cv + 5.0, "all-in: aguja GR sesgada hacia maximo");
  }

  // 22a) taper log: INPUT=0 = SILENCIO (el pot original es "AUDIO TAPER"
  //      [STUDIOELECTRONICS] y el manual describe atenuador pasivo total
  //      al minimo [2-1176 Manual])
  {
    dml::Dsp d; d.init(FS);
    setDefaults(p); p[P_INPUT] = 0;
    SigGen sg; sg.amp = 0.5;
    Res r = run(d, p, sg, 0.5);
    printf("    (INPUT 0: RMS final %.1f dB)\n", r.rmsEnd);
    CHECK(r.rmsEnd < -140.0, "INPUT 0: silencio (-inf)");
    all = all && !r.nan;
  }
  // 22b) OUTPUT=0 = silencio (make-up pot, mismo taper)
  {
    dml::Dsp d; d.init(FS);
    setDefaults(p); p[P_OUTPUT] = 0;
    SigGen sg; sg.amp = 0.5;
    Res r = run(d, p, sg, 0.5);
    printf("    (OUTPUT 0: RMS final %.1f dB)\n", r.rmsEnd);
    CHECK(r.rmsEnd < -140.0, "OUTPUT 0: silencio (-inf)");
    all = all && !r.nan;
  }

  // 21) balistica VU (aguja de 2º orden en dominio lineal): paso desde
  //     silencio — sube en ~300 ms, sobretiro < 0.8 dB, estabiliza < 0.3 dB.
  {
    dml::Dsp d; d.init(FS);
    setDefaults(p); p[P_RATIO4] = 0;          // ratio 0: paso limpio de nivel
    SigGen sg; sg.amp = 0.0; sg.amp2 = 0.3; sg.atSec = 0.1;
    const unsigned N = 64; unsigned nb = (unsigned)(2.5 * FS / N);
    std::vector<double> iL(N), iR(N), oL(N), oR(N);
    const double *inp[2] = {iL.data(), iR.data()};
    double *outp[2] = {oL.data(), oR.data()};
    double r150 = 0, r500 = 0, over = -999, fin = 0;
    for (unsigned b = 0; b < nb; ++b) {
      sg.fill(iL.data(), iR.data(), N);
      d.process(inp, outp, N, 2, p);
      double t = (b + 1) * (double)N / FS;
      double v = d.vuDb();
      if (t > 0.1 && t <= 0.1 + 5.0 / FS + 1e-9) over = v;   // inicio
      if (t > 0.25 && t <= 0.25 + 2.0 * N / FS) r150 = v;    // +150 ms
      if (t > 0.60 && t <= 0.60 + 2.0 * N / FS) r500 = v;    // +500 ms
      if (t > 0.1 && v > over) over = v;                     // maximo tras el paso
      if (t >= 2.4) fin = v;
    }
    printf("    (VU paso: +150ms=%.1f dB, +500ms=%.1f dB, final=%.1f dB, over=%.1f dB)\n",
           r150, r500, fin, over);
    CHECK(r150 < fin - 0.5, "VU: a los 150 ms aun subiendo (inercia)");
    CHECK(std::fabs(r500 - fin) < 0.3, "VU: estabilizado a los ~500 ms (±0.3 dB)");
    CHECK(over < fin + 0.8, "VU: sobretiro < 0.8 dB");
  }

  // 22) inercia de la aguja GR: tras la subida de la CV, la lectura va detras
  //     (tau ~25 ms) aunque la CV del lazo suba en ~1 ms.
  {
    dml::Dsp d; d.init(FS);
    setDefaults(p); p[P_INPUT] = 8; p[P_ATTACK] = 7; p[P_RELEASE] = 7;
    SigGen sg; sg.amp = 0.0; sg.amp2 = 0.3; sg.atSec = 0.05;
    const unsigned N = 64;
    std::vector<double> iL(N), iR(N), oL(N), oR(N);
    const double *inp[2] = {iL.data(), iR.data()}; double *outp[2] = {oL.data(), oR.data()};
    bool lagged = false;
    for (unsigned b = 0; b < (unsigned)(0.3 * FS / N); ++b) {
      sg.fill(iL.data(), iR.data(), N);
      d.process(inp, outp, N, 2, p);
      double t = (b + 1) * (double)N / FS;
      if (t > 0.0515 && t < 0.0565 && d.grDb() > 3.0 && d.grMeterDb() < 0.7 * d.grDb())
        lagged = true;   // CV ya alta, aguja aun detras
    }
    printf("    (GR: CV=%.2f, aguja=%.2f al final)\n", d.grDb(), d.grMeterDb());
    CHECK(lagged, "GR: la aguja va detras de la CV (inercia ~25 ms)");
  }

  printf("%s\n", fails ? "RESULTADO: FALLOS" : "RESULTADO: TODO OK");
  return fails ? 1 : 0;
}
