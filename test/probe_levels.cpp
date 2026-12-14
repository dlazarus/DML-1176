// test/probe_levels.cpp — mapa de NIVELES del modelo contra las anclas
// documentadas del aparato (15-dic). Verdad de campo de MAGNITUDES: esto, no
// la memoria. Anclas (ver docs/PLAN.md "Niveles finos" y docs/RESEARCH.md):
//   [MANUAL (7)]        0 VU = +4 dBm (modo +4) / +8 dBm (modo +8)
//   [MANUAL Step 5]     INPUT=OUTPUT="24" (dial 5) -> ganancia UNITY
//   [MANUAL Specs]      ganancia interna 45 dB +/-1; +22 dBm de salida con
//                       <=0,5% THD
//   [UREI 1972/1989]    curvas de transferencia del manual Urei (docs/ref):
//                       ganancia +26 dB en la posicion del grafico, rodilla en
//                       +2,5 dBu, techo de 12:1/20:1 en +3,7 dBu
// Convencion del proyecto (decision usuario 15-dic): 0 VU = -18 dBFS en modo
// +4, o sea 0 dBu = -22 dBFS.
#include <cmath>
#include <cstdio>
#include <vector>
#include "params.h"
#include "dsp.h"

static const double FS = 44100.0;
static const double VUREF = -18.0;          // dBFS que corresponde a 0 VU (modo +4)
// Lectura de la AGUJA para una senoidal cuyo RMS sea dbfsRms. El medidor
// responde al valor medio rectificado, y la referencia del proyecto (decision
// usuario 16-dic) es el NIVEL DEL TONO (pico, como lo da la DAW): 0 VU = tono a
// -18 dBFS, cuyo RMS es -21,01. O sea la aguja marca 3,01 dB POR ENCIMA del RMS
// verdadero (con la convencion RMS estricta de antes no habia +3,0103).
static inline double toVu(double dbfsRms) { return dbfsRms - VUREF + 3.0103; }
static inline double toDbu(double dbfs) { return dbfs - VUREF + 4.0; }  // 0 VU = +4 dBu
static inline double dbfsOfDbu(double dbu) { return dbu + VUREF - 4.0; }
// NIVELES EN RMS (como el medidor y como las curvas Urei): un tono cuyo RMS sea
// dbfsRms tiene amplitud (pico) RMS*sqrt2. Meteer la amplitud directamente sin
// este +3,01 dB fue el error de contabilidad que dio -3 dB falsos el 15-dic.
static inline double ampOfRmsDbfs(double dbfsRms) {
  return std::pow(10.0, (dbfsRms + 3.0103) / 20.0);
}

// estado estable con tono: GR cruda, RMS de salida (dBFS) y pico de salida
struct Out { double gr, rms, peak; };
static Out steady(const double p[P_N], double amp, double freq = 1000.0) {
  dml::Dsp d; d.init(FS);
  const unsigned N = 256;
  std::vector<double> iL(N), oL(N), oR(N);
  const double *inp[2] = {iL.data(), iL.data()};
  double *outp[2] = {oL.data(), oR.data()};
  double ph = 0, pk = 0;
  unsigned nb = (unsigned)(1.2 * FS / N);
  const unsigned warm = nb / 3;      // el arranque (HPF + guardia) da un pico
  for (unsigned b = 0; b < nb; ++b) {    // espurio: con -48 dB de atenuacion
    for (unsigned i = 0; i < N; ++i) {   // ese transitorio tapaba al tono
      iL[i] = amp * std::sin(ph); ph += 2 * M_PI * freq / FS;
    }
    d.process(inp, outp, N, 2, p);
    if (b < warm) continue;
    for (unsigned i = 0; i < N; ++i) {
      double a = std::fabs(oL[i]); if (a > pk) pk = a;
      a = std::fabs(oR[i]); if (a > pk) pk = a;
    }
  }
  Out o{d.grDb(), d.rmsDb(), 20 * std::log10(pk > 1e-12 ? pk : 1e-12)};
  return o;
}

static void setRatio(double p[P_N], int which) {   // which: 0 = sin botones
  p[P_RATIO4] = (which & 4) ? 1 : 0;
  p[P_RATIO8] = (which & 8) ? 1 : 0;
  p[P_RATIO12] = (which & 16) ? 1 : 0;
  p[P_RATIO20] = (which & 32) ? 1 : 0;
}

int main() {
  bool ok = true;
  printf("== probe_levels — mapa de niveles vs anclas del aparato (sr=%.0f, 1 kHz) ==\n", FS);
  printf("  convencion (16-dic): 0 VU = TONO de %.0f dBFS DE PICO (RMS %.2f) = +4 dBu\n"
         "  en modo +4  ->  0 dBu = %.0f dBFS de pico; la aguja lee +3,01 sobre el RMS\n",
         VUREF, VUREF - 3.0103, VUREF - 4.0);
  printf("  hooks: DML_INGAIN(5.5) DML_OUTGAIN(3.6) DML_THR(-14) DML_OUTSAT(1.05)"
         " DML_OUTSATN(8) DML_INFLOOR(-48) DML_VUREF(-18)\n");

  double p[P_N];
  for (int i = 0; i < P_N; ++i) p[i] = dml_default(i);
  p[P_ATTACK] = 4; p[P_RELEASE] = 5;

  // --- 1) ganancia en vacio (SIN botones RATIO), senal baja para no saturar --
  printf("\nGANANCIA (dB) sin compresion, fila=INPUT dial, columna=OUTPUT dial:\n");
  const double ins[] = {0, 0.5, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
  const double outs[] = {5, 7.5, 10};
  printf("   INPUT |");
  for (double o : outs) printf("   OUT%4.1f", o);
  printf("\n");
  double g55 = 0, g510 = 0, g105 = 0, g0 = 0, lastByOut[3] = {-1e9, -1e9, -1e9};
  for (double in : ins) {
    printf("   %5.1f |", in);
    for (int c = 0; c < 3; ++c) {
      for (int i = 0; i < P_N; ++i) p[i] = dml_default(i);
      setRatio(p, 0);
      p[P_INPUT] = in; p[P_OUTPUT] = outs[c];
      Out o = steady(p, 0.001);                 // -60 dBFS: region lineal del trafo
      // GANANCIA POR PICOS: con senoidal, pico-in/pico-out es exacto. Comparar
      // pico de ENTRADA con RMS de SALIDA suma 3,01 dB de error (1/sqrt2): fue
      // el fallo que dio -3 dB falsos en toda la matriz el 15-dic.
      double g = o.peak - 20 * std::log10(0.001);
      if (in == 0 && c == 0) g0 = g;
      if (in == 5 && c == 0) g55 = g;
      if (in == 5 && c == 2) g510 = g;
      if (in == 10 && c == 0) g105 = g;
      printf("  %7.2f", g);
      if (g < lastByOut[c] - 0.05) {
        printf("\n  FALLO: la ganancia no es monotona con INPUT (OUT=%.1f, dial %.0f)",
               outs[c], in);
        ok = false;
      }
      lastByOut[c] = g;
    }
    printf("\n");
  }
  printf("  SUELO del INPUT al minimo (dial 0): %.2f dB - NO es silencio: el\n"
         "  atenuador pasivo puente-T de 600 Ω se cortocircuita, no se abre\n"
         "  [MANUAL Specifications]; dato de experiencia del usuario 15-dic:\n"
         "  \"baja unos 45 a 50 dB\" -> DML_INFLOOR = -48 dB (48,0 +/-1,5) -> %s\n",
         g0, std::fabs(g0 + 48.0) <= 1.5 ? "OK" : "NO");
  ok = ok && std::fabs(g0 + 48.0) <= 1.5;
  printf("  anclas: unity en 24/24 (dial 5/5) [MANUAL Step 5]: %.2f dB (esperado 0,0 +/-0,2) -> %s\n",
         g55, std::fabs(g55) <= 0.2 ? "OK" : "NO");
  printf("  tope OUTPUT (dial 10 = \"infinito\") = +18 dB sobre el 0 VU "
         "[+22 dBm con 0,5%% THD, MANUAL Specs]: %.2f dB (18,0 +/-0,7) -> %s\n",
         g510, std::fabs(g510 - 18.0) <= 0.7 ? "OK" : "NO");
  printf("  tope de DRIVE del INPUT (dial 10) = +27,5 dB [45 dB internos - 17,5 dB\n"
         "  de atenuacion del pote de salida, MANUAL Specs]: %.2f dB (27,5 +/-1,2) -> %s\n",
         g105, std::fabs(g105 - 27.5) <= 1.2 ? "OK" : "NO");
  ok = ok && std::fabs(g55) <= 0.2 && std::fabs(g510 - 18.0) <= 0.7
          && std::fabs(g105 - 27.5) <= 1.2;

  // --- 2) rodilla y techo en terminos del PROPIO medidor --------------------
  // El grafico Urei pone el DOBLANTE en +2,5 dBu = -1,5 VU y el TECHO de
  // 12:1/20:1 en +3,7 dBu = -0,3 VU. El modelo tiene UNA rodilla (softplus,
  // progresiva y mas blanda en ratios bajas [ARP/UREI Fig.1]), asi que se dan
  // dos criterios de rodilla (GR=0,5 y GR=3 dB) como INFO y se comprobara SOLO
  // el techo, que en el modelo es D = thr0_ = -19 dBFS = -1,0 VU.
  printf("\nRODILLA y TECHO, INPUT=5 OUTPUT=5. Ancla fisica en dBu RMS (grafico\n"
         "  Urei: doblante +2,5 dBu, techo 12:1/20:1 +3,7 dBu). Aguja en VU con la\n"
         "  convencion de pico del tono (16-dic): +3,01 sobre esas lecturas RMS):\n");
  const int masks[] = {4, 8, 16, 32};
  const char *nm[] = {"r4", "r8", "r12", "r20"};
  auto levelForGr = [&](int mask, double grWant) {
    double lo = -70.0, hi = +12.0;                       // dBFS de entrada
    for (int it = 0; it < 14; ++it) {
      double mid = 0.5 * (lo + hi);
      for (int i = 0; i < P_N; ++i) p[i] = dml_default(i);
      setRatio(p, mask); p[P_INPUT] = 5; p[P_OUTPUT] = 5;
      Out o = steady(p, ampOfRmsDbfs(mid));
      if (o.gr > grWant) hi = mid; else lo = mid;
    }
    return 0.5 * (lo + hi);
  };
  for (int c = 0; c < 4; ++c) {
    double i05 = levelForGr(masks[c], 0.5);
    double i30 = levelForGr(masks[c], 3.0);
    for (int i = 0; i < P_N; ++i) p[i] = dml_default(i);
    setRatio(p, masks[c]); p[P_INPUT] = 5; p[P_OUTPUT] = 5;
    Out k05 = steady(p, ampOfRmsDbfs(i05));
    Out k30 = steady(p, ampOfRmsDbfs(i30));
    Out top = steady(p, ampOfRmsDbfs(-6.0));   // entrada caliente pero real (-6 dBFS RMS)
    printf("  %-4s GR0,5: ent %6.1f dBu -> %6.2f VU | GR3: ent %6.1f dBu -> %6.2f VU"
           " | techo(-6 dBFS in): %6.2f VU (pico %.1f dBFS)\n",
           nm[c], toDbu(i05), toVu(k05.rms), toDbu(i30), toVu(k30.rms),
           toVu(top.rms), top.peak);
    if (c >= 2) {
      // El anclaje FISICO se comprueba en dBu RMS (el eje del grafico Urei esta
      // en RMS): techo +3,7 dBu. La aguja, con la convencion pico == RMS del
      // tono (16-dic), lo lee ~3 dB mas arriba (+2,7 VU): se informa de las dos.
      bool t = std::fabs(toDbu(top.rms) - 3.7) <= 1.5;
      printf("       (ancla: techo +3,7 dBu RMS [grafico Urei]; la aguja lo lee"
             " %.2f VU con la convencion de pico; tolerancia +/-1,5) -> %s\n",
             toVu(top.rms), t ? "OK" : "NO");
      ok = ok && t;
    }
  }

  // --- 3) curva tipo grafico Urei (posicion = +26 dB de ganancia) -----------
  printf("\nCURVA DE TRANSFERENCIA con la ganancia del grafico Urei (+26 dB:\n"
         "  INPUT dial 9,73, OUTPUT 5). Salida en dBu por nivel de entrada:\n");
  double dIn = 5.0 + 26.0 / 5.5;
  const double inDbu[] = {-35, -30, -25, -20, -15, -10};
  printf("   dBu in |");
  for (double d : inDbu) printf("  %+7.1f", d);
  printf("\n   dBu out|");
  double out35 = 0, out20top = 0;
  for (int c = 3; c >= 0; --c) {   // 20:1, 12:1, 8:1, 4:1 (orden del grafico)
    double row[6];
    for (int j = 0; j < 6; ++j) {
      for (int i = 0; i < P_N; ++i) p[i] = dml_default(i);
      setRatio(p, masks[c]); p[P_INPUT] = dIn; p[P_OUTPUT] = 5;
      Out o = steady(p, ampOfRmsDbfs(dbfsOfDbu(inDbu[j])));
      row[j] = toDbu(o.rms);   // RMS de salida, en dBu (como el eje del grafico)
    }
    printf("\n  %-5s   ", nm[c]);
    for (int j = 0; j < 6; ++j) {
      printf("  %+8.2f", row[j]);
      if (c == 0 && j == 0) out35 = row[0];
      if (c == 0 && j == 5) out20top = row[5];
    }
  }
  printf("\n  (el 4:1 del grafico NO cabe aqui: su techo sigue subiendo; se\n"
         "   comparan 12:1 y 20:1, que es donde el grafico aplana)\n");
  printf("  anclas: lineal a -35 dBu -> %.2f dBu (grafico ~ -9) -> %s\n",
         out35, std::fabs(out35 + 9.0) <= 2.0 ? "OK" : "NO");
  printf("  anclas: techo 20:1 a -10 dBu -> %.2f dBu (grafico +3,7) -> %s\n",
         out20top, std::fabs(out20top - 3.7) <= 3.0 ? "OK" : "NO");
  ok = ok && std::fabs(out35 + 9.0) <= 2.0 && std::fabs(out20top - 3.7) <= 3.0;

  // --- 4) techo fisico de salida (+22 dBm = 0 dBFS) ------------------------
  printf("\nTECHO DE SALIDA (rodilla dura de la etapa, DML_OUTSAT/N):\n");
  for (int c = 0; c < 3; ++c) {
    for (int i = 0; i < P_N; ++i) p[i] = dml_default(i);
    setRatio(p, c == 2 ? 4 : 0);
    p[P_INPUT] = 10; p[P_OUTPUT] = 10;
    Out o = steady(p, c == 0 ? 1.0 : 3.0);
    bool pk = o.peak <= 1.06;              // asintota de softSat = DML_OUTSAT = 1,05
    printf("  IN=10 OUT=10 %-12s pico %6.2f dBFS  rms %6.2f dBFS  GR %.1f dB -> %s\n",
           c == 2 ? "con r4" : "sin botones", o.peak, o.rms, o.gr, pk ? "OK" : "NO");
    ok = ok && pk;
  }
  printf("  (el aparato no saca mas de +22 dBm = 0 dBFS con esta convencion)\n");

  printf("\n%s\n", ok ? "RESULTADO: TODO OK" : "RESULTADO: FALLOS");
  return ok ? 0 : 1;
}
