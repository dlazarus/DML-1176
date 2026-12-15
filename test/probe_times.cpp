// test/probe_times.cpp — paso 14: tiempos REALES de ataque/release del
// modelo a varias posiciones de dial x frecuencia x ratio, comparados con
// las tablas de las fuentes: ATTACK 20..800 us y RELEASE 50 ms..1.1 s
// [MANUAL (3)(4)], "lower ratios will maintain the fastest attack times"
// [PLUGIN "Attack"], release doble constante [PLUGIN "Program-Dependent"].
// Imprime tablas; falla (exit!=1) solo si se rompen invariantes de orden.
#include <cmath>
#include <cstdio>
#include <vector>
#include "params.h"
#include "dsp.h"

static const double FS = 44100.0;

// t90 del GR (ms): paso de silencio a tono; dos pasadas (fija gfin, mide)
static double grRiseMs(const double p[P_N], double amp, double freq, double t0) {
  double gfin = 0, t90 = -1;
  for (int pass = 0; pass < 2; ++pass) {
    dml::Dsp d; d.init(FS);
    const unsigned N = 64;                      // ~1.45 ms de resolucion
    unsigned nb = (unsigned)(1.6 * FS / N);
    std::vector<double> iL(N), oL(N), oR(N);
    const double *inp[2] = {iL.data(), iL.data()};
    double *outp[2] = {oL.data(), oR.data()};
    double ph = 0;
    t90 = -1;
    for (unsigned b = 0; b < nb; ++b) {
      double t = (b + 1) * (double)N / FS;
      for (unsigned i = 0; i < N; ++i) {
        // 15-dic: tiempo ABSOLUTO de la muestra (b*N+i)/FS. Antes se usaba
        // "t + i/FS" (t = fin de bloque): el tono arrancaba 1 bloque tarde y
        // con offset de amplitud (a 50 Hz, sin != 0) -> demanda inicial enorme
        // y t90 de 50 Hz falsamente rapidos (0.8 ms) al cambiar la topologia
        // de ataque (la sonda, no el modelo)
        double a = ((double)(b * N + i) / FS > t0) ? amp : 0.0;
        iL[i] = a * std::sin(ph); ph += 2 * M_PI * freq / FS;
      }
      d.process(inp, outp, N, 2, p);
      if (pass == 1) { if (t > t0 && gfin > 0.5 && d.grDb() >= 0.9 * gfin && t90 < 0) t90 = (t - t0) * 1e3; }
      // 15-dic: gfin = MAX-hold sobre una ventana, NO el ultimo bloque: en
      // graves la CV oscila intra-ciclo (la GR se suelta entre picos) y el
      // valor del ultimo bloque cae en fase aleatoria -> t90 falsos de 0.8 ms
      // (leccion del fix de ataque: la sonda, no el modelo)
      else if (t >= t0 + 1.0 && t <= t0 + 1.5) gfin = std::max(gfin, d.grDb());
    }
  }
  return t90 < 0 ? 9999.0 : t90;
}

// tau de release (ms): sostenido 2 s (lenta activa [PLUGIN]) o 8 ms burst
// (rapida), gate off; tiempo de caer al 50% del GR sostenido (~0.69 tau;
// ventana de 8 s para cubrir la lenta del dial 1: 4x1.1 s)
static double releaseTauMs(const double p[P_N], bool sustained) {
  dml::Dsp d; d.init(FS);
  const unsigned N = 64;
  unsigned nb = (unsigned)((sustained ? 8.0 : 1.5) * FS / N);
  std::vector<double> iL(N), oL(N), oR(N);
  const double *inp[2] = {iL.data(), iL.data()};
  double *outp[2] = {oL.data(), oR.data()};
  double ph = 0, t0off = sustained ? 2.0 : 0.008, g0 = 0, tau = 9999.0;
  for (unsigned b = 0; b < nb; ++b) {
    double t = (b + 1) * (double)N / FS;
    for (unsigned i = 0; i < N; ++i) {
      double tt = t - (double)(N - i) / FS;
      double a = (tt < t0off) ? 0.6 : 0.0;  // 15-dic: +6 dB (ver base())
      iL[i] = a * std::sin(ph); ph += 2 * M_PI * 1000.0 / FS;
    }
    d.process(inp, outp, N, 2, p);
    if (t <= t0off) g0 = d.grDb();
    else if (tau >= 9999.0 && g0 > 1.0 && d.grDb() < 0.5 * g0) tau = (t - t0off) * 1e3;
  }
  return tau;
}

int main() {
  printf("== probe_times (sr=%.0f) ==\n", FS);
  double p[P_N];
  auto base = [&](double dial) {   // paso 20: acepta dial fraccionario
    for (int i = 0; i < P_N; ++i) p[i] = dml_default(i);
    // PUNTO DE OPERACION FIJO (15-dic, calibracion de niveles). Antes: dial 8
    // con 2,0 dB/dial = +6 dB de DRIVE y umbral -20, lo que dava GR0 ~23,2 dB y
    // burst d1 = 529 ms / d7 = 43 ms (los numeros con los que se calibro la
    // tabla de tau). Hoy el drive es 5,5 dB/dial y la ANCLA ABSOLUTA del lazo
    // subio 6 dB (DML_THR -20 -> -14, curva Urei). El mismo punto de trabajo es
    // entonces DRIVE IGUAL (dial 5 + 6/5,5 = 6,09) + TONO 6 dB MAS ALTO (0,3 ->
    // 0,6), que es lo que reproduce GR0 ~23 dB y burst ~528/43 ms (medido con
    // sonda de barrido 15-dic). Las tablas de tau por dial NO se tocan.
    p[P_INPUT] = 6.09; p[P_RELEASE] = 7; p[P_ATTACK] = dial;
  };
  int fails = 0;

  // --- ataque: dial 7..1 x frecuencia (ratio 4) -----------------------------
  // spec [MANUAL]: dial 7 = 20 us, dial 1 = 800 us (el t90 medido incluye la
  // dinamica del lazo; interesa el ORDEN y la dependencia con f, que desde el
  // fix del paso 13 es real: tau_ataque ~ (f/1k)^+0.5, mas lento en graves)
  const double freqs[] = {50.0, 200.0, 1000.0, 4000.0};
  printf("\nt90 de GR (ms) por dial ATTACK x frecuencia (ratio 4, INPUT 8):\n  dial");
  for (double f : freqs) printf("%9.0fHz", f);
  printf("\n");
  double t7[4], t1[4], t3[4];
  for (int dial = 7; dial >= 1; --dial) {
    base(dial);
    printf("  %d   ", dial);
    for (int fi = 0; fi < 4; ++fi) {
      double t = grRiseMs(p, 0.6, freqs[fi], 0.05);  // 15-dic: +6 dB (ver base())
      if (dial == 7) t7[fi] = t;
      if (dial == 1) t1[fi] = t;
      if (dial == 3) t3[fi] = t;
      printf("%9.1f", t);
    }
    printf("\n");
  }
  // invariante: dial mayor (mas rapido) => t90 menor
  for (int dial = 6; dial >= 1; --dial) {
    base(dial); double a = grRiseMs(p, 0.6, 1000.0, 0.05);  // 15-dic: +6 dB
    base(dial + 1); double b = grRiseMs(p, 0.6, 1000.0, 0.05);  // 15-dic: +6 dB
    if (b > a) { printf("FALLO: ataque dial %d mas lento que %d (1 kHz)\n", dial + 1, dial); ++fails; }
  }
  // invariante: 50 Hz mas lento que 1 kHz (dep. de frecuencia VIVA [RESEARCH 5]).
  // 15-dic: se comprueba en el DIAL 3, no en el 1: con el dial 1 calibrado a
  // spec 800 us el ataque es tan lento que ambos se saturan por resolucion de
  // bloque (5.1 ms = 2 bloques) y la comparacion pierde sentido. En dial 3 la
  // diferencia es medible (3.7 vs 0.8 ms).
  if (t3[0] <= t3[2]) { printf("FALLO: 50 Hz no es mas lento que 1 kHz (dial 3)\n"); ++fails; }
  printf("  dep. frecuencia (dial 3): 50Hz=%.1f ms vs 1kHz=%.1f ms (%.1fx)\n",
         t3[0], t3[2], t3[0] / t3[2]);

  // --- Paso 20 (post-v0.2.0): ATTACK CONTINUO entre cifras -------------------
  // Antes escalonaba: (int)(p+0.5) + tabla de 7 puntos sin interpolar, o sea
  // dial 6.5 == dial 7. Ahora tau se interpola en log (dialTauLog). OJO: la
  // resolucion de grRiseMs es de bloque (~1.45 ms), asi que en dials rapidos
  // dos medios pasos pueden leer igual sin ser escalon: aqui se exige NO
  // ACELERAR al enlentecer (t90 no baja); el check estricto de continuidad
  // (tau 3.5 estrictamente entre 3 y 4, muestra a muestra) esta en dsp_test.
  printf("\nAtaque continuo (paso 20): t90 1kHz, dial fraccionario 7->1:\n  dial");
  double prevT = -1.0, midT = 0.0;
  for (double d = 7.0; d >= 1.0 - 1e-9; d -= 0.5) {
    base(d);
    double t = grRiseMs(p, 0.6, 1000.0, 0.05);
    printf("  %.1f=%.2f", d, t);
    if (std::fabs(d - 1.5) < 1e-9) midT = t;
    if (prevT > 0 && t < prevT * 0.98) {
      printf("\nFALLO: el ataque ACELERA al enlentecer el dial %.1f (%.2f tras %.2f ms)\n", d, t, prevT);
      ++fails;
    }
    prevT = t;
  }
  printf("\n");
  printf("  (el plateau 7.0..2.0 es RESOLUCION del probe: grRiseMs mira al fin\n"
         "   de bloque (N=64 = 1.45 ms) y esos t90 caen dentro del 1er bloque;\n"
         "   dial 1.5=%.2f ya es intermedio entre 2.0 y 1.0 -> continuo. El\n"
         "   check estricto muestra a muestra esta en dsp_test 8b)\n", midT);

  // --- "lower ratios maintain the fastest attack times" [PLUGIN Attack] ----
  printf("\nt90 (ms) ataque dial 3 x ratio (1 kHz):\n");
  double tr[4];
  const int bits[] = {P_RATIO4, P_RATIO8, P_RATIO12, P_RATIO20};
  const double effs[] = {5.1, 8.2, 11.5, 20.5};
  for (int c = 0; c < 4; ++c) {
    base(3);
    p[P_RATIO4] = p[P_RATIO8] = p[P_RATIO12] = p[P_RATIO20] = 0;
    p[bits[c]] = 1;
    tr[c] = grRiseMs(p, 0.6, 1000.0, 0.05);  // 15-dic: +6 dB
    printf("  eff %5.1f: t90=%.1f ms\n", effs[c], tr[c]);
  }
  // el modelo v1 no implementaba la cita; medimos la desviacion actual:
  if (tr[3] < tr[0])
    printf("  AVISO: ratio ALTO ataca MAS rápido que ratio 4 -> falta el término\n"
           "         del PLUGIN ('lower ratios maintain the fastest attack');\n"
           "         anotar y decidir hook DML_ATKR.\n");
  else
    printf("  OK: ratio bajo ataca igual o mas rapido que 20 [PLUGIN Attack]\n");

  // --- release: dial 1..7, sostenida (lenta) y burst (rapida) ---------------
  printf("\nRelease (ms al 50%%) dial x modo (ratio 4, INPUT 8, ATTACK 7):\n  dial  sostenida  burst8ms\n");
  double sus[8], bur[8];
  for (int dial = 1; dial <= 7; ++dial) {
    base(7);                 // ATTACK fijo en 7; base() pone RELEASE=7...
    p[P_RELEASE] = dial;     // ...y aqui se barre el dial de release
    sus[dial] = releaseTauMs(p, true);
    bur[dial] = releaseTauMs(p, false);
    printf("  %d    %9.0f  %9.0f\n", dial, sus[dial], bur[dial]);
  }
  // invariantes: monotonas con el dial y rapida <= sostenida
  for (int dial = 2; dial <= 7; ++dial) {
    if (sus[dial] > sus[dial - 1] * 1.01) { printf("FALLO: release lenta no monotona dial %d\n", dial); ++fails; }
    if (bur[dial] > sus[dial] * 1.01) { printf("FALLO: burst suelta mas lento que sostenido dial %d\n", dial); ++fails; }
  }
  printf("  spec [MANUAL (4)]: dial 7~50 ms, dial 1~1.1 s (constante RAPIDA;\n"
         "  la lenta = x4 hipotesis DML_RELSLOW: ver columna sostenida)\n");
  printf("  burst d7=%.0f ms (spec ~50), burst d1=%.0f ms (spec ~1100)\n",
         bur[7], bur[1]);
  if (!(bur[7] > 20 && bur[7] < 400)) { printf("FALLO: burst dial 7 fuera de 20..400 ms\n"); ++fails; }
  if (!(bur[1] > 500 && bur[1] < 4000)) { printf("FALLO: burst dial 1 fuera de 0.5..4 s\n"); ++fails; }

  // --- Paso 20 (post-v0.2.0): RELEASE CONTINUA entre cifras ------------------
  // Barrido de burst en medios (aqui la resolucion de bloque si resuelve: los
  // t50 son de decenas de ms). Subiendo el dial (mas rapido) el burst debe
  // BAJAR en cada medio paso: un plateau o un salto hacia atras delata un
  // escalon (antes dial X.5 == X por el (int)(p+0.5)).
  printf("  continuo (paso 20): burst, dial fraccionario 1->7:\n  dial");
  prevT = -1.0;
  for (double d = 1.0; d <= 7.0 + 1e-9; d += 0.5) {
    base(7);
    p[P_RELEASE] = d;
    double b = releaseTauMs(p, false);
    printf("  %.1f=%.0f", d, b);
    if (prevT > 0 && b > prevT * 0.98) {
      printf("\nFALLO: el release NO acelera en dial %.1f (%.0f tras %.0f ms): escalon\n", d, b, prevT);
      ++fails;
    }
    prevT = b;
  }
  printf("\n");

  printf("\n%s\n", fails ? "RESULTADO: FALLOS" : "RESULTADO: TODO OK");
  return fails ? 1 : 0;
}
