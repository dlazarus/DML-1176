// Mini-host CLAP de pruebas para DML-1176 (API clap 1.2.x): carga el .clap
// via dlopen y ejecuta la bateria del plan (paso 12): params, GR monotonica
// con el nivel, estado save/load (params + nucleo)
// y render de la GUI a PNG (gui_default.png / gui_preview.png).
// La ultima linea es "RESULTADO: TODO OK" o "RESULTADO: FALLOS".
#include <dlfcn.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <vector>
#include <string>

#include <clap/entry.h>
#include <clap/host.h>
#include <clap/events.h>
#include <clap/audio-buffer.h>
#include <clap/process.h>
#include <clap/stream.h>
#include <clap/factory/plugin-factory.h>
#include <clap/ext/audio-ports.h>
#include <clap/ext/params.h>
#include <clap/ext/gui.h>
#include <clap/ext/state.h>

#include "../src/params.h"

static int g_fail = 0;
#define CHECK(cond, msg)                                            \
  do {                                                              \
    if (cond) printf("  ok   : %s\n", msg);                         \
    else { printf("  FALLO: %s\n", msg); g_fail = 1; }              \
  } while (0)

// Con hooks DML_* de calibracion activos se omiten los checks de MAGNITUD
// (la bateria por defecto es sin hook): siguen utiles para barrer sin romper
// ./build.sh.
static int g_calhook = 0;

// ---- colas de eventos ------------------------------------------------------
static uint32_t zero_size(const clap_input_events_t *) { return 0; }
static const clap_event_header_t *zero_get(const clap_input_events_t *, uint32_t) { return nullptr; }
static const clap_input_events_t EMPTYQ = {nullptr, zero_size, zero_get};

static int g_pushed = 0;
static bool out_push(const clap_output_events_t *, const clap_event_header_t *h) {
  if (h->type == CLAP_EVENT_PARAM_VALUE) g_pushed++;
  return true;
}
static const clap_output_events_t OUTQ = {nullptr, out_push};

static const void *host_getExt(const clap_host_t *, const char *) { return nullptr; }
static void host_noop(const clap_host_t *) {}
static const clap_host_t HOST = {
    CLAP_VERSION, nullptr, "clap_host_test", "DML", "", "0.1",
    host_getExt, host_noop, host_noop, host_noop,
};

// ---- streams de memoria ----------------------------------------------------
struct MemOut { std::string s; };
static int64_t mo_write(const clap_ostream_t *st, const void *b, uint64_t n) {
  ((MemOut *)st->ctx)->s.append((const char *)b, n);
  return (int64_t)n;
}
struct MemIn { const char *p; size_t n, off; };
static int64_t mi_read(const clap_istream_t *st, void *b, uint64_t n) {
  MemIn *m = (MemIn *)st->ctx;
  size_t r = (m->n - m->off) < n ? (m->n - m->off) : n;
  memcpy(b, m->p + m->off, r);
  m->off += r;
  return (int64_t)r;
}

// ---- cola de entrada ad-hoc con eventos param_value ------------------------
struct InQueue {
  clap_event_param_value_t evs[8];
  int n;
  static uint32_t size(const clap_input_events_t *q) { return ((InQueue *)q->ctx)->n; }
  static const clap_event_header_t *get(const clap_input_events_t *q, uint32_t i) {
    auto *self = (InQueue *)q->ctx;
    return &self->evs[i].header;
  }
};
static void fillEv(clap_event_param_value_t &e, int id, double v) {
  memset(&e, 0, sizeof e);
  e.header.size = sizeof e;
  e.header.type = CLAP_EVENT_PARAM_VALUE;
  e.header.time = 0;
  e.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
  e.param_id = id;
  e.note_id = -1; e.port_index = -1; e.channel = -1; e.key = -1;
  e.value = v;
}

// ---- medidas -----------------------------------------------------------------
static double goertzel(const float *b, uint32_t n, double f, double fs) {
  double w = 2 * M_PI * f / fs, c = 2 * cos(w), s1 = 0, s2 = 0;
  uint32_t st = n / 2;
  for (uint32_t i = st; i < n; ++i) { double s = b[i] + c * s1 - s2; s2 = s1; s1 = s; }
  double re = s1 - s2 * cos(w), im = s2 * sin(w);
  return 2.0 * hypot(re, im) / (double)(n - st);
}
static bool finiteBuf(const float *p, uint32_t n) {
  for (uint32_t i = 0; i < n; ++i) if (!std::isfinite(p[i])) return false;
  return true;
}

static const double FS = 44100.0;
static const uint32_t N = 512;

struct Bufs {
  std::vector<float> iL, iR, oL, oR;
  clap_audio_buffer_t inB, outB;
  float *ip[2]; float *op[2];
  Bufs() : iL(N), iR(N), oL(N), oR(N) {
    ip[0] = iL.data(); ip[1] = iR.data();
    op[0] = oL.data(); op[1] = oR.data();
    memset(&inB, 0, sizeof inB); memset(&outB, 0, sizeof outB);
    inB.channel_count = 2; inB.data32 = ip;
    outB.channel_count = 2; outB.data32 = op;
  }
};

struct Runner {
  const clap_plugin_t *pl;
  double ph = 0;
  double run(const clap_input_events_t *ev, Bufs &b, double amp, double secs,
             double freq = 1000.0) {
    clap_process_t pr = {};
    pr.frames_count = N;
    pr.in_events = ev;
    pr.out_events = &OUTQ;
    pr.audio_inputs = &b.inB; pr.audio_inputs_count = 1;
    pr.audio_outputs = &b.outB; pr.audio_outputs_count = 1;
    int blocks = (int)(secs * FS / N);
    double ampOut = 0;
    for (int k = 0; k < blocks; ++k) {
      for (uint32_t i = 0; i < N; ++i) {
        double s = amp * std::sin(ph); ph += 2 * M_PI * freq / FS;
        b.iL[i] = (float)s; b.iR[i] = (float)s;
      }
      pl->process(pl, &pr);
      ampOut = goertzel(b.oL.data(), N, freq, FS);
    }
    return ampOut;
  }
};

static void setParam(const clap_plugin_t *pl, int id, double v) {
  InQueue q; q.n = 1; fillEv(q.evs[0], id, v);
  clap_input_events_t ev = {&q, InQueue::size, InQueue::get};
  Bufs b;
  clap_process_t pr = {};
  pr.frames_count = N; pr.in_events = &ev; pr.out_events = &OUTQ;
  pr.audio_inputs = &b.inB; pr.audio_inputs_count = 1;
  pr.audio_outputs = &b.outB; pr.audio_outputs_count = 1;
  pl->process(pl, &pr);
}

int main(int argc, char **argv) {
  const char *path = argc > 1 ? argv[1] : "DML-1176.clap";
  printf("== DML-1176 :: mini-host CLAP ==\n");
  for (int i = 0; i < P_N; ++i) {
    const char *hooks[] = {"DML_THR","DML_KNEE","DML_INGAIN","DML_ATTF","DML_RELSLOW",
                           "DML_ATKMIN","DML_ATKMAX","DML_RELMIN","DML_RELMAX",
                           // paso 13 (trafo/THD, all-in, agujas)
                           "DML_THD","DML_SATXS","DML_SATF","DML_OUTSAT","DML_HP",
                           "DML_ALLINATK","DML_ALLINTHD","DML_ALLINTHR","DML_ALLINMTR",
                           "DML_VUPRE","DML_VUF0","DML_GRUP","DML_GRDN","DML_CVSLEW","DML_SUSIN","DML_SUSDR"};
    for (auto h : hooks) if (getenv(h)) g_calhook = 1;
  }
  if (g_calhook)
    printf("  AVISO: hook de calibracion por entorno -> se omiten checks de\n"
           "         magnitud (barrer la rodilla sin romper build.sh)\n");

  void *lib = dlopen(path, RTLD_NOW);
  if (!lib) { printf("  FALLO: dlopen %s: %s\n", path, dlerror()); printf("RESULTADO: FALLOS\n"); return 1; }
  auto entry = (const clap_plugin_entry_t *)dlsym(lib, "clap_entry");
  CHECK(entry && entry->init("clap_host_test"), "entry + init");
  auto factory = (const clap_plugin_factory_t *)entry->get_factory(CLAP_PLUGIN_FACTORY_ID);
  CHECK(factory && factory->get_plugin_count(factory) == 1, "factory con 1 plugin");

  const clap_plugin_t *pl = factory->create_plugin(factory, &HOST, "com.DML.1176");
  CHECK(pl && pl->init(pl), "create + init (com.DML.1176)");

  auto *ports = (const clap_plugin_audio_ports_t *)pl->get_extension(pl, CLAP_EXT_AUDIO_PORTS);
  auto *params = (const clap_plugin_params_t *)pl->get_extension(pl, CLAP_EXT_PARAMS);
  auto *state = (const clap_plugin_state_t *)pl->get_extension(pl, CLAP_EXT_STATE);
  auto *gui = (const clap_plugin_gui_t *)pl->get_extension(pl, CLAP_EXT_GUI);
  CHECK(ports && params && state && gui, "extensiones audio-ports/params/state/gui");

  CHECK(pl->activate(pl, FS, 0xFFFFFFFFu, 0xFFFFFFFFu) && pl->start_processing(pl),
        "activate + start_processing");

  // --- audio ports ----------------------------------------------------------
  clap_audio_port_info_t pi;
  CHECK(ports->count(pl, false) == 1 && ports->get(pl, 0, false, &pi) &&
        pi.channel_count == 2 && (pi.flags & CLAP_AUDIO_PORT_IS_MAIN),
        "1 puerto stereo principal (in/out)");

  // --- params ---------------------------------------------------------------
  CHECK(params->count(pl) == P_N && P_N == 11,
        "params: 11 (dials + roquers + lecturas; SIN bypass: lo gestiona el host)");
  clap_param_info_t info;
  CHECK(params->get_info(pl, P_INPUT, &info) && info.min_value == 0 &&
        info.max_value == 10 && info.default_value == 5.0,
        "INPUT: info 0..10 default 5 (dial '24' ~ unity)");
  CHECK(params->get_info(pl, P_RATIO4, &info) &&
        (info.flags & CLAP_PARAM_IS_STEPPED), "RATIO 4: stepped (basculante)");
  CHECK(params->get_info(pl, P_RATIO20, &info) &&
        (info.flags & CLAP_PARAM_IS_STEPPED) && info.default_value == 0,
        "RATIO 20: stepped default fuera");
  CHECK(params->get_info(pl, P_GR, &info) &&
        (info.flags & CLAP_PARAM_IS_READONLY), "GR: READONLY (lectura)");
  double dv;
  CHECK(params->get_value(pl, P_METER, &dv) && dv == 0, "default METER=GR");

  char txt[64];
  double offv = 0;
  CHECK(params->value_to_text(pl, P_ATTACK, 1, txt, sizeof txt) && !strcmp(txt, "1"),
        "text: ATTACK 1 -> '1' (OFF fuera, decision 14-dic)");
  CHECK(!params->text_to_value(pl, P_ATTACK, "OFF", &offv),
        "text: ATTACK 'OFF' ahora RECHAZADO (rango 1..7)");
  CHECK(params->value_to_text(pl, P_METER, 2, txt, sizeof txt) && !strcmp(txt, "+4"),
        "text: METER 2 -> '+4'");
  double tv;
  CHECK(params->text_to_value(pl, P_METER, "+8", &tv) && tv == 1, "text: '+8' -> 1");
  CHECK(params->text_to_value(pl, P_INPUT, "7.3", &tv) && tv == 7.3, "text: '7.3' -> 7.3");
  CHECK(!params->text_to_value(pl, P_INPUT, "99", &tv), "text: fuera de rango rechazado");
  // Paso 20 (post-v0.2.0): ATTACK/RELEASE continuos: texto con decimal entre
  // cifras; en cifra del aparato (o casi) se muestra el entero impreso.
  CHECK(params->value_to_text(pl, P_ATTACK, 3.5, txt, sizeof txt) && !strcmp(txt, "3.5"),
        "text: ATTACK 3.5 -> '3.5' (dial continuo)");
  CHECK(params->value_to_text(pl, P_RELEASE, 4.02, txt, sizeof txt) && !strcmp(txt, "4"),
        "text: RELEASE 4.02 -> '4' (cifra del aparato)");
  CHECK(params->text_to_value(pl, P_ATTACK, "4.5", &tv) && tv == 4.5,
        "text: ATTACK '4.5' -> 4.5 (acepta fraccionario)");

  // --- audio: senal floja casi transparente (INPUT al unity) -----------------
  Runner R; R.pl = pl;
  Bufs b;
  double ampOut = R.run(&EMPTYQ, b, 0.02, 1.0);   // -34 dBFS
  CHECK(finiteBuf(b.oL.data(), N), "audio: muestras finitas");
  double grv; params->get_value(pl, P_GR, &grv);
  CHECK(grv < 0.5, "senal floja (-34 dBFS): GR < 0.5 dB (bajo rodilla)");
  double dBi = 20 * std::log10(0.02), dBo = 20 * std::log10(ampOut > 1e-9 ? ampOut : 1e-9);
  CHECK(std::fabs(dBo - dBi) < 1.0, "senal floja: ganancia ~0 dB (dial 5=24 unity)");

  // --- GR monotonica con el nivel + compresion con senal caliente ------------
  double prev = -1; bool mono = true;
  double amps[] = {0.02, 0.05, 0.1, 0.2, 0.4};
  double lastOutAmp = 0;
  for (double a : amps) {
    R.run(&EMPTYQ, b, a, 1.2);
    double gr; params->get_value(pl, P_GR, &gr);
    if (gr < prev - 1e-9) mono = false;
    prev = gr; lastOutAmp = goertzel(b.oL.data(), N, 1000, FS);
  }
  CHECK(mono, "GR monotonica creciente con el nivel");
  if (!g_calhook)
    CHECK(prev > 2.0, "senal caliente (-8 dBFS): GR > 2 dB");
  CHECK(lastOutAmp < 0.4, "senal caliente comprimida (salida < 0.4)");

  // (el antiguo check "bypass transparente" salio con P_BYPASS, 14-dic:
  //  el bypass es cosa del host — boton Bypass de REAPER — no del plugin)

  // --- estado save/load (params + nucleo DSP) ----------------------------------
  setParam(pl, P_INPUT, 7); setParam(pl, P_RATIO4, 0); setParam(pl, P_RATIO20, 1);
  setParam(pl, P_ATTACK, 5); setParam(pl, P_RELEASE, 2);
  R.run(&EMPTYQ, b, 0.25, 0.7);           // nucleo a medio comprimir
  MemOut mo; clap_ostream_t ost = {&mo, mo_write};
  CHECK(state->save(pl, &ost), "state: save");
  std::string dumped = mo.s;
  // continuar audio en la instancia original (referencia)
  Bufs bRef; std::vector<float> ref(N);
  double phRef = R.ph;
  {
    Runner R2; R2.pl = pl; R2.ph = phRef;
    // EXACTAMENTE un bloque (el que seguira la instancia cargada)
    R2.run(&EMPTYQ, bRef, 0.25, (1.5 * N) / FS);
    memcpy(ref.data(), bRef.oL.data(), N * sizeof(float));
  }
  const clap_plugin_t *pl2 = factory->create_plugin(factory, &HOST, "com.DML.1176");
  pl2->init(pl2); pl2->activate(pl2, FS, 0xFFFFFFFFu, 0xFFFFFFFFu); pl2->start_processing(pl2);
  MemIn mi{dumped.data(), dumped.size(), 0};
  clap_istream_t ist = {&mi, mi_read};
  CHECK(state->load(pl2, &ist), "state: load en instancia nueva");
  auto *params2 = (const clap_plugin_params_t *)pl2->get_extension(pl2, CLAP_EXT_PARAMS);
  auto *state2 = (const clap_plugin_state_t *)pl2->get_extension(pl2, CLAP_EXT_STATE);
  bool okLoad = true;
  double want[4] = {7, 0, 1, 5};
  int ids[4] = {P_INPUT, P_RATIO4, P_RATIO20, P_ATTACK};
  for (int i = 0; i < 4; ++i) {
    double v = 0; params2->get_value(pl2, ids[i], &v);
    if (v != want[i]) okLoad = false;
  }
  CHECK(okLoad, "load: params restaurados (INPUT 7, RATIO20 in, RATIO4 out, ATTACK 5)");
  // nucleo: procesar la misma senal en ambas instancias y comparar
  Bufs b2;
  clap_process_t pr = {}; pr.frames_count = N; pr.in_events = &EMPTYQ; pr.out_events = &OUTQ;
  pr.audio_inputs = &b2.inB; pr.audio_inputs_count = 1;
  pr.audio_outputs = &b2.outB; pr.audio_outputs_count = 1;
  double maxDiff = 0;
  // la instancia nueva recibe EXACTAMENTE el mismo bloque que el bloque de
  // referencia (misma fase inicial phRef): si el nucleo se restauro, el primer
  // bloque de salida coincide (tolerancia %.9g del stream + float)
  {
    double ph3 = phRef;
    for (uint32_t i = 0; i < N; ++i) {
      double s = 0.25 * std::sin(ph3); ph3 += 2 * M_PI * 1000 / FS;
      b2.iL[i] = (float)s; b2.iR[i] = (float)s;
    }
    pl2->process(pl2, &pr);
    for (uint32_t i = 0; i < N; ++i) {
      double d = std::fabs((double)b2.oL[i] - (double)ref[i]);
      if (d > maxDiff) maxDiff = d;
    }
  }
  printf("    (continuidad post-load: max dif %.2e)\n", maxDiff);
  CHECK(maxDiff < 1e-3, "load: nucleo DSP continuo (sin bombeo al reabrir)");

  // --- regression REAPER 14-dic: param por FLUSH sin process -------------------
  // Con el transporte parado, REAPER entrega el PARAM_VALUE via params.flush();
  // get_value debe reflejarlo YA (antes fallaba: lectura 0.5 tras set 0.7).
  {
    InQueue iq = {}; iq.n = 1; fillEv(iq.evs[0], P_INPUT, 7.0);
    clap_input_events_t iqSelf = {&iq, InQueue::size, InQueue::get};
    params->flush(pl, &iqSelf, &OUTQ);
    double vIn = 0;
    CHECK(params->get_value(pl, P_INPUT, &vIn) && vIn == 7.0,
          "flush(): param aplicado SIN process() (set en REAPER con transporte parado)");
  }

  // --- GUI --------------------------------------------------------------------
  CHECK(gui->is_api_supported(pl, CLAP_WINDOW_API_X11, false), "gui: X11 soportada");
  uint32_t gw, gh;
  CHECK(gui->get_size(pl, &gw, &gh) && gw == 1200 && gh == 222, "gui: tamano 1200x222");
  auto render = (int (*)(const char *, const double *))dlsym(lib, "dml1176_render_png");
  CHECK(render != nullptr, "simbolo dml1176_render_png");
  if (render) {
    CHECK(render("gui_default.png", nullptr) == 0, "render gui_default.png");
    double v[P_N];
    for (int i = 0; i < P_N; ++i) v[i] = PARAM_DEFS[i].def;
    v[P_INPUT] = 7; v[P_VU] = -6; v[P_GR] = 3;
    CHECK(render("gui_preview.png", v) == 0, "render gui_preview.png");
  }

  pl2->stop_processing(pl2); pl2->destroy(pl2);
  pl->stop_processing(pl); pl->destroy(pl);
  entry->deinit();
  dlclose(lib);

  printf("%s\n", g_fail ? "RESULTADO: FALLOS" : "RESULTADO: TODO OK");
  return g_fail;
}
