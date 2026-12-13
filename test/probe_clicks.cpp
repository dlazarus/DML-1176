// test/probe_clicks.cpp — paso 14: clics con cambios de params EN CALIENTE.
// La bateria dsp_test ya cubre bypass; aqui se barre INPUT/OUTPUT/ATTACK/
// RELEASE/RATIO/all-in/bypass durante audio caliente y se mide el PEOR salto
// entre muestras adyacentes. Un salto muy por encima del slew natural de la
// senal = clic audible. La inercia de la CV (DML_CVMS, paso 14) es la que
// limita los saltos del lazo cuando cambian umbral/ratio/OFF.
#include <cmath>
#include <cstdio>
#include <functional>
#include <vector>
#include "params.h"
#include "dsp.h"

static const double FS = 44100.0;

struct JumpMeas {
  double worst = 0.0;
  const char *worstName = "";
  double natural;   // slew natural de la senal de referencia
  void check(const char *name, dml::Dsp &d, double p[P_N],
             double amp, double freq, double secs,
             const std::function<void(double *, double)> &ev) {
    const unsigned N = 256;
    unsigned nb = (unsigned)(secs * FS / N);
    std::vector<double> iL(N), oL(N), oR(N);
    const double *inp[2] = {iL.data(), iL.data()};
    double *outp[2] = {oL.data(), oR.data()};
    double ph = 0, prev = 0, t = 0;
    for (unsigned b = 0; b < nb; ++b) {
      for (unsigned i = 0; i < N; ++i) {
        iL[i] = amp * std::sin(ph); ph += 2 * M_PI * freq / FS;
      }
      double t0 = t;
      ev(p, t);                       // evento a mitad de bloque
      d.process(inp, outp, N, 2, p);
      for (unsigned i = 0; i < N; ++i) {
        double dj = std::fabs(outp[0][i] - prev); prev = outp[0][i];
        if (dj > worst) { worst = dj; worstName = name; }
      }
      t = t0 + N / FS;
    }
    (void)natural;
  }
};

int main() {
  printf("== probe_clicks (sr=%.0f) ==\n", FS);
  int fails = 0;
  double p[P_N];
  auto base = [&]() {
    for (int i = 0; i < P_N; ++i) p[i] = dml_default(i);
    p[P_INPUT] = 7; p[P_ATTACK] = 3; p[P_RELEASE] = 5;
  };
  const double NAT = 2 * M_PI * 1000.0 * 0.5 / FS;   // slew 1 kHz a 0.5
  const double LIM = 0.35;                           // salto maximo admisible

  auto run = [&](const char *name, double amp, double freq, double secs,
                 const std::function<void(double *, double)> &ev) {
    dml::Dsp d; d.init(FS);
    base();
    JumpMeas jm; jm.natural = NAT;
    jm.check(name, d, p, amp, freq, secs, ev);
    printf("  %-22s peor salto %.4f (natural %.4f, limite %.2f)\n",
           name, jm.worst, NAT, LIM);
    if (jm.worst > LIM) { printf("  FALLO: posible clic en %s\n", name); ++fails; }
  };

  const double A = 0.5, F = 1000.0, S = 1.2;
  run("INPUT 5->10", A, F, S, [](double *p, double t) { if (t > 0.6) p[P_INPUT] = 10; });
  run("INPUT 10->0", A, F, S, [](double *p, double t) { if (t > 0.6) p[P_INPUT] = 0; });
  run("OUTPUT 0->10", A, F, S, [](double *p, double t) { if (t > 0.6) p[P_OUTPUT] = 10; });
  run("ATTACK 0->7", A, F, S, [](double *p, double t) { if (t > 0.6) p[P_ATTACK] = 7; });
  run("ATTACK OFF(7->0)", A, F, S, [](double *p, double t) {
    if (t > 0.3) p[P_ATTACK] = 7; if (t > 0.6) p[P_ATTACK] = 0; });
  run("RATIO 4->20", A, F, S, [](double *p, double t) {
    if (t > 0.6) { p[P_RATIO4] = 0; p[P_RATIO20] = 1; } });
  run("ALL-IN on/off", A, F, S, [](double *p, double t) {
    if (t > 0.6)  p[P_RATIO8] = p[P_RATIO12] = p[P_RATIO20] = 1;
    if (t > 0.9)  p[P_RATIO8] = p[P_RATIO12] = p[P_RATIO20] = 0; });
  run("MODO todo->0 botones", A, F, S, [](double *p, double t) {
    if (t > 0.6) p[P_RATIO4] = 0; });
  run("RE 1->7 y vuelta", A, F, S, [](double *p, double t) {
    if (t > 0.6) p[P_RELEASE] = 1; if (t > 0.9) p[P_RELEASE] = 7; });
  run("BYPASS toggle x4", A, F, S, [](double *p, double t) { p[P_BYPASS] = ((int)(t * 8) % 2) ? 1 : 0; });
  // caso duro: senal muy caliente con graves (trafo saturando + lazo)
  run("INPUT+grave caliente", 0.7, 80.0, S, [](double *p, double t) { if (t > 0.6) p[P_INPUT] = 10; });
  run("ratio+INPUT juntos", 0.6, 120.0, S, [](double *p, double t) {
    if (t > 0.6) { p[P_INPUT] = 10; p[P_RATIO4] = 0; p[P_RATIO20] = 1; } });

  printf("\n%s\n", fails ? "RESULTADO: FALLOS" : "RESULTADO: TODO OK");
  return fails ? 1 : 0;
}
