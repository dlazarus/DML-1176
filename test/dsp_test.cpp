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
#include "layout.h"   // needleAngle(): la direccion/escala de la aguja tambien se testea

static int fails = 0;
static void CHECK(bool ok, const char *what) {
  printf("  [%s] %s\n", ok ? "OK" : "FALLO", what);
  if (!ok) ++fails;
}

static const double FS = 44100.0;

// rmsEnd = RMS VERDADERO de la salida (Dsp::rmsDb): los checks de nivel se
// miden con RMS, NO con la aguja (la aguja tiene balistica de 300 ms y zona
// muerta: es un medidor, no un instrumento de medida). vuEnd = aguja VU.
struct Res { double grEnd, rmsEnd, vuEnd, peakEnd, maxJump; bool nan; };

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
  Res r{0, 0, 0, 0, 0, false};
  double prev = 0;
  for (unsigned b = 0; b < nblk; ++b) {
    sg.fill(iL.data(), iR.data(), N);
    d.process(inp, outp, N, 2, p);
    double pk = 0;
    for (unsigned i = 0; i < N; ++i) {
      double dj = std::fabs(outp[0][i] - prev); prev = outp[0][i];
      if (dj > r.maxJump) r.maxJump = dj;
      if (std::fabs(outp[0][i]) > pk) pk = std::fabs(outp[0][i]);
      if (std::isnan(outp[0][i]) || std::isnan(outp[1][i])) r.nan = true;
    }
    r.peakEnd = pk;                      // pico del ULTIMO bloque (silencio real)
  }
  r.grEnd = d.grDb(); r.rmsEnd = d.rmsDb(); r.vuEnd = d.vuDb();
  return r;
}

// --- utilidades de balistica del medidor (docs/VU-BALLISTICS.md) -----------
// Enciende una senoidal en onSec y la corta en cutSec; devuelve T99 de subida
// y de bajada (ms) y el sobretiro del paso, en % y dB. La aguja es LINEAL, asi
// que el 99% se mide en lineal (ref - 0.0865 dB).
struct MeterStep { double t99up = -1, t99dn = -1, osPct = 0, osDb = 0, refDb = -999; };
static MeterStep meterStep(double amp, double freq, double onSec, double cutSec,
                           const double p[P_N]) {
  dml::Dsp d; d.init(FS);
  const unsigned N = 64;
  std::vector<double> iL(N), iR(N), oL(N), oR(N);
  const double *inp[2] = {iL.data(), iR.data()};
  double *outp[2] = {oL.data(), oR.data()};
  std::vector<double> ts, vs;
  double ph = 0, t = 0;
  const double total = cutSec + 2.5;
  while (t < total) {
    for (unsigned i = 0; i < N; ++i) {
      double a = (t >= onSec && t < cutSec) ? amp : 0.0;
      double s = a * std::sin(ph); ph += 2 * M_PI * freq / FS; t += 1.0 / FS;
      iL[i] = s; iR[i] = s;
    }
    d.process(inp, outp, N, 2, p);
    ts.push_back(t); vs.push_back(d.vuDb());
  }
  MeterStep m;
  size_t iOn = 0, iCut = 0;
  while (iOn < ts.size() && ts[iOn] < onSec) ++iOn;
  while (iCut < ts.size() && ts[iCut] < cutSec) ++iCut;
  if (iCut >= vs.size() || iCut <= iOn + 4) return m;
  m.refDb = vs[iCut - 1];                       // valor asentado justo antes del corte
  double peak = -1e9;
  for (size_t i = iOn; i < iCut; ++i) if (vs[i] > peak) peak = vs[i];
  m.osDb = peak - m.refDb;
  m.osPct = (std::pow(10.0, m.osDb / 20.0) - 1.0) * 100.0;
  const double t99lin = m.refDb - 0.0865;       // 99% del paso, en dB
  for (size_t i = iOn; i < iCut; ++i)
    if (vs[i] >= t99lin) { m.t99up = (ts[i] - onSec) * 1000.0; break; }
  for (size_t i = iCut; i < vs.size(); ++i)
    if (vs[i] <= m.refDb - 40.0) { m.t99dn = (ts[i] - cutSec) * 1000.0; break; }
  return m;
}

// "Integration time" de norma: duracion de un burst de 5 kHz que hace la
// aguja leer 2 dB por debajo de la lectura en regimen de la misma senal
// continua (definicion IEC 60268-10, via IEC/Wikipedia: al VU le salen ~165 ms).
static double meterIntegMs(double amp, const double p[P_N]) {
  dml::Dsp d0; d0.init(FS);
  auto peakFor = [&](double durMs) {
    dml::Dsp d; d.init(FS);
    const unsigned N = 64;
    std::vector<double> iL(N), iR(N), oL(N), oR(N);
    const double *inp[2] = {iL.data(), iR.data()};
    double *outp[2] = {oL.data(), oR.data()};
    double ph = 0, t = 0, pk = -1e9;
    while (t < 1.2) {
      for (unsigned i = 0; i < N; ++i) {
        double a = (t < durMs * 1e-3) ? amp : 0.0;
        double s = a * std::sin(ph); ph += 2 * M_PI * 5000.0 / FS; t += 1.0 / FS;
        iL[i] = s; iR[i] = s;
      }
      d.process(inp, outp, N, 2, p);
      if (d.vuDb() > pk) pk = d.vuDb();
    }
    return pk;
  };
  double ref = peakFor(1e9);                    // burst interminable = regimen
  double lo = 0.0, hi = 700.0;
  for (int it = 0; it < 26; ++it) {
    double mid = 0.5 * (lo + hi);
    if (peakFor(mid) <= ref - 2.0) lo = mid; else hi = mid;
  }
  (void)d0;
  return hi;
}

// pico/lineal -> dB (Res::peakEnd y similares del harness son LINEALES)
static double lin2db_(double v) { return 20 * std::log10(v > 1e-12 ? v : 1e-12); }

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
  //
  // PUNTO DE OPERACION FIJO (15-dic): la calibracion de niveles puso el drive
  // del INPUT en 5,5 dB/dial (antes 2,0 [INGAIN]), o sea el viejo "dial 8 =
  // +6 dB de drive" hoy es dial 5 + 6/5,5 = 6,09. Los checks de TIEMPOS van
  // con el DRIVE constante: las tablas de tau son por DIAL y el nivel solo
  // cambia la profundidad de GR y, con ella, el reparto rapida/lenta (que es
  // lo que se quiere medir aparte, check 11 abajo).
  const double IN6DB = 6.09;
  {
    auto tau63Us = [&](double dial) {   // paso 20: acepta dial fraccionario
      dml::Dsp d; d.init(FS);
      double q[P_N]; setDefaults(q);
      q[P_INPUT] = IN6DB; q[P_ATTACK] = dial; q[P_RELEASE] = 7;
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
          // 15-dic: 0.3 -> 0.6. Al subir la ancla ABSOLUTA del lazo 6 dB
          // (DML_THR -20 -> -14, curva Urei), para medir el MISMO punto de
          // trabajo (sobre-impulso ~15,5 dB sobre el umbral con drive +6 dB)
          // el tono tiene que subir 6 dB. Las tablas de tau no se tocan.
          iL[0] = (t > t0 ? 0.6 : 0.0) * std::sin(ph);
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
    // Paso 20 (post-v0.2.0): CONTINUIDAD entre cifras. Antes escalonaba: el
    // DSP redondeaba a entero y la tabla de 7 puntos se indexaba sin
    // interpolar (dial 3.5 == dial 3). tau(3.5) tiene que caer ESTRICTAMENTE
    // entre tau(3) y tau(4), separada >8% de cada ancla (fallo detectado por
    // analisis con Chirimbolo: GUI continua vs respuesta escalonada).
    double a3 = tau63Us(3), a35 = tau63Us(3.5), a4 = tau63Us(4);
    printf("    (attack continuo: tau63 at3=%.0f at3.5=%.0f at4=%.0f us)\n", a3, a35, a4);
    CHECK(a35 < a3 * 0.92 && a35 > a4 * 1.08,
          "attack dial 3.5: tau estrictamente entre 3 y 4 (continuo, no escalonado)");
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
    auto relT63 = [&](double dial) {   // paso 20: acepta dial fraccionario
      dml::Dsp d; d.init(FS);
      double q[P_N]; setDefaults(q);
      q[P_INPUT] = IN6DB; q[P_ATTACK] = 7; q[P_RELEASE] = dial;
      const double t0 = 0.05, tOff = t0 + 0.110;
      std::vector<double> iL(1), oL(1), oR(1);
      const double *inp[2] = {iL.data(), iL.data()};
      double *outp[2] = {oL.data(), oR.data()};
      double ph = M_PI / 2.0, gPrev = 0, tPrev = 0, g0 = 0, t63 = -1;
      bool got0 = false;
      for (unsigned n = 0; (double)n / FS < tOff + 12.0; ++n) {
        double t = (n + 1) / FS;
        iL[0] = (t > t0 && t <= tOff) ? 0.6 * std::sin(ph) : 0.0;  // 15-dic: 0.3->0.6, mismo punto de trabajo (ver check 8b)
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
    // Paso 20 (post-v0.2.0): CONTINUIDAD entre cifras (tabla DML_RELTAB
    // interpolada en log). t63(4.5) estrictamente entre t63(4) y t63(5).
    double r4 = relT63(4), r45 = relT63(4.5), r5 = relT63(5);
    printf("    (release continuo: t63 re4=%.0f re4.5=%.0f re5=%.0f ms)\n", r4, r45, r5);
    CHECK(r45 < r4 * 0.92 && r45 > r5 * 1.08,
          "release dial 4.5: tau estrictamente entre 4 y 5 (continuo, no escalonado)");
    CHECK(r4 > r5, "release: t63(4) > t63(5) (monotono)");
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

  // 20) medidor all-in [videos del usuario 15-dic + ACCESS "swing wildly and
  //     often rest at maximum" + UAD "behave strangely... normal"]: el all-in
  //     mete un voltaje extra en el galvanometro -> la aguja se desplaza a la
  //     DERECHA: en reposo se CLAVA a la derecha (por encima del 0 VU; el
  //     layout la clampa en el +3, fin de la banda roja) y con audio lee
  //     varios dB mas a la derecha que la GR real. CORREGIDO 15-dic (2): el
  //     +8 de v0.2.0 (y el "20" de esa misma mañana) desviaban AL REVES.
  {
    dml::Dsp d; d.init(FS);
    setDefaults(p); p[P_INPUT] = 6; p[P_ATTACK] = 3; p[P_RELEASE] = 5;
    p[P_RATIO4] = p[P_RATIO8] = p[P_RATIO12] = p[P_RATIO20] = 1;
    SigGen sg; sg.amp = 0.25;
    Res r = run(d, p, sg, 1.5);
    double cv = d.grDb(), needle = d.grMeterDb();
    printf("    (all-in medidor: GR real=%.1f dB, lectura aguja=%.1f dB; desvio derecha = lectura menor)\n", cv, needle);
    CHECK(needle < cv - 4.0,
          "all-in: lectura desplazada a la DERECHA (aguja por encima de la GR real)");
    // en reposo (sin señal) clavada a la derecha: lectura = -DML_ALLINMTR (-8)
    dml::Dsp d2; d2.init(FS);
    setDefaults(p); p[P_INPUT] = 6;
    p[P_RATIO4] = p[P_RATIO8] = p[P_RATIO12] = p[P_RATIO20] = 1;
    SigGen sg0; sg0.amp = 0.0;
    run(d2, p, sg0, 1.5);
    printf("    (all-in sin señal: lectura=%.1f dB -> clavada a la derecha, >=+3 en el layout)\n", d2.grMeterDb());
    CHECK(d2.grMeterDb() < -7.5,
          "all-in sin señal: aguja clavada a la derecha (lectura <= -7.5)");
    // sanidad: fuera del all-in la aguja vuelve a 0 (0 VU, sin sesgo)
    dml::Dsp d3; d3.init(FS);
    setDefaults(p); p[P_INPUT] = 6;   // solo el 4 dentro = modo normal
    run(d3, p, sg0, 1.5);
    CHECK(d3.grMeterDb() > -0.5 && d3.grMeterDb() < 0.5,
          "fuera del all-in: aguja en 0 (0 VU, sin sesgo)");
  }

  // 20c) REGLA DE COMBINACIONES (DECISION USUARIO 16-dic): pulsar DOS o MAS
  //      botones de ratio, sean cuales sean, = ALL BUTTONS IN (el DSP convierte
  //      la mascara a los 4: dml_ratio_snap en params.h). No hay oferta de
  //      ratios intermedias. Se comprueba que 4+20 y 8+12 dan EXACTAMENTE lo
  //      mismo que los 4 (misma GR y misma distorsion) y que UN boton seguido
  //      sigue siendo su modo normal. La retirada de la hipotesis "max-ratio"
  //      es reversible con DML_SNAPALL=0 (entonces 4+20 = 20:1 solo).
  {
    struct Comb { double gr, thd; };
    auto combo = [&](int b4, int b8, int b12, int b20) {
      dml::Dsp d; d.init(FS);
      setDefaults(p);
      p[P_RATIO4] = b4; p[P_RATIO8] = b8; p[P_RATIO12] = b12; p[P_RATIO20] = b20;
      p[P_INPUT] = 6; p[P_ATTACK] = 7; p[P_RELEASE] = 5;
      std::vector<double> y = capture(d, p, 0.25, 100.0, 3.0);
      return Comb{ d.grDb(), thdOf(y, 100.0, FS) };
    };
    Comb all = combo(1, 1, 1, 1), c420 = combo(1, 0, 0, 1),
         c812 = combo(0, 0, 1, 1), s20 = combo(0, 0, 0, 1);
    printf("    (combinaciones: all-in GR=%.2f THD=%.1f%% | 4+20 GR=%.2f THD=%.1f%%"
           " | 8+12 GR=%.2f THD=%.1f%% | 20 solo GR=%.2f THD=%.1f%%)\n",
           all.gr, all.thd * 100, c420.gr, c420.thd * 100,
           c812.gr, c812.thd * 100, s20.gr, s20.thd * 100);
    CHECK(std::fabs(c420.gr - all.gr) < 0.05 && std::fabs(c420.thd - all.thd) < 0.01,
          "combinacion 4+20 = all-in (misma GR y THD que los 4 botones)");
    CHECK(std::fabs(c812.gr - all.gr) < 0.05 && std::fabs(c812.thd - all.thd) < 0.01,
          "combinacion 8+12 = all-in");
    CHECK(std::fabs(s20.gr - all.gr) > 0.2 || s20.thd < 0.5 * all.thd,
          "un boton seguido NO es all-in (20:1 conserva su modo)");
  }

  // 22a) taper log del INPUT: al minimo, atenuacion FUERTE pero NO silencio
  //      (decision usuario 15-dic, revierte el "-inf" que se asumio el 14-dic).
  //      Suelo DML_INFLOOR = -48 dB, del dato de experiencia del usuario ("al
  //      minimo baja unos 45 a 50 dB") y de que la entrada es un atenuador
  //      PASIVO puente-T de 600 Ω [MANUAL Specifications]: cortocircuitado, no
  //      abierto. El OUTPUT si conserva -inf (check 22b abajo).
  {
    dml::Dsp d; d.init(FS);
    setDefaults(p); p[P_INPUT] = 0;
    SigGen sg; sg.amp = 0.5;                     // -6 dBFS de entrada (pico)
    Res r = run(d, p, sg, 0.5);
    // ganancia por PICOS: con senoidal pura es exacta (la RMS del harness cae
    // a mitad de periodo y se va ~1 dB; y comparar pico-in con RMS-out suma
    // otros 3,01 dB: error medido en probe_levels 15-dic)
    double g = 20 * std::log10(r.peakEnd / 0.5);
    printf("    (INPUT 0: pico final %.3g, RMS %.1f dB, ganancia por pico %.1f dB)\n",
           r.peakEnd, r.rmsEnd, g);
    CHECK(g > -48.6 && g < -47.4, "INPUT 0: -48 dB exactos (suelo, no silencio)");
    CHECK(r.peakEnd > 1e-6, "INPUT 0: sigue pasando señal");
    all = all && !r.nan;
  }
  // 22b) OUTPUT=0 = silencio (make-up pot, mismo taper)
  {
    dml::Dsp d; d.init(FS);
    setDefaults(p); p[P_OUTPUT] = 0;
    SigGen sg; sg.amp = 0.5;
    Res r = run(d, p, sg, 0.5);
    printf("    (OUTPUT 0: pico final %.3g, RMS %.1f dB)\n", r.peakEnd, r.rmsEnd);
    CHECK(r.peakEnd < 1e-9, "OUTPUT 0: silencio (-inf)");
    all = all && !r.nan;
  }

  // 21) BALISTICA DE NORMA (docs/VU-BALLISTICS.md). IEC 60268-17 / IEEE 152 /
  //     ASA C16.5 [SVI-QA][FIDLER][WIKI-VU]: la aguja llega al 99% del paso en
  //     300 ms +/-10% (270..330), con sobretiro 1.0-1.5% (0.084..0.126 dB) y el
  //     MISMO tiempo en la BAJADA. Con f0=2.1 Hz y zeta=0.82 (DML_VUF0/DML_VUZ).
  {
    setDefaults(p); p[P_RATIO4] = 0;          // ratio 0: paso limpio de nivel
    MeterStep m = meterStep(0.3, 1000.0, 0.1, 1.6, p);
    printf("    (VU paso 1 kHz: T99 subida=%.0f ms, sobretiro=%.2f%% (%.3f dB), T99 bajada=%.0f ms, ref=%.1f dB)\n",
           m.t99up, m.osPct, m.osDb, m.t99dn, m.refDb);
    CHECK(m.t99up >= 270.0 && m.t99up <= 330.0, "VU: T99 de subida 270..330 ms (norma 300 +/-10%)");
    CHECK(m.osPct >= 0.95 && m.osPct <= 1.55, "VU: sobretiro 1.0..1.5% (norma)");
    CHECK(m.osDb >= 0.078 && m.osDb <= 0.135, "VU: sobretiro 0.08..0.13 dB (norma)");
    CHECK(m.t99dn >= 270.0 && m.t99dn <= 330.0, "VU: T99 de BAJADA igual que la subida (norma)");
  }

  // 21b) "integration time" de norma: burst de 5 kHz que lee 2 dB bajo el
  //      regimen. A la tabla ITU-T J.15/Wikipedia le salen ~165 ms para el VU
  //      (5 ms para un PPM Type I). Validacion cruzada del resonador f0=2.1 Hz.
  {
    setDefaults(p); p[P_RATIO4] = 0;
    double ig = meterIntegMs(0.3, p);
    printf("    (integration time -2 dB a 5 kHz: %.0f ms; norma VU ~165 ms)\n", ig);
    CHECK(ig >= 130.0 && ig <= 200.0, "VU: integration time 130..200 ms (VU ~165, no PPM)");
  }

  // 21c) CALIBRACION 0 VU: el TONO DE PRUEBA de 1 kHz cuyo nivel (PICO, como lo
  //      da el generador de la DAW) este en DML_VUREF = -18 dBFS debe leer
  //      0.0 VU. Convencion pico == RMS del usuario (16-dic): ver check 21e.
  //      El factor de forma del VU (2/pi = -0,92 dB [SVI-QA]) se sigue
  //      llevando al normalizar contra el pico de 0 VU (vuGain_).
  {
    setDefaults(p); p[P_RATIO4] = 0; p[P_METER] = 2;   // modo +4
    double amp = 0.2;
    dml::Dsp d; d.init(FS);
    for (int it = 0; it < 4; ++it) {        // afinar el PICO de salida a -18 dBFS
      SigGen sg; sg.amp = amp; sg.freq = 1000.0;
      Res r = run(d, p, sg, 2.0);
      // OJO: Res::peakEnd es LINEAL (no dB). Usarlo como dB en el ajuste hizo
      // que el nivel convergiera a -66 dBFS: error de unidades 16-dic.
      amp *= std::pow(10.0, (-18.0 - lin2db_(r.peakEnd)) / 20.0);
    }
    SigGen sg; sg.amp = amp; sg.freq = 1000.0;
    Res r = run(d, p, sg, 2.0);
    printf("    (tono %.2f dBFS pico / %.2f dBFS RMS -> aguja %.2f VU  [0 VU = -18 dBFS pico; P_VU=%.2f dBu])\n",
           lin2db_(r.peakEnd), r.rmsEnd, r.vuEnd, r.vuEnd + 4.0);
    CHECK(std::fabs(r.vuEnd) < 0.30, "VU: 0.00 VU exacto con el tono de referencia (-18 dBFS pico)");
    CHECK(std::fabs(r.vuEnd - (lin2db_(r.peakEnd) + 18.0)) < 0.30, "VU: lectura = dBFS(pico) + 18");
    all = all && !r.nan;
  }

  // 21e) CONVENCION DEL CERO (DECISION USUARIO 16-dic; revierte la RMS estricta
  //      del 15-dic). El proyecto toma el nivel del TONO DE PRUEBA como
  //      pico == RMS: un tono de -18 dBFS (el que da REAPER) CLAVA la aguja en
  //      0,0 VU. Consecuencia asumida por el usuario: la aguja lee ~3,01 dB por
  //      ENCIMA del RMS verdadero del tono (un VU estricto -como el del aparato,
  //      que se alinea con voltimetro de CA: 0 VU = +4 dBu = 1,23 V RMS- leeria
  //      3 dB mas abajo con el mismo tono). Si alguien vuelve atras sin tocar
  //      codigo: DML_VUREF=-21. Y ojo: con esta convencion el techo del limiter
  //      de las curvas Urei (+3,7 dBu) se lee ~+2,7 VU, no -0,3 VU.
  {
    dml::Dsp d; d.init(FS);
    setDefaults(p); p[P_RATIO4] = 0; p[P_METER] = 2;      // lazo OFF, modo +4
    SigGen sg; sg.amp = 0.12589; sg.freq = 1000.0;        // tono a -18 dBFS (pico)
    Res r = run(d, p, sg, 3.0);
    printf("    (tono -18 dBFS pico / RMS %.2f dBFS -> aguja %.2f VU)\n", r.rmsEnd, r.vuEnd);
    CHECK(r.vuEnd > -0.45 && r.vuEnd < 0.45, "cero del VU: tono de -18 dBFS (pico) lee 0,0 VU");
    dml::Dsp d2; d2.init(FS);
    SigGen sg2; sg2.amp = 0.17783; sg2.freq = 1000.0;     // RMS -18 dBFS (pico -15)
    Res r2 = run(d2, p, sg2, 3.0);
    printf("    (tono con RMS -18,0 dBFS = pico -15 -> aguja %.2f VU: +3 sobre el RMS)\n", r2.vuEnd);
    CHECK(r2.vuEnd > 2.5 && r2.vuEnd < 3.6, "cero del VU: la aguja lee +3 dB sobre el RMS verdadero");
    all = all && !r.nan && !r2.nan;
  }

  // 21d) ZONA MUERTA del rectificador (replicada 15-dic a pedido del usuario):
  //      por debajo del umbral el oxido de cobre conduce poco [WIKI-VU], asi
  //      que el medidor lee BAJO en niveles bajos. Default DML_VUTH/VUTHK a
  //      -40/-40 -> ~2 dB de caida en -20 VU y clavado hacia -35 dB.
  {
    setDefaults(p); p[P_RATIO4] = 0;
    auto vuAt = [&](double amp) {
      dml::Dsp d; d.init(FS);
      SigGen sg; sg.amp = amp; sg.freq = 1000.0;
      Res r = run(d, p, sg, 2.5);
      // .second = PICO del tono en dB (peakEnd del harness es LINEAL)
      return std::make_pair(r.vuEnd, lin2db_(r.peakEnd));
    };
    // nivel de referencia (0 VU = tono a -18 dBFS DE PICO, convencion 16-dic) y
    // 20 / 30 dB por debajo
    double amp = 0.2;
    for (int it = 0; it < 4; ++it) {
      dml::Dsp d; d.init(FS);
      SigGen sg; sg.amp = amp; Res r = run(d, p, sg, 2.0);
      amp *= std::pow(10.0, (-18.0 - lin2db_(r.peakEnd)) / 20.0);
    }
    std::pair<double,double> a20 = vuAt(amp / 10.0), a30 = vuAt(amp / 31.623);
    double lin20 = a20.second + 18.0, lin30 = a30.second + 18.0;   // lectura ideal = pico + 18
    printf("    (zona muerta: -20 dB leen %.1f VU (ideal %.1f, caida %.2f dB); -30 dB leen %.1f VU (ideal %.1f))\n",
           a20.first, lin20, a20.first - lin20, a30.first, lin30);
    CHECK(a20.first - lin20 < -0.8 && a20.first - lin20 > -5.0,
          "zona muerta: caida de 0.8..5 dB a -20 dB de 0 VU");
    CHECK(a30.first < lin30 - 5.0, "zona muerta: a -30 dB lee mucho mas abajo (clavado)");
  }

  // 22) AGUJA GR: misma balistica que el VU (un solo galvanometro [MANUAL (6)])
  //     y detras de la CV del lazo; la CV sube en ~1 ms, la aguja tarda ~300 ms.
  {
    dml::Dsp d; d.init(FS);
    setDefaults(p); p[P_INPUT] = 8; p[P_ATTACK] = 7; p[P_RELEASE] = 7;
    SigGen sg; sg.amp = 0.0; sg.amp2 = 0.3; sg.atSec = 0.05;
    const unsigned N = 64;
    std::vector<double> iL(N), iR(N), oL(N), oR(N);
    const double *inp[2] = {iL.data(), iR.data()}; double *outp[2] = {oL.data(), oR.data()};
    bool lagged = false; double t63 = -1;
    for (unsigned b = 0; b < (unsigned)(0.8 * FS / N); ++b) {
      sg.fill(iL.data(), iR.data(), N);
      d.process(inp, outp, N, 2, p);
      double t = (b + 1) * (double)N / FS;
      if (t > 0.0515 && t < 0.0565 && d.grDb() > 3.0 && d.grMeterDb() < 0.7 * d.grDb())
        lagged = true;   // CV ya alta, aguja aun detras
      if (t63 < 0 && d.grDb() > 1.0 && d.grMeterDb() >= 0.63 * d.grDb()) t63 = t - 0.05;
    }
    printf("    (GR: CV=%.2f dB, aguja=%.2f dB al asentarse; aguja alcanza 63%% a los %.0f ms)\n",
           d.grDb(), d.grMeterDb(), t63 * 1000.0);
    CHECK(lagged, "GR: la aguja va detras de la CV (balistica del galvanometro)");
    CHECK(t63 > 0.10 && t63 < 0.45, "GR: inercia de la aguja en 100..450 ms (misma balistica VU)");
    CHECK(std::fabs(d.grMeterDb() - d.grDb()) < 0.5, "GR: la aguja asienta sobre la CV (1:1 dB)");
  }

  // 22b) DIRECCION y ESCALA de la aguja (layout.h needleAngle) — el fallo de
  //      fidelidad que corrigimos 15-dic: en el aparato la aguja ARRANCA EN 0
  //      VU y CAE al comprimir [UREI 4.6 "deflects downscale"], y 1 dB de GR =
  //      1 division VU [UREI 5.3.3 / AXT / MASON: 10 dB de GR -> -10 VU].
  {
    double a0   = needleAngle(0, 0.0, 0.0);    // GR mode, sin GR
    double a10  = needleAngle(0, 0.0, 10.0);   // GR mode, 10 dB de GR
    double a20  = needleAngle(0, 0.0, 25.0);   // mas de 20 dB: clavada al final
    double u0   = needleAngle(2, 4.0, 0.0);    // modo +4 con 0 VU = +4 dBu
    double u10  = needleAngle(2, -6.0, 0.0);   // modo +4: -10 VU
    double m8   = needleAngle(1, 4.0, 0.0);    // modo +8 con la MISMA salida
    double off  = needleAngle(3, 4.0, 0.0);
    printf("    (angulos: GR 0=%.1f GR10=%.1f GR25=%.1f | +4:0VU=%.1f -10VU=%.1f | +8 misma señal=%.1f | OFF=%.1f)\n",
           a0, a10, a20, u0, u10, m8, off);
    CHECK(std::fabs(a0 - u0) < 1e-9, "GR sin senal = 0 VU (corriente quiescente [UREI 4.6])");
    CHECK(a10 < a0 - 15.0, "GR: la aguja CAE (downscale) al comprimir [UREI 4.6]");
    CHECK(std::fabs(a10 - u10) < 1e-9, "10 dB de GR leen -10 VU (calibracion 1:1 [UREI 5.3.3])");
    CHECK(a20 <= a10 + 1e-9, "GR > 20 dB: aguja clavada bajo el -20 (final de escala)");
    // "Push the +8 meter switch: the VU indication drops by 4 dB; the actual
    // output level will not change" [UREI 3.3.1]. O sea: la MISMA senal en +8
    // cae 4 divisiones VU = el angulo de +8 con X dBu es el de +4 con X-4 dBu.
    CHECK(std::fabs(needleAngle(1, 4.0, 0.0) - needleAngle(2, 0.0, 0.0)) < 1e-9,
          "+8 = +4 desplazado 4 dB (misma senal lee 4 dB mas abajo [UREI 3.3.1])");
    CHECK(std::fabs(needleAngle(1, 8.0, 0.0) - u0) < 1e-9, "+8: 0 VU = +8 dBu [MANUAL (7)]");
    CHECK(std::fabs(u0 - 15.0) < 0.2, "0 VU cae en el tick 15 deg de la placa");
    CHECK(off < a0, "OFF = aparcada bajo -20 (tope mecanico, sin corriente)");
  }

  printf("%s\n", fails ? "RESULTADO: FALLOS" : "RESULTADO: TODO OK");
  return fails ? 1 : 0;
}
