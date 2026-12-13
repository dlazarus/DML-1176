// ---------------------------------------------------------------------------
// DML-1176 — GUI hibrida (metodo en docs/GUI-METHOD.md):
//   * placa de fondo = PNG exportada del mockup CONGELADO v47
//     (src/assets/plate.png 2x, incrustada via build/plate_png.h por CMake);
//   * lo dinamico (punteros, roquers, aguja del VU, LED bypass, tooltips)
//     se pinta en vector con los colores de src/theme.h y la geometria de
//     src/layout.h.
// Editor X11 con doble buffer y coalescedo de motions (mismo patron que
// DML-206xqp / 1073). Aguja: repintado periodico (33 ms) + wake() desde
// on_process cuando el medidor cambia.
// ---------------------------------------------------------------------------
#include "gui.h"
#include "layout.h"
#include "theme.h"

#include <cairo/cairo.h>
#include <cairo/cairo-xlib.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>

#if __has_include("plate_png.h")
#  include "plate_png.h"
#else
static const unsigned char g_plate_png[1] = {0};
static const unsigned g_plate_png_len = 0;
#endif

#include <atomic>
#include <chrono>
#include <cmath>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_PI_2
#define M_PI_2 1.57079632679489661923
#endif
#include <cstdio>
#include <cstring>
#include <mutex>
#include <poll.h>
#include <thread>

#define EXPORT __attribute__((visibility("default")))

namespace {

// HEX(h) de theme.h expande a tres dobles 0..1; aqui los necesitamos como
// triplas almacenables:
struct Col { double r, g, b; };
constexpr Col colOf(unsigned h) {
  return { ((h >> 16) & 255) / 255.0, ((h >> 8) & 255) / 255.0, (h & 255) / 255.0 };
}
void setCol(cairo_t *cr, Col c) { cairo_set_source_rgb(cr, c.r, c.g, c.b); }
void setColA(cairo_t *cr, Col c, double a) { cairo_set_source_rgba(cr, c.r, c.g, c.b, a); }

void text(cairo_t *cr, const char *s, double x, double y, double size, Col c,
          bool center = false) {
  cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
  cairo_set_font_size(cr, size);
  if (center) {
    cairo_text_extents_t te;
    cairo_text_extents(cr, s, &te);
    x -= te.width / 2 + te.x_bearing;
  }
  setCol(cr, c);
  cairo_move_to(cr, x, y);
  cairo_show_text(cr, s);
}

// ---- placa (PNG incrustado, decodificado y cacheado una vez) ----
cairo_surface_t *plate_surface() {
  static cairo_surface_t *s = nullptr;
  static bool tried = false;
  if (!tried) {
    tried = true;
    struct Ctx { const unsigned char *p; size_t n, off; } ctx = {g_plate_png, g_plate_png_len, 0};
    auto readCb = [](void *cl, unsigned char *d, unsigned int len) -> cairo_status_t {
      Ctx *c = (Ctx *)cl;
      if (c->off + len > c->n) return CAIRO_STATUS_READ_ERROR;
      memcpy(d, c->p + c->off, len); c->off += len;
      return CAIRO_STATUS_SUCCESS;
    };
    if (g_plate_png_len > 8) {
      s = cairo_image_surface_create_from_png_stream(readCb, &ctx);
      if (cairo_surface_status(s) != CAIRO_STATUS_SUCCESS) {
        cairo_surface_destroy(s); s = nullptr;
      }
    }
  }
  return s;
}

void rrect(cairo_t *cr, double x, double y, double w, double h, double r) {
  cairo_new_path(cr);
  cairo_arc(cr, x + w - r, y + r,     r, -M_PI_2, 0);
  cairo_arc(cr, x + w - r, y + h - r, r, 0, M_PI_2);
  cairo_arc(cr, x + r,     y + h - r, r, M_PI_2, M_PI);
  cairo_arc(cr, x + r,     y + r,     r, M_PI, 3 * M_PI_2);
  cairo_close_path(cr);
}

// ---- punteros de perilla (el cuerpo ya esta horneado en la placa) ----
void drawKnobMark(cairo_t *cr, const KnobUI &k, double aDeg) {
  double a = aDeg * D2R_M;
  double sx = sin(a), sy = -cos(a);              // direccion del angulo (0 = 12h)
  if (k.big) {
    // raya blanca SOLO en la falda: de rC+3 a rS-3, ancho 4, extremos red.
    double r0 = k.rC + PTR_INNER, r1 = k.rS - PTR_INNER;
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_width(cr, PTR_W);
    setCol(cr, colOf(C_POINTER));
    cairo_move_to(cr, k.cx + r0 * sx, k.cy + r0 * sy);
    cairo_line_to(cr, k.cx + r1 * sx, k.cy + r1 * sy);
    cairo_stroke(cr);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_BUTT);
  } else {
    // circulito dentro de la copa metalica (aro claro, relleno translucido)
    double r = k.rC - DOT_RAD_OFF;
    double x = k.cx + r * sx, y = k.cy + r * sy;
    cairo_set_source_rgba(cr, 1, 1, 1, 0.15);
    cairo_arc(cr, x, y, DOT_R, 0, 2 * M_PI); cairo_fill(cr);
    setCol(cr, colOf(C_DOT_RING));
    cairo_set_line_width(cr, DOT_RING);
    cairo_arc(cr, x, y, DOT_R, 0, 2 * M_PI); cairo_stroke(cr);
  }
}

// ---- roquers basculantes (RATIO y METER) sobre el slot horneado ----------
// Arriba: relieve claro con sombra dura. Abajo (pulsado): hondo oscuro +
// leve illumination calida (los "ratio iluminados" del plan: el basculante
// activo se nota de lejos sin desentonar del frontal negro).
void drawRock(cairo_t *cr, const RockUI &rk, bool down, bool glow) {
  double x = rk.x, y = rk.y + (down ? 2 : 0), w = rk.w, h = rk.h;
  if (!down) {  // sombra dura debajo (box-shadow 0 2px 5px del mockup)
    setColA(cr, (Col){0, 0, 0}, 0.55);
    rrect(cr, x - 1, y + 1.5, w + 2, h + 2.5, 5); cairo_fill(cr);
  }
  cairo_pattern_t *g = cairo_pattern_create_linear(x, 0, x + w, 0);
  if (down) {
    cairo_pattern_add_color_stop_rgb(g, 0.00, HEX(C_ROCK_DOWN));
    cairo_pattern_add_color_stop_rgb(g, 0.55, HEX(C_ROCK_DOWN2));
    cairo_pattern_add_color_stop_rgb(g, 1.00, 0.090, 0.094, 0.110); // #17181c
  } else {
    cairo_pattern_add_color_stop_rgb(g, 0.00, HEX(C_ROCK_LO));
    cairo_pattern_add_color_stop_rgb(g, 0.40, HEX(C_ROCK_HI));
    cairo_pattern_add_color_stop_rgb(g, 0.72, HEX(C_ROCK_FACE));
    cairo_pattern_add_color_stop_rgb(g, 1.00, HEX(C_ROCK_LO));
  }
  rrect(cr, x, y, w, h, 4);
  cairo_set_source(cr, g); cairo_fill(cr);
  cairo_pattern_destroy(g);
  if (down) {
    setColA(cr, (Col){1, 0.86, 0.60}, 0.16);        // glow calido del pulsado
    cairo_set_line_width(cr, 1.0);
    rrect(cr, x + 0.7, y + 0.7, w - 1.4, h - 1.4, 3.4); cairo_stroke(cr);
    setColA(cr, (Col){0, 0, 0}, 0.9);               // aro negro del hundido
    cairo_set_line_width(cr, 1.0);
    rrect(cr, x - 0.5, y - 0.5, w + 1, h + 1, 4.5); cairo_stroke(cr);
  } else {
    setColA(cr, (Col){1, 1, 1}, 0.22);              // brillo superior interior
    cairo_set_line_width(cr, 1.0);
    cairo_move_to(cr, x + 3, y + 1); cairo_line_to(cr, x + w - 3, y + 1);
    cairo_stroke(cr);
    (void)glow;   // el glow solo aplica al pulsado (ratio iluminados)
  }
}

// ---- LED de bypass (extra del plugin; sin serigrafia, canto izquierdo) ----
void drawLed(cairo_t *cr, double x, double y, double r, bool on) {
  // aro/bezel para que se lea con la placa negra
  setCol(cr, colOf(C_LED_RIM));
  cairo_arc(cr, x, y, r + 1.6, 0, 2 * M_PI); cairo_fill(cr);
  if (on) {
    cairo_pattern_t *g = cairo_pattern_create_radial(x - r * 0.3, y - r * 0.35, r * 0.1, x, y, r * 2.4);
    cairo_pattern_add_color_stop_rgba(g, 0.0, 1, 0.35, 0.28, 0.55);
    cairo_pattern_add_color_stop_rgba(g, 1.0, 1, 0.15, 0.10, 0.0);
    cairo_set_source(cr, g);
    cairo_arc(cr, x, y, r * 2.4, 0, 2 * M_PI); cairo_fill(cr);
    cairo_pattern_destroy(g);
  }
  cairo_pattern_t *g = cairo_pattern_create_radial(x - r * 0.32, y - r * 0.36, r * 0.1, x, y, r);
  if (on) {
    cairo_pattern_add_color_stop_rgb(g, 0.00, 1.00, 0.70, 0.64);
    cairo_pattern_add_color_stop_rgb(g, 0.45, 1.00, 0.14, 0.09);
    cairo_pattern_add_color_stop_rgb(g, 1.00, 0.61, 0.06, 0.02);
  } else {
    cairo_pattern_add_color_stop_rgb(g, 0.00, 0.40, 0.41, 0.44);
    cairo_pattern_add_color_stop_rgb(g, 0.55, 0.26, 0.27, 0.29);
    cairo_pattern_add_color_stop_rgb(g, 1.00, 0.149, 0.153, 0.169); // #26272b
  }
  cairo_set_source(cr, g);
  cairo_arc(cr, x, y, r, 0, 2 * M_PI); cairo_fill(cr);
  cairo_pattern_destroy(g);
}

// ---- aguja del medidor (pivote OCULTO en la banda negra; la placa ya trae
// la mascara, pintamos la aguja encima: la base cae sobre el negro) ----
void drawNeedle(cairo_t *cr, double aDeg) {
  // La aguja SOLO es visible sobre la cara ambar: en el mockup la mascara
  // negra va en el DOM despues de la aguja y tapa la base (y el pivot).
  // Aqui la mascara esta horneada en la placa, asi que recortamos la
  // pintura vectorial a la cara (mismo efecto).
  cairo_save(cr);
  cairo_rectangle(cr, GLASS_X, GLASS_Y, GLASS_W, GLASS_H * FACE_FRAC);
  cairo_clip(cr);
  double px = GLASS_X + PVX, py = GLASS_Y + PVY;
  double a = aDeg * D2R_M;
  double ux = sin(a), uy = -cos(a);            // hacia la punta
  double vx = cos(a), vy = sin(a);             // perpendicular
  double wb = NEEDLE_W / 2, wt = NEEDLE_TIP / 2, L = NEEDLE_LEN;
  cairo_set_source_rgba(cr, 0, 0, 0, 0.45);    // sombra suave (box-shadow del mockup)
  cairo_move_to(cr, px + vx * (wb + 0.7) + ux * 0.7, py + vy * (wb + 0.7) + uy * 0.7);
  cairo_line_to(cr, px + ux * L + vx * (wt + 0.7) + ux * 0.7, py + uy * L + vy * (wt + 0.7) + uy * 0.7);
  cairo_line_to(cr, px + ux * L - vx * (wt + 0.7) + ux * 0.7, py + uy * L - vy * (wt + 0.7) + uy * 0.7);
  cairo_line_to(cr, px - vx * (wb + 0.7) + ux * 0.7, py - vy * (wb + 0.7) + uy * 0.7);
  cairo_close_path(cr); cairo_fill(cr);
  setCol(cr, colOf(C_NEEDLE));
  cairo_move_to(cr, px + vx * wb, py + vy * wb);
  cairo_line_to(cr, px + ux * L + vx * wt, py + uy * L + vy * wt);
  cairo_line_to(cr, px + ux * L - vx * wt, py + uy * L - vy * wt);
  cairo_line_to(cr, px - vx * wb, py - vy * wb);
  cairo_close_path(cr); cairo_fill(cr);
  cairo_restore(cr);
}

// ---- tooltip de valor (texto flotante bajo el raton) ----
void drawTip(cairo_t *cr, const char *tip, double x, double y) {
  cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
  cairo_set_font_size(cr, 13);
  cairo_text_extents_t te; cairo_text_extents(cr, tip, &te);
  double bx = x + 14, by = y - 10, w = te.width + 14, h = 22;
  if (bx + w > DESIGN_W - 4) bx = x - 14 - w;
  setColA(cr, (Col){0.04, 0.04, 0.05}, 0.92);
  rrect(cr, bx, by, w, h, 4); cairo_fill(cr);
  setColA(cr, (Col){1, 1, 1}, 0.18);
  cairo_set_line_width(cr, 1);
  rrect(cr, bx, by, w, h, 4); cairo_stroke(cr);
  text(cr, tip, bx + 7, by + 16, 13, colOf(C_SCR));
}

// Texto de valor de cada widget (hover). indices de KNOBS/ROCKS de layout.h.
const char *widgetTip(char buf[48], const double *v, int kind, int idx) {
  static const char *METER_LBL[4] = {"GR", "+8", "+4", "OFF"};
  static const int RATIO_LBL[4] = {20, 12, 8, 4};   // orden ROCKS[0..3] arriba-abajo
  if (kind == 0) {                       // perilla
    int pid = KNOBS[idx].param;
    double val = v[pid];
    if (pid == P_ATTACK)
      snprintf(buf, 48, val < 1 ? "ATTACK: OFF" : "ATTACK: %d", (int)(val + 0.5));
    else if (pid == P_RELEASE)
      snprintf(buf, 48, "RELEASE: %d", (int)(val + 0.5));
    else
      snprintf(buf, 48, "%s: %.1f", pid == P_INPUT ? "INPUT" : "OUTPUT", val);
  } else if (kind == 1) {                // rocker
    if (ROCKS[idx].param == P_METER)
      snprintf(buf, 48, "METER: %s", METER_LBL[idx - 4]);
    else
      snprintf(buf, 48, "RATIO %d: %s", RATIO_LBL[idx],
               v[ROCKS[idx].param] > 0.5 ? "pulsado" : "fuera");
  } else {
    snprintf(buf, 48, "%s", v[P_BYPASS] > 0.5 ? "BYPASS (clic: procesar)"
                                              : "PROCESANDO (clic: bypass)");
  }
  return buf;
}

} // namespace

// pinta en UNIDADES DE DISENO (1080x200): el llamador aplica la escala
void paint_ui(cairo_t *cr, const double v[P_N], double vuDb, double grDb,
              const char *tip, double tipx, double tipy) {
  cairo_surface_t *plate = plate_surface();
  if (plate) {
    cairo_save(cr);
    cairo_scale(cr, DESIGN_W / cairo_image_surface_get_width(plate),
                    DESIGN_H / cairo_image_surface_get_height(plate));
    cairo_set_source_surface(cr, plate, 0, 0);
    cairo_paint(cr);
    cairo_restore(cr);
  } else {   // sin placa incrustada: al menos el fondo, para no pintar basura
    cairo_set_source_rgb(cr, HEX(C_PANEL));
    cairo_paint(cr);
  }

  // roquers: los pulsados van "abajo" (y 2px) y con glow calido ("ratio
  // iluminados": el basculante activo del limitador se distingue de lejos)
  for (int i = 0; i < 8; ++i) {
    bool down = rock_down(v, i);
    drawRock(cr, ROCKS[i], down, down);
  }

  // LED bypass: iluminado = procesando
  drawLed(cr, LED_BYP_X, LED_BYP_Y, LED_BYP_R, v[P_BYPASS] < 0.5);

  // punteros de las cuatro perillas
  for (int i = 0; i < 4; ++i)
    drawKnobMark(cr, KNOBS[i], knobAngle(KNOBS[i].param, v[KNOBS[i].param]));

  // aguja del medidor
  drawNeedle(cr, needleAngle((int)(v[P_METER] + 0.5), vuDb, grDb));

  if (tip && *tip) drawTip(cr, tip, tipx, tipy);
}

// ---------------------------------------------------------------------------
// render PNG standalone (mini-host / A-B con el mockup): tamano de DISENO
// 1080x200 para comparar pixel a pixel con captura 1x del mockup.
// v = NULL -> defaults del plugin (aguja en reposo).
// ---------------------------------------------------------------------------
extern "C" EXPORT int dml1176_render_png(const char *path, const double *v) {
  double vals[P_N];
  for (int i = 0; i < P_N; ++i) vals[i] = v ? v[i] : dml_default(i);
  double vu = v ? v[P_VU] : 0.0, gr = v ? v[P_GR] : 0.0;
  cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, (int)DESIGN_W, (int)DESIGN_H);
  cairo_t *cr = cairo_create(s);
  paint_ui(cr, vals, vu, gr, nullptr, 0, 0);
  cairo_destroy(cr);
  int st = cairo_surface_write_to_png(s, path);
  cairo_surface_destroy(s);
  return st == CAIRO_STATUS_SUCCESS ? 0 : 1;
}

// ---------------------------------------------------------------------------
// Editor X11 (ventana bajo XWayland; reparent para DAWs)
// ---------------------------------------------------------------------------
struct Editor::Impl {
  UiSink *sink = nullptr;
  bool floating = false;
  Display *dpy = nullptr;
  int scr = 0;
  Window win = 0;
  cairo_surface_t *surf = nullptr;
  cairo_surface_t *buf = nullptr;
  std::atomic<bool> running{false};
  std::thread th;
  Atom atomRedraw = 0, atomDelete = 0;

  int dragKnob = -1;
  double dragStartY = 0, dragStartV = 0;
  unsigned long lastPressMs = 0;
  int lastPressKnob = -1;
  bool needPaint = false;
  long long lastPaintMs = 0;
  bool hoverOn = false; double mouseX = 0, mouseY = 0;   // unidades de diseno

  double val(int i) { return sink->value(i); }
  void setVal(int i, double v) {
    double lo = dml_min(i), hi = dml_max(i);
    if (dml_is_ratio(i) || i == P_BYPASS) v = v > 0.5 ? 1 : 0;
    else { if (v < lo) v = lo; if (v > hi) v = hi; }
    sink->setValueFromGui(i, v);
  }

  // --- hit-test en unidades de diseno ---
  int hitKnob(double x, double y) {
    for (int i = 0; i < 4; ++i) {
      double dx = x - KNOBS[i].cx, dy = y - KNOBS[i].cy;
      double rr = KNOBS[i].rS + 6;
      if (dx * dx + dy * dy <= rr * rr) return i;
    }
    return -1;
  }
  int hitRock(double x, double y) {
    for (int i = 0; i < 8; ++i)
      if (x >= ROCKS[i].x - 3 && x <= ROCKS[i].x + ROCKS[i].w + 3 &&
          y >= ROCKS[i].y - 3 && y <= ROCKS[i].y + ROCKS[i].h + 5) return i;
    return -1;
  }
  bool hitLed(double x, double y) {
    double dx = x - LED_BYP_X, dy = y - LED_BYP_Y;
    return dx * dx + dy * dy <= LED_BYP_HIT * LED_BYP_HIT;
  }

  unsigned long nowMs() {
    return (unsigned long)(std::chrono::duration_cast<std::chrono::milliseconds>(
                             std::chrono::steady_clock::now().time_since_epoch())
                             .count());
  }

  void paint() {
    if (!surf || !buf) return;
    double v[P_N];
    for (int i = 0; i < P_N; ++i) v[i] = val(i);
    double vu = sink->meterVu(), gr = sink->meterGr();

    // tooltip del widget bajo el raton (texto de valor opcional)
    char tip[48] = ""; double tx = 0, ty = 0;
    if (hoverOn) {
      int k = hitKnob(mouseX, mouseY);
      if (k >= 0) widgetTip(tip, v, 0, k), tx = mouseX, ty = mouseY;
      else {
        int r = hitRock(mouseX, mouseY);
        if (r >= 0) widgetTip(tip, v, 1, r), tx = mouseX, ty = mouseY;
        else if (hitLed(mouseX, mouseY)) widgetTip(tip, v, 2, 0), tx = mouseX, ty = mouseY;
      }
    }

    XLockDisplay(dpy);
    cairo_t *cb = cairo_create(buf);
    cairo_scale(cb, UI_SCALE, UI_SCALE);
    paint_ui(cb, v, vu, gr, *tip ? tip : nullptr, tx, ty);
    cairo_destroy(cb);
    cairo_surface_flush(buf);
    cairo_t *cw = cairo_create(surf);
    cairo_set_source_surface(cw, buf, 0, 0);
    cairo_paint(cw);
    cairo_destroy(cw);
    cairo_surface_flush(surf);
    XFlush(dpy);
    XUnlockDisplay(dpy);
    lastPaintMs = (long long)nowMs();
  }

  // gesto de arrastre del mockup: v = v0 + s*(y0-y)*max/280; grandes: subir
  // BAJA (la escala 0..48/oo crece antihorario); pequenos: subir SUBE.
  // `state` = mascara de modificadores X11 del ButtonPress (ctrl/alt en
  // roquers RATIO = aditivo, igual que ctrl-click en el mockup).
  void onButton(double x, double y, int button, bool press, unsigned state) {
    x /= UI_SCALE; y /= UI_SCALE;
    if (button == 4 || button == 5) {          // rueda: nudge fino
      if (!press) return;
      int k = hitKnob(x, y);
      if (k < 0) return;
      int pid = KNOBS[k].param;
      double range = dml_max(pid) - dml_min(pid);
      double dir = button == 4 ? 1.0 : -1.0;
      setVal(pid, val(pid) + dir * range * 0.02);
      paint();
      return;
    }
    if (button != 1) return;
    if (press) {
      unsigned long t = nowMs();
      int k = hitKnob(x, y);
      if (k >= 0) {
        int pid = KNOBS[k].param;
        if (k == lastPressKnob && t - lastPressMs < 350) {   // doble clic -> default
          setVal(pid, dml_default(pid));
          lastPressKnob = -1;
          paint();
          return;
        }
        lastPressKnob = k; lastPressMs = t;
        dragKnob = k;
        dragStartY = y; dragStartV = val(pid);
        return;
      }
      int r = hitRock(x, y);
      if (r >= 0) {
        if (ROCKS[r].param == P_METER) {
          setVal(P_METER, r - 4);
        } else {
          // fiel al mockup: clic normal = exclusivo; ctrl/alt = aditivo
          // (permite montar el all-buttons-in). Clic en el UNICO pulsado lo
          // suelta: el hardware permite dejar los 4 fuera (ratio=0 = sin
          // limitacion; lo define el DSP del paso 11).
          int bit = 32 >> r;                        // r0=20 r1=12 r2=8 r3=4
          bool additive = state & (ControlMask | Mod1Mask);
          double p[P_N];
          for (int i = 0; i < P_N; ++i) p[i] = val(i);
          int mask = dml_ratio_mask(p);
          if (additive) mask ^= bit;
          else mask = (mask == bit) ? 0 : bit;
          setVal(P_RATIO4,  (mask & 4)  ? 1 : 0);
          setVal(P_RATIO8,  (mask & 8)  ? 1 : 0);
          setVal(P_RATIO12, (mask & 16) ? 1 : 0);
          setVal(P_RATIO20, (mask & 32) ? 1 : 0);
        }
        paint();
        return;
      }
      if (hitLed(x, y)) { setVal(P_BYPASS, val(P_BYPASS) > 0.5 ? 0 : 1); paint(); return; }
    } else {
      dragKnob = -1;
    }
  }

  void onMotion(double x, double y) {
    x /= UI_SCALE; y /= UI_SCALE;
    mouseX = x; mouseY = y; hoverOn = true;
    if (dragKnob < 0) { needPaint = true; return; }   // hover -> tooltip
    int pid = KNOBS[dragKnob].param;
    double s = KNOBS[dragKnob].big ? -1 : 1;
    double range = dml_max(pid) - dml_min(pid);
    double nv = dragStartV + s * (dragStartY - y) * range / 280.0;
    setVal(pid, nv);
    needPaint = true;
  }

  void loop() {
    pollfd pf; pf.fd = ConnectionNumber(dpy); pf.events = POLLIN;
    while (running.load()) {
      int pr = poll(&pf, 1, 60);
      (void)pr;
      XLockDisplay(dpy);
      while (XPending(dpy)) {
        XEvent ev;
        XNextEvent(dpy, &ev);
        XUnlockDisplay(dpy);
        bool repaint = false;
        switch (ev.type) {
          case Expose:
            if (ev.xexpose.window == win && ev.xexpose.count == 0) repaint = true;
            break;
          case ClientMessage:
            if (ev.xclient.window == win) {
              if ((Atom)ev.xclient.data.l[0] == atomRedraw) repaint = true;
              else if ((Atom)ev.xclient.data.l[0] == atomDelete) running = false;
            }
            break;
          case ButtonPress:
            if (ev.xbutton.window == win) onButton(ev.xbutton.x, ev.xbutton.y, ev.xbutton.button, true, ev.xbutton.state);
            break;
          case ButtonRelease:
            if (ev.xbutton.window == win) onButton(ev.xbutton.x, ev.xbutton.y, ev.xbutton.button, false, 0);
            break;
          case MotionNotify:
            if (ev.xmotion.window == win) {
              while (XPending(dpy)) {
                XEvent peek;
                XPeekEvent(dpy, &peek);
                if (peek.type != MotionNotify || peek.xmotion.window != win) break;
                XNextEvent(dpy, &ev);
              }
              onMotion(ev.xmotion.x, ev.xmotion.y);
            }
            break;
          case LeaveNotify:
            hoverOn = false; repaint = true;
            break;
          case ConfigureNotify:
            repaint = true;
            break;
          default: break;
        }
        if (repaint) paint();
        XLockDisplay(dpy);
      }
      XUnlockDisplay(dpy);
      if (needPaint) { needPaint = false; paint(); }
      if (nowMs() - lastPaintMs > 33) paint();   // balistica de la aguja (~30 fps)
    }
  }
};

Editor *Editor::create(UiSink *sink, bool floating) {
  static std::once_flag itOnce;
  std::call_once(itOnce, [] { XInitThreads(); });

  Display *dpy = XOpenDisplay(nullptr);
  if (!dpy) return nullptr;

  Impl *im = new Impl();
  im->sink = sink;
  im->floating = floating;
  im->dpy = dpy;
  im->scr = DefaultScreen(dpy);

  im->atomRedraw = XInternAtom(dpy, "DML_REDRAW", False);
  im->atomDelete = XInternAtom(dpy, "WM_DELETE_WINDOW", False);

  XSetWindowAttributes at = {};
  XColor bgc = {};
  bgc.red = 0x14 * 257; bgc.green = 0x14 * 257; bgc.blue = 0x16 * 257;  // --panel-bg
  XAllocColor(dpy, DefaultColormap(dpy, im->scr), &bgc);
  at.background_pixel = bgc.pixel;
  at.event_mask = ExposureMask | ButtonPressMask | ButtonReleaseMask |
                  PointerMotionMask | LeaveWindowMask | StructureNotifyMask |
                  FocusChangeMask;
  Window w = XCreateWindow(dpy, RootWindow(dpy, im->scr), 0, 0, WIN_W, WIN_H, 0,
                           DefaultDepth(dpy, im->scr), InputOutput,
                           DefaultVisual(dpy, im->scr),
                           CWBackPixel | CWEventMask, &at);
  im->win = w;

  if (floating) {
    XStoreName(dpy, w, "DML-1176");
    XSetWMProtocols(dpy, w, &im->atomDelete, 1);
  } else {
    Atom ei = XInternAtom(dpy, "_XEMBED_INFO", False);
    long info[2] = {0, 0};
    XChangeProperty(dpy, w, ei, ei, 32, PropModeReplace, (unsigned char *)info, 2);
    XSizeHints sh = {};
    sh.flags = PMinSize | PMaxSize;
    sh.min_width = sh.max_width = WIN_W;
    sh.min_height = sh.max_height = WIN_H;
    XSetWMNormalHints(dpy, w, &sh);
  }

  im->surf = cairo_xlib_surface_create(dpy, w, DefaultVisual(dpy, im->scr), WIN_W, WIN_H);
  im->buf = cairo_image_surface_create(CAIRO_FORMAT_RGB24, WIN_W, WIN_H);

  im->running = true;
  im->th = std::thread([im] { im->loop(); });

  return new Editor(im);
}

void Editor::destroy() {
  Impl *im = impl;
  if (!im) return;
  im->running = false;
  if (im->th.joinable()) im->th.join();
  if (im->buf) cairo_surface_destroy(im->buf);
  if (im->surf) cairo_surface_destroy(im->surf);
  if (im->win) XDestroyWindow(im->dpy, im->win);
  if (im->dpy) XCloseDisplay(im->dpy);
  delete im;
  delete this;
}

bool Editor::setParent(unsigned long xid) {
  XLockDisplay(impl->dpy);
  XReparentWindow(impl->dpy, impl->win, (Window)xid, 0, 0);
  XFlush(impl->dpy);
  XUnlockDisplay(impl->dpy);
  wake();
  return true;
}

void Editor::setTransient(unsigned long xid) {
  XLockDisplay(impl->dpy);
  Window w = (Window)xid;
  Atom a = XInternAtom(impl->dpy, "WM_TRANSIENT_FOR", False);
  XChangeProperty(impl->dpy, impl->win, a, XA_WINDOW, 32, PropModeReplace,
                  (unsigned char *)&w, 1);
  XUnlockDisplay(impl->dpy);
}

void Editor::show() {
  XLockDisplay(impl->dpy);
  XMapRaised(impl->dpy, impl->win);
  XFlush(impl->dpy);
  XUnlockDisplay(impl->dpy);
  wake();
}

void Editor::hide() {
  XLockDisplay(impl->dpy);
  XUnmapWindow(impl->dpy, impl->win);
  XFlush(impl->dpy);
  XUnlockDisplay(impl->dpy);
}

void Editor::wake() {
  if (!impl || !impl->dpy) return;
  XLockDisplay(impl->dpy);
  XEvent ev = {};
  ev.xclient.type = ClientMessage;
  ev.xclient.window = impl->win;
  ev.xclient.message_type = impl->atomRedraw;
  ev.xclient.format = 32;
  ev.xclient.data.l[0] = (long)impl->atomRedraw;
  XSendEvent(impl->dpy, impl->win, False, 0, &ev);
  XUnlockDisplay(impl->dpy);
}
