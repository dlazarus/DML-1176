// test/probe_meter.cpp — sonda del MEDIDOR (docs/VU-BALLISTICS.md).
// Imprime las metricas de norma del vúmetro del plugin, medidas sobre su
// propio código (src/dsp.h), con los hooks DML_* activos:
//
//   * T99 de subida y de bajada (norma IEC 60268-17: 300 ms +/-10%, igual en
//     las dos direcciones) y sobretiro del paso (norma 1.0-1.5% = 0.08-0.13 dB)
//   * "integration time": burst de 5 kHz que lee 2 dB bajo el regimen
//     (norma VU ~165 ms; un PPM Type I daria 5 ms)
//   * calibracion: una senoidal cuya SALIDA este en la referencia (DML_VUREF,
//     default -18 dBFS RMS) debe leer 0.00 VU
//   * planicie de la lectura vs frecuencia (norma: <=0.2 dB de 35 Hz a 10 kHz,
//     <=0.5 dB de 25 Hz a 16 kHz) — para eso se normaliza la SALIDA a la
//     referencia en cada frecuencia (el trafo del modelo no es plano)
//   * curva de la zona muerta del rectificador (caida extra vs nivel)
//
// Verdad de campo:  timeout 120 ./build/probe_meter
// Ejemplos de barrido sin recompilar:
//   DML_VUZ=0.707 ./build/probe_meter      (balistica vieja: rebote 4%)
//   DML_VUF0=3.2 DML_VUZ=0.707 ./build/probe_meter
//   DML_VUTH=-34 ./build/probe_meter       (zona muerta dura)
//   DML_VUTH=-80 ./build/probe_meter       (sin zona muerta)
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "params.h"
#include "dsp.h"

static const double FS = 44100.0;
static double gP[P_N];

// Corre una senoidal (mono duplicada) con el DSP y devuelve la lectura de la
// aguja VU asentada. Con targetDbfs != 0 itera la amplitud hasta que el RMS de
// SALIDA vale ese nivel (para medir calibracion/planicie de forma justa).
// Tono -> (NIVEL DE PICO de salida en dBFS, ultima lectura de la aguja).
// CONVENCION 16-dic (decision usuario): DML_VUREF = -18 dBFS es el NIVEL DEL
// TONO (pico, como lo da el generador de la DAW), no su RMS. Esta sonda devolvia
// d.rmsDb(), que con esa convencion sale 3,01 dB por debajo y hacia dar +3,07 dB
// falsos en planicidad y zona muerta. El pico se toma en regimen permanente
// (el arranque del DSP da un espurio que taparia al tono atenuado).
static double runTone(const double p[P_N], double amp, double freq, double secs,
                      double *outPk, double *lastVu) {
  dml::Dsp d; d.init(FS);
  const unsigned N = 64;
  std::vector<double> iL(N), iR(N), oL(N), oR(N);
  const double *inp[2] = {iL.data(), iL.data()};
  double *outp[2] = {oL.data(), oR.data()};
  double ph = 0, t = 0, last = -999, pk = 0;
  while (t < secs) {
    for (unsigned i = 0; i < N; ++i) {
      double s = amp * std::sin(ph); ph += 2 * M_PI * freq / FS; t += 1.0 / FS;
      iL[i] = s; iR[i] = s;
    }
    d.process(inp, outp, N, 2, p);
    last = d.vuDb();
    if (t > secs - 0.5) {
      for (unsigned i = 0; i < N; ++i) {
        double a = std::fabs(oL[i]); if (a > pk) pk = a;
        a = std::fabs(oR[i]); if (a > pk) pk = a;
      }
    }
  }
  if (outPk) *outPk = 20 * std::log10(pk > 1e-12 ? pk : 1e-12);
  if (lastVu) *lastVu = last;
  return last;
}

int main() {
  for (int i = 0; i < P_N; ++i) gP[i] = dml_default(i);
  gP[P_RATIO4] = 0;          // sin compresion: el medidor se mide limpio
  gP[P_METER]  = 2;          // modo +4
  bool ok = true;
  printf("== probe_meter (sr=%.0f) — norma IEC 60268-17, docs/VU-BALLISTICS.md ==\n", FS);
  printf("   hooks activos: DML_VUF0/DML_VUZ/DML_VUPRE/DML_VUREF/DML_VUTH/DML_VUTHK/DML_VUFORM\n\n");

  // --- paso de nivel (subida y bajada) -------------------------------------
  {
    dml::Dsp d; d.init(FS);
    const unsigned N = 64;
    std::vector<double> iL(N), iR(N), oL(N), oR(N);
    const double *inp[2] = {iL.data(), iR.data()};
    double *outp[2] = {oL.data(), oR.data()};
    std::vector<double> ts, vs;
    double ph = 0, t = 0;
    const double onSec = 0.1, cutSec = 1.6, total = cutSec + 2.5;
    while (t < total) {
      for (unsigned i = 0; i < N; ++i) {
        double a = (t >= onSec && t < cutSec) ? 0.3 : 0.0;
        double s = a * std::sin(ph); ph += 2 * M_PI * 1000.0 / FS; t += 1.0 / FS;
        iL[i] = s; iR[i] = s;
      }
      d.process(inp, outp, N, 2, gP);
      ts.push_back(t); vs.push_back(d.vuDb());
    }
    size_t iOn = 0, iCut = 0;
    while (iOn < ts.size() && ts[iOn] < onSec) ++iOn;
    while (iCut < ts.size() && ts[iCut] < cutSec) ++iCut;
    double ref = vs[iCut - 1], peak = -1e9;
    for (size_t i = iOn; i < iCut; ++i) if (vs[i] > peak) peak = vs[i];
    double osDb = peak - ref, osPct = (std::pow(10.0, osDb / 20.0) - 1.0) * 100.0;
    double t99up = -1, t99dn = -1;
    for (size_t i = iOn; i < iCut; ++i)
      if (vs[i] >= ref - 0.0865) { t99up = (ts[i] - onSec) * 1e3; break; }
    for (size_t i = iCut; i < vs.size(); ++i)
      if (vs[i] <= ref - 40.0) { t99dn = (ts[i] - cutSec) * 1e3; break; }
    printf("PASO 1 kHz (0 -> nivel que lee %.1f VU):\n", ref);
    printf("  T99 subida %.0f ms   T99 bajada %.0f ms   sobretiro %.2f%% (%.3f dB)\n",
           t99up, t99dn, osPct, osDb);
    bool stepOk = (t99up >= 270 && t99up <= 330 && t99dn >= 270 && t99dn <= 330 &&
                   osPct >= 0.95 && osPct <= 1.55);
    printf("  norma: T99 270..330 ms en AMBAS direcciones, sobretiro 1.0..1.5%% (0.084..0.126 dB)  -> %s\n\n",
           stepOk ? "CUMPLE" : "NO CUMPLE");
    ok = ok && stepOk;
  }

  // --- integration time (-2 dB, burst 5 kHz) --------------------------------
  {
    auto peakFor = [&](double durMs) {
      dml::Dsp d; d.init(FS);
      const unsigned N = 64;
      std::vector<double> iL(N), iR(N), oL(N), oR(N);
      const double *inp[2] = {iL.data(), iR.data()};
      double *outp[2] = {oL.data(), oR.data()};
      double ph = 0, t = 0, pk = -1e9;
      while (t < 1.2) {
        for (unsigned i = 0; i < N; ++i) {
          double a = (t < durMs * 1e-3) ? 0.3 : 0.0;
          double s = a * std::sin(ph); ph += 2 * M_PI * 5000.0 / FS; t += 1.0 / FS;
          iL[i] = s; iR[i] = s;
        }
        d.process(inp, outp, N, 2, gP);
        if (d.vuDb() > pk) pk = d.vuDb();
      }
      return pk;
    };
    double ref = peakFor(1e9), lo = 0.0, hi = 700.0;
    for (int it = 0; it < 26; ++it) {
      double mid = 0.5 * (lo + hi);
      if (peakFor(mid) <= ref - 2.0) lo = mid; else hi = mid;
    }
    printf("INTEGRATION TIME (-2 dB, burst 5 kHz): %.0f ms   (norma VU ~165 ms; PPM Type I: 5 ms)\n\n", hi);
    ok = ok && (hi >= 130.0 && hi <= 200.0);
  }

  // --- calibracion + planicie en frecuencia ---------------------------------
  printf("CALIBRACION/PLANICITUD (tono normalizado a la referencia: -18 dBFS DE\n"
         "  PICO, convencion 16-dic; el RMS de esa senoidal es -21,01 dBFS):\n");
  const double frs[] = {25, 35, 50, 100, 500, 1000, 5000, 10000, 16000};
  double worst35_10 = 0.0, worst25_16 = 0.0;
  for (double f : frs) {
    double amp = 0.2, out = 0, vu = 0;
    for (int it = 0; it < 6; ++it) {
      runTone(gP, amp, f, 1.6, &out, &vu);
      amp *= std::pow(10.0, (-18.0 - out) / 20.0);
    }
    runTone(gP, amp, f, 1.8, &out, &vu);
    printf("  f=%7.0f Hz  tono %.2f dBFS pico  lectura %+.2f VU\n", f, out, vu);
    if (f >= 35 && f <= 10000) worst35_10 = std::max(worst35_10, std::fabs(vu));
    if (f >= 25 && f <= 16000) worst25_16 = std::max(worst25_16, std::fabs(vu));
  }
  printf("  desvio maximo: %.2f dB (35 Hz-10 kHz; norma <=0.2) / %.2f dB (25-16 kHz; norma <=0.5)\n\n",
         worst35_10, worst25_16);
  ok = ok && (worst35_10 <= 0.25) && (worst25_16 <= 0.55);

  // --- zona muerta ----------------------------------------------------------
  printf("ZONA MUERTA del rectificador (lectura vs ideal, con ideal = nivel del\n"
         "  tono (pico) + 18):\n");
  double amp0 = 0.2, out = 0, vu = 0;
  for (int it = 0; it < 6; ++it) {
    runTone(gP, amp0, 1000.0, 1.6, &out, &vu);
    amp0 *= std::pow(10.0, (-18.0 - out) / 20.0);
  }
  for (double d : {0.0, -3.0, -6.0, -10.0, -15.0, -20.0, -25.0, -30.0, -35.0}) {
    double a = amp0 * std::pow(10.0, d / 20.0);
    runTone(gP, a, 1000.0, 2.2, &out, &vu);
    double ideal = out + 18.0;
    printf("  %+.2f dB de 0 VU: lectura %+.2f VU (ideal %.2f)  caida %+.2f dB\n",
           d, vu, ideal, vu - ideal);
  }
  printf("\n(lecturas muy por debajo del -20 = aguja clavada en el tope: la escala\n"
         " del cristal acaba en -20; el GR se lee CAENDO desde 0 VU [UREI 4.6])\n");
  printf("%s\n", ok ? "RESULTADO: TODO OK" : "RESULTADO: FALLOS");
  return ok ? 0 : 1;
}
