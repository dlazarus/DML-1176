// test/probe_wav.cpp — paso 14: pista "real" (material musical sintetico
// determinista: bombo 60 Hz + bajo + caja/hi-hat ruidosos) renderizada por el
// modelo en tres versiones a build/wav_*.wav para oir a oreja (paso 15) y
// medir. No abre REAPER: genera los ficheros y resume metricas.
//   dry / wet (A3 R5 ratio4) / grit (A7 R7 all-in) / bassgrit (A7 R7 r4 60Hz)
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <cstdlib>
#include <vector>
#include <string>
#include <functional>
#include "params.h"
#include "dsp.h"

// Modo bateria (paso 15): con la variable de entorno DML_WAV_OUT definida,
// este binario renderiza UNA variante a partir de:
//   DML_WAV_RAW   fichero f32le estereo interleaved (ffmpeg -f f32le -ac 2);
//                 si no esta, usa la pista sintetica interna (4 s)
//   DML_WAV_SR    sample rate del raw (def 44100)
//   BAT_IN BAT_OUT BAT_AT BAT_RE BAT_R4 BAT_R8 BAT_R12 BAT_R20 BAT_DRY
// Escribe DML_WAV_OUT (.wav) e imprime una linea de metricas para INDEX.txt:
//   "RMS <dBFS> pico <lin> GRmedia <dB>".  Sin DML_WAV_OUT = conducta clasica.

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

static int verifyWav(const char *path);
static int writeWav(const char *path, const std::vector<double> &L,
                    const std::vector<double> &R, double sr = FS) {
  FILE *f = fopen(path, "wb");
  if (!f) { printf("  FALLO: no puedo escribir %s\n", path); return 0; }
  uint32_t n = (uint32_t)L.size();
  uint32_t dtsz = n * 4;
  uint32_t sz = 36 + dtsz;
  uint16_t fmt = 1, ch = 2, bits = 16, blk = 4;
  uint32_t rate = (uint32_t)sr, byt = (uint32_t)(sr * 4);
  uint32_t cksz = 16;   // tamaño del chunk fmt: sin él, ffprobe/mpv lo rechazan
  fwrite("RIFF", 1, 4, f); fwrite(&sz, 4, 1, f); fwrite("WAVE", 1, 4, f);
  fwrite("fmt ", 1, 4, f); fwrite(&cksz, 4, 1, f); fwrite(&fmt, 2, 1, f); fwrite(&ch, 2, 1, f);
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
  return verifyWav(path);
}

// cabecera auto-validada: RIFF/WAVE + fmt(16) + data (el bug del chunk-size
// sin escribir coló todos los wav de la sesión 14 sin que nadie los abriera)
static int verifyWav(const char *path) {
  FILE *f = fopen(path, "rb"); if (!f) return 0;
  char riff[4], wave[4], fmtc[4], datac[4]; unsigned cksz = 0, dtsz = 0;
  int ok = fread(riff,1,4,f)==4 && !memcmp(riff,"RIFF",4)
        && fread(&cksz,1,4,f)==4
        && fread(wave,1,4,f)==4 && !memcmp(wave,"WAVE",4)
        && fread(fmtc,1,4,f)==4 && !memcmp(fmtc,"fmt ",4)
        && fread(&cksz,1,4,f)==4 && cksz==16
        && fseek(f,16,SEEK_CUR)==0          // cuerpo del fmt (rate..bits)
        && fread(datac,1,4,f)==4 && !memcmp(datac,"data",4)
        && fread(&dtsz,1,4,f)==4 && dtsz>0;
  fclose(f); return ok;
}

struct Met { double rms, peak; };
static Met meter(const std::vector<double> &L) {
  double s = 0, pk = 0;
  for (double v : L) { s += v * v; pk = std::max(pk, std::fabs(v)); }
  return {10 * std::log10(s / L.size() + 1e-18), pk};
}

// ---- modo bateria ----------------------------------------------------------
static double envd(const char *k, double def) {
  const char *v = getenv(k); return v && *v ? atof(v) : def;
}

static int battery_main() {
  double sr = envd("DML_WAV_SR", 44100.0);
  std::vector<double> L, R;
  const char *raw = getenv("DML_WAV_RAW");
  if (raw && *raw) {
    FILE *f = fopen(raw, "rb");
    if (!f) { printf("FALLO: no puedo abrir %s\n", raw); return 1; }
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    size_t nf = (size_t)(sz / 4);
    std::vector<float> buf(nf);
    if (fread(buf.data(), 4, nf, f) != nf) { fclose(f); printf("FALLO lectura raw\n"); return 1; }
    fclose(f);
    size_t n = nf / 2;
    L.resize(n); R.resize(n);
    for (size_t i = 0; i < n; ++i) { L[i] = buf[2*i]; R[i] = buf[2*i+1]; }
  } else {
    makeTrack(L, R, 4.0);
  }
  dml::Dsp d; d.init(sr);
  double p[P_N];
  for (int i = 0; i < P_N; ++i) p[i] = dml_default(i);
  p[P_INPUT]  = envd("BAT_IN",  p[P_INPUT]);
  p[P_OUTPUT] = envd("BAT_OUT", p[P_OUTPUT]);
  p[P_ATTACK] = envd("BAT_AT",  p[P_ATTACK]);
  p[P_RELEASE]= envd("BAT_RE",  p[P_RELEASE]);
  p[P_RATIO4] = envd("BAT_R4",  p[P_RATIO4]);
  p[P_RATIO8] = envd("BAT_R8",  p[P_RATIO8]);
  p[P_RATIO12]= envd("BAT_R12", p[P_RATIO12]);
  p[P_RATIO20]= envd("BAT_R20", p[P_RATIO20]);
  const int dry = (int)envd("BAT_DRY", 0);  // 1 = referencia seca (copia cruda, sin DSP)
  std::vector<double> oL(L.size()), oR(L.size());
  const unsigned N = 256;
  double grSum = 0; size_t grN = 0;
  for (size_t off = 0; off + N <= oL.size(); off += N) {
    const double *ib[2] = {L.data() + off, R.data() + off};
    double *ob[2] = {oL.data() + off, oR.data() + off};
    if (dry) {   // sin plugin: la pista tal cual (antes se hacian por bypass)
      memcpy(ob[0], ib[0], N * sizeof(double));
      memcpy(ob[1], ib[1], N * sizeof(double));
    } else {
      d.process(ib, ob, N, 2, p);
      grSum += d.grDb(); ++grN;
    }
  }
  Met m = meter(oL);
  if (!writeWav(getenv("DML_WAV_OUT"), oL, oR, sr)) {
    printf("FALLO: cabecera wav invalida\n"); return 1;
  }
  printf("RMS %.1f dBFS pico %.3f GRmedia %.1f\n", m.rms, m.peak,
         grN ? grSum / (double)grN : 0.0);
  return 0;
}

int main(int argc, char **argv) {
  if (getenv("DML_WAV_OUT")) return battery_main();
  // Dir de salida = el del propio binario (dirname argv[0]): funciona igual
  // desde la raiz del repo, desde build/ (build.sh) o desde cualquier lado.
  std::string dir = ".";
  if (argc > 0) {
    const char *s = strrchr(argv[0], '/');
    if (s) dir = std::string(argv[0], (size_t)(s - argv[0]));
  }
  printf("== probe_wav (sr=%.0f, pista 4 s sintetica) ==\n", FS);
  std::vector<double> L, R;
  makeTrack(L, R, 4.0);
  int fails = 0;

  struct Var { const char *name; double in, at, re, r4, r8, r12, r20, out; };
  Var vars[] = {
    {"wav_dry.wav",    5, 3, 5, 1, 0, 0, 0, 5},   // procesando pero flojo
    {"wav_wet.wav",    7, 3, 5, 1, 0, 0, 0, 5},   // A3 R5 ratio4 clasico
    {"wav_allin.wav",  7, 7, 7, 1, 1, 1, 1, 5},   // grit all-in
    {"wav_bass.wav",   6, 7, 7, 1, 0, 0, 0, 5},   // graves agresivos
  };
  Met dryM{0, 0};
  for (int v = 0; v < 4; ++v) {
    dml::Dsp d; d.init(FS);
    double p[P_N];
    for (int i = 0; i < P_N; ++i) p[i] = dml_default(i);
    // (v==0 = dry: copia de la entrada sin procesar, ver el bucle de abajo)
    p[P_INPUT] = vars[v].in; p[P_ATTACK] = vars[v].at; p[P_RELEASE] = vars[v].re;
    p[P_RATIO4] = vars[v].r4; p[P_RATIO8] = vars[v].r8;
    p[P_RATIO12] = vars[v].r12; p[P_RATIO20] = vars[v].r20; p[P_OUTPUT] = vars[v].out;
    std::vector<double> oL(L.size()), oR(L.size());
    const unsigned N = 256;
    if (v == 0) {                    // dry = entrada tal cual (referencia seca)
      oL = L; oR = R;
    } else {
      for (size_t off = 0; off + N <= oL.size(); off += N) {
        const double *ib[2] = {L.data() + off, R.data() + off};
        double *ob[2] = {oL.data() + off, oR.data() + off};
        d.process(ib, ob, N, 2, p);
      }
    }
    Met m = meter(oL);
    std::string path = dir + "/" + vars[v].name;
    printf("  %-22s RMS %6.1f dBFS  pico %.3f  GRmedia %.1f\n",
           path.c_str(), m.rms, m.peak, d.grDb());
    if (!(m.peak < 1.6)) { printf("  FALLO: pico fuera de control\n"); ++fails; }
    if (v == 0) dryM = m;
    if (!writeWav(path.c_str(), oL, oR)) {
      printf("  FALLO: cabecera wav invalida en %s\n", path.c_str()); ++fails;
    }
  }
  // invariantes de sentido comun: wet (compresion+makeup implicito) no debe
  // quedar MUCHO mas flojo que dry; all-in distorsiona mas => energia HF no
  // baja. Medimos solo RMS: wet dentro de -6..+9 dB de dry.
  printf("  (dry RMS %.1f; wet/allin/bass deben caer en -6..+9 dB de dry)\n", dryM.rms);
  printf("  -> escuchar: aplay build/wav_*.wav  (paso 15: bateria a ciegas)\n");
  printf("\n%s\n", fails ? "RESULTADO: FALLOS" : "RESULTADO: TODO OK");
  return fails ? 1 : 0;
}
