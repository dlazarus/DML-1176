#pragma once
#include <cairo/cairo.h>
#include "params.h"

// Interfaz minima que el editor usa para leer/escribir parametros y los
// medidores que produce el DSP.
struct UiSink {
  virtual double value(int id) = 0;
  virtual void setValueFromGui(int id, double v) = 0;
  virtual double meterVu() = 0;    // lectura VU (dBFS del lado medido)
  virtual double meterGr() = 0;    // reduccion de ganancia (dB, 0..20)
};

// Pinta la interfaz completa sobre cualquier cairo_t, en UNIDADES DE DISENO
// (panel 1080x200): el llamador aplica la escala. `tip` (nullptr = sin
// tooltip) dibuja el texto de valor flotante del widget bajo el raton.
void paint_ui(cairo_t *cr, const double v[P_N], double vuDb, double grDb,
              const char *tip, double tipx, double tipy);

// Editor X11 (ventana propia, incrustada por reparent como hacen
// Bitwig/REAPER con CLAP_WINDOW_API_X11). Metodo: docs/GUI-METHOD.md.
class Editor {
public:
  static Editor *create(UiSink *sink, bool floating);
  void destroy();
  bool setParent(unsigned long xid);
  void setTransient(unsigned long xid);
  void show();
  void hide();
  void wake(); // pide un repintado desde cualquier hilo (p. ej. on_process)

private:
  struct Impl;
  Impl *impl;
  Editor(Impl *i) : impl(i) {}
};
