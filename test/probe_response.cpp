// test/probe_response.cpp — paso 14: tablas GR/nivel vs ratio (verdad de
// campo del modelo v2). Usa src/dsp.h directamente. No es bateria: imprime
// tablas y solo falla (exit!=1) si se rompe una INVARIANTE estructural
// (monotonicidad, umbral creciente con el ratio, pendiente ~1/eff).
// Verdad de campo de magnitudes: esto, no la memoria.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
#include "params.h"
#include "dsp.h"

static const double FS = 44100.0;

// estado estable con tono de amp/freq: (GR cruda, RMS-out en dBFS-rel)
static void steady(const double p[P_N], double amp, double freq,
                   double &grOut, double &rmsOut) {
  dml::Dsp d; d.init(FS);
  const unsigned N = 256;
  std::vector<double> iL(N), oL(N), oR(N);
  const double *inp[2] = {iL.data(), iL.data()};
  double *outp[2] = {oL.data(), oR.data()};
  double ph = 0;
  unsigned nb = (unsigned)(0.8 * FS / N);
  for (unsigned b = 0; b < nb; ++b) {
    for (unsigned i = 0; i < N; ++i) {
      iL[i] = amp * std::sin(ph); ph += 2 * M_PI * freq / FS;
    }
    d.process(inp, outp, N, 2, p);
  }
  grOut = d.grDb();
  rmsOut = d.rmsDb();   // RMS VERDADERO: la aguja del medidor ya no vale como
                        // medida de nivel (balistica 300 ms + zona muerta)
}

int main() {
  printf("== probe_response (sr=%.0f, 1 kHz, INPUT=5 OUTPUT=5 AT=3 RE=5) ==\n", FS);
  double p[P_N];
  for (int i = 0; i < P_N; ++i) p[i] = dml_default(i);
  // tiempos FIJOS AT=3 RE=5 (lo que dice el encabezado de arriba): el probe
  // mide invariantes del modelo, no la politica de defaults de la UI (que
  // 14-dic paso a 4/4 "a las 12 h" y movia las pendientes si heredara el default)
  p[P_ATTACK] = 3; p[P_RELEASE] = 5;

  const double amps[] = {0.0032, 0.01, 0.032, 0.1, 0.18, 0.32, 0.57, 1.0, 1.8};
  const int masks[] = {4, 8, 16, 32, 60};
  const char *names[] = {"r4", "r8", "r12", "r20", "allin"};
  const double effs[] = {5.1, 8.2, 11.5, 20.5, 16.5};

  // tabla GR: filas = nivel dBFS de entrada, columnas = basculante
  printf("\nGR (dB, CV cruda) por nivel de entrada x ratio:\n  nivel ");
  for (int c = 0; c < 5; ++c) printf("%7s", names[c]);
  printf("\n");
  double gr[9][5];
  for (int r = 0; r < 9; ++r) {
    printf("%7.1f", 20 * std::log10(amps[r]));
    for (int c = 0; c < 5; ++c) {
      p[P_RATIO4] = (masks[c] & 4) ? 1 : 0;
      p[P_RATIO8] = (masks[c] & 8) ? 1 : 0;
      p[P_RATIO12] = (masks[c] & 16) ? 1 : 0;
      p[P_RATIO20] = (masks[c] & 32) ? 1 : 0;
      double grv, rms; steady(p, amps[r], 1000.0, grv, rms);
      gr[r][c] = grv;
      printf("%7.2f", grv);
    }
    printf("\n");
  }

  int fails = 0;
  // invariante 1: GR monotonica con el nivel en cada ratio
  for (int c = 0; c < 5; ++c)
    for (int r = 1; r < 9; ++r)
      if (gr[r][c] < gr[r - 1][c] - 1e-6) {
        printf("FALLO: GR no monotona (ratio %s, fila %d)\n", names[c], r);
        ++fails;
      }
  // invariante 2: a nivel alto, mas ratio = GR igual o mayor y salida mas
  // baja (Fig.1 UREI 1989: a input -10 la salida cae de +3.4 (r4) a +2.7
  // (r20) [RESEARCH §6]). Con el thrPerOct viejo (3 dB/oct) la GR de r20
  // quedaba por DEBAJO de r4: este probe lo detecto y recalibro DML_THROCT.
  for (int r = 6; r < 9; ++r)
    if (gr[r][3] < gr[r][0] - 1e-6) {
      printf("FALLO: r20 da menos GR que r4 (nivel %.1f)\n", 20 * std::log10(amps[r]));
      ++fails;
    }

  // pendientes locales en la zona profunda (-16..-3 dBFS de entrada) y
  // comparacion con 1/eff [MASON §9]
  printf("\nPendiente local dB/dB (entrada -16..-3 dBFS) y objetivo 1/eff:\n");
  for (int c = 0; c < 4; ++c) {
    p[P_RATIO4] = (masks[c] & 4) ? 1 : 0;
    p[P_RATIO8] = (masks[c] & 8) ? 1 : 0;
    p[P_RATIO12] = (masks[c] & 16) ? 1 : 0;
    p[P_RATIO20] = (masks[c] & 32) ? 1 : 0;
    double grA, rmsA, grB, rmsB;
    steady(p, 0.16, 1000.0, grA, rmsA);    // -16 dBFS
    steady(p, 0.708, 1000.0, grB, rmsB);   // -3 dBFS
    double slope = (rmsB - rmsA) / (20 * std::log10(0.708 / 0.16));
    double want = 1.0 / effs[c];
    printf("  %-4s: medida %.3f   1/eff=%.3f   (rodilla: la medida sube por encima)\n",
           names[c], slope, want);
    if (slope < want * 0.6 || slope > 1.8) {
      printf("  FALLO: pendiente fuera de banda razonable\n");
      ++fails;
    }
  }

  // tabla INPUT: dial 0..10 a nivel fijo -10 dBFS (GR debe crecer ~2 dB/dial
  // de umbral; hipotesis del mapa "2 dB/dial" [RESEARCH: pendiente absoluta
  // del dial es suposicion])
  printf("\nGR vs dial INPUT (nivel -10 dBFS, ratio 4):\n  dial  ");
  for (int dial = 0; dial <= 10; ++dial) printf("%6d", dial);
  printf("\n  GR    ");
  double prev = -1;
  for (int dial = 0; dial <= 10; ++dial) {
    for (int i = 0; i < P_N; ++i) p[i] = dml_default(i);
    p[P_ATTACK] = 3; p[P_RELEASE] = 5;   // idem: tiempos fijos del probe
    p[P_INPUT] = dial;
    double grv, rms; steady(p, 0.316, 1000.0, grv, rms);
    printf("%6.2f", grv);
    if (grv < prev - 1e-6) { printf("FALLO GR(INPUT) no monotona\n"); ++fails; }
    prev = grv;
  }
  printf("\n");

  printf("\n%s\n", fails ? "RESULTADO: FALLOS" : "RESULTADO: TODO OK");
  return fails ? 1 : 0;
}
