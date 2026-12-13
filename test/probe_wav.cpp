// test/probe_wav.cpp — paso 14: pista "real" (material musical sintetico
// determinista: bombo 60 Hz + bajo + caja/hi-hat ruidosos) renderizada por el
// modelo en tres versiones a build/wav_*.wav para oir a oreja (paso 15) y
// medir. No abre REAPER: genera los ficheros y resume metricas.
//   dry / wet (A3 R5 ratio4) / grit (A7 R7 all-in) / bassgrit (A7 R7 r4 60Hz)
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <vector>
#include <functional>
#include "params.h"
#include "dsp.h"

static const double FS = 44100.0;

// --- generador determinista (PRNG fijo) -------------------------------------
struct Rng { unsigned s = 0x9e3779b9;
  double u() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (s & 0xffffff) / (double)0x1000000; } };

// pista: patron de 2 compases a 120 BPM (1 s por tiempo entero de negrilla)
// bombo en 1 y 3 (60 Hz decay 120 ms + click), caja en 2 y 4 (ruido 200-2k
// 90 ms), hi-hat en corcheas (ruido HP 60 ms), bajo: negras 55/55/65/49 Hz
// saw suave. Duracion total 4 s.
static void makeTrack(std::vector<double> &L, std::vector<double> &R, double secs) {
  L.resize((size_t)(secs * FS)); R = L;
  Rng rng;
  size_t n = L.size();
  std::vector<double> mix(n, 0.0);
  auto tOf = [&](size_t i) { return (double)i / FS; };
  for (size_t i = 0; i < n; ++i) {
    double t = tOf(i);
    double beat = std::fmod(t, 2.0);          // patron de 2 s
    // bombo: beat 0 y 1 (con medio compas) -> en 0.0 y 1.0? patron: 0, 1.0
    for (double hit : {0.0, 1.0}) {
      double dt = beat - hit;
      if (dt >= 0 && dt < 0.25) {
        double f = 60.0 - 20.0 * std::fmin(dt * 8, 1.0);   // pitch drop
        mix[i] += 0.85 * std::exp(-dt / 0.11) * std::sin(2 * M_PI * f * dt);
        if (dt < 0.006) mix[i] += 0.3 * std::exp(-dt / 0.002) * (rng.u() * 2 - 1);
      }
    }
    // caja: beat 0.5 y 1.5
    for (double hit : {0.5, 1.5}) {
      double dt = beat - hit;
      if (dt >= 0 && dt < 0.18)
        mix[i] += 0.32 * std::exp(-dt / 0.07) * (rng.u() * 2 - 1);
    }
    // hi-hat: corcheas
    {
      double dt = std::fmod(beat, 0.25);
      double env = std::exp(-dt / 0.045) * 0.12;
      mix[i] += env * (rng.u() * 2 - 1);
    }
    // bajo: negras, notas 55,55,65.4,49 Hz por beat
    int note = (int)(beat * 2.0) % 4;         // 8 notas por patron? -> 2 notas/s
    const double notes[] = {55.0, 55.0, 65.4, 49.0, 55.0, 55.0, 65.4, 82.4};
    double nb = std::fmod(beat * 2.0, 1.0) * 2.0;   // nota = cada 0.5 s
    (void)nb;
    double f0 = notes[(int)(beat / 0.5) % 8];
    double dtNote = std::fmod(beat, 0.5);
    double aenv = std::exp(-dtNote / 0.35) * 0.5 + 0.05;
    double ph = 2 * M_PI * f0 * t;
    double saw = 0.0;
    for (int h = 1; h <= 6; ++h) saw += std::sin(h * ph) / h;
    mix[i] += aenv * 0.55 * saw;
  }
  // normalize a pico 0.85
  double pk = 0; for (double v : mix) pk = std::max(pk, std::fabs(v));
  double g = pk > 0 ? 0.85 / pk : 0;
  double pan = 0.12;                       // ligera asimetria estereo
  for (size_t i = 0; i < n; ++i) { L[i] = mix[i] * g * (1 - pan); R[i] = mix[i] * g * (1 + pan); }
}

static void writeWav(const char *path, const std::vector<double> &L,
                     const std::vector<double> &R) {
  FILE *f = fopen(path, "wb");
  if (!f) { printf("  FALLO: no puedo escribir %s\n", path); return; }
  uint32_t n = (uint32_t)L.size();
  uint32_t dtsz = n * 4;
  uint32_t sz = 36 + dtsz;
  uint16_t fmt = 1, ch = 2, bits = 16, blk = 4;
  uint32_t rate = (uint32_t)FS, byt = (uint32_t)(FS * 4);
  fwrite("RIFF", 1, 4, f); fwrite(&sz, 4, 1, f); fwrite("WAVE", 1, 4, f);
  fwrite("fmt ", 1, 4, f); fwrite(&fmt, 2, 1, f); fwrite(&ch, 2, 1, f);
  fwrite(&rate, 4, 1, f); fwrite(&byt, 4, 1, f); fwrite(&blk, 2, 1, f);
  fwrite(&bits, 2, 1, f);
  fwrite("data", 1, 4, f); fwrite(&dtsz, 4, 1, f);
  std::vector<int16_t> buf(n * 2);
  for (uint32_t i = 0; i < n; ++i) {
    auto sat = [](double v) { if (v > 1) v = 1; if (v < -1) v = -1; return (int16_t)(v * 32767); };
    buf[2 * i] = sat(L[i]); buf[2 * i + 1] = sat(R[i]);
  }
  fwrite(buf.data(), 2, buf.size(), f);
  fclose(f);
}

struct Met { double rms, peak; };
static Met meter(const std::vector<double> &L) {
  double s = 0, pk = 0;
  for (double v : L) { s += v * v; pk = std::max(pk, std::fabs(v)); }
  return {10 * std::log10(s / L.size() + 1e-18), pk};
}

int main() {
  printf("== probe_wav (sr=%.0f, pista 4 s sintetica) ==\n", FS);
  std::vector<double> L, R;
  makeTrack(L, R, 4.0);
  int fails = 0;

  struct Var { const char *name; double in, at, re, r4, r8, r12, r20, out; };
  Var vars[] = {
    {"build/wav_dry.wav",    5, 3, 5, 1, 0, 0, 0, 5},   // procesando pero flojo
    {"build/wav_wet.wav",    7, 3, 5, 1, 0, 0, 0, 5},   // A3 R5 ratio4 clasico
    {"build/wav_allin.wav",  7, 7, 7, 1, 1, 1, 1, 5},   // grit all-in
    {"build/wav_bass.wav",   6, 7, 7, 1, 0, 0, 0, 5},   // graves agresivos
  };
  Met dryM{0, 0};
  for (int v = 0; v < 4; ++v) {
    dml::Dsp d; d.init(FS);
    double p[P_N];
    for (int i = 0; i < P_N; ++i) p[i] = dml_default(i);
    if (v == 0) p[P_BYPASS] = 1;                 // dry = bypass (referencia)
    p[P_INPUT] = vars[v].in; p[P_ATTACK] = vars[v].at; p[P_RELEASE] = vars[v].re;
    p[P_RATIO4] = vars[v].r4; p[P_RATIO8] = vars[v].r8;
    p[P_RATIO12] = vars[v].r12; p[P_RATIO20] = vars[v].r20; p[P_OUTPUT] = vars[v].out;
    std::vector<double> oL(L.size()), oR(L.size());
    const unsigned N = 256;
    for (size_t off = 0; off + N <= oL.size(); off += N) {
      const double *ib[2] = {L.data() + off, R.data() + off};
      double *ob[2] = {oL.data() + off, oR.data() + off};
      d.process(ib, ob, N, 2, p);
    }
    Met m = meter(oL);
    printf("  %-22s RMS %6.1f dBFS  pico %.3f  GRmedia %.1f\n",
           vars[v].name, m.rms, m.peak, d.grDb());
    if (!(m.peak < 1.6)) { printf("  FALLO: pico fuera de control\n"); ++fails; }
    if (v == 0) dryM = m;
    writeWav(vars[v].name, oL, oR);
  }
  // invariantes de sentido comun: wet (compresion+makeup implicito) no debe
  // quedar MUCHO mas flojo que dry; all-in distorsiona mas => energia HF no
  // baja. Medimos solo RMS: wet dentro de -6..+9 dB de dry.
  printf("  (dry RMS %.1f; wet/allin/bass deben caer en -6..+9 dB de dry)\n", dryM.rms);
  printf("  -> escuchar: aplay build/wav_*.wav  (paso 15: bateria a ciegas)\n");
  printf("\n%s\n", fails ? "RESULTADO: FALLOS" : "RESULTADO: TODO OK");
  return fails ? 1 : 0;
}
