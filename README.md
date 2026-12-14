# DML 1176

![DML-1176 — frontal 2U (render del propio plugin)](gui_default.png)

> [!NOTE]
> **Nota del autor:** no sé programar. Este plugin está hecho íntegramente con
> *vibe coding* (lo escriben agentes de IA bajo mi dirección, y yo lo pruebo a
> diario en REAPER). Tampoco soy un experto en GitHub: tenlo en cuenta al leer
> el código. Mi intención es compartir: como amante del software libre, quiero
> que cualquiera pueda usarlo, clonarlo y mejorarlo.

**DML 1176** es un plugin de audio en formato **[CLAP](https://clap.audio)**
para **Linux (x86‑64)**: un compresor/limitador inspirado en el clásico
**Universal Audio 1176LN** (el negro, *Limiting Amplifier*), escrito en C++17
con Cairo y X11 sin ningún framework.

> **Estado: v0.1.0 — primera publicación (preview).** Es 0.1.0 y no 1.0 a
> propósito: queda **en claro** — el comportamiento del vúmetro pendiente de
> corregir y el ajuste de gusto que irá saliendo con el uso real en mezclas.
> Cerrado ya: el smoke del flush (lectura de parámetros con el transporte
> parado) **PASADO en REAPER 7.84** el 14-dic (ver `test/test-reaper-dml1176.rpp`
> y `test/smoke_flush.lua`); y la calibración temporal:
> ataque y release clavados a spec con criterio tau-63,2 % medido sobre la propia GR: **ATAQUE**
> 5–816 µs por dial (con la dependencia de frecuencia del aparato: los graves
> atacan más lento) y **RELEASE** rápida **51 ms → 1.10 s** por dial, con
> doble constante (×4 tras señal sostenida, *transition time* 120 ms) como
> describe el manual de UAD; ambos anclados por checks de regresión
> (`dsp_test` 8b/9b) y verificados con el DML Chirimbolo. El
> frontal se diseñó en `mockup/index.html` (especificación congelada, v47) y
> se portó al plugin con el método híbrido (`docs/GUI-METHOD.md`): placa PNG
> incrustada para los estáticos + vectorial Cairo para los dinámicos (knobs,
> botones, aguja del medidor). El DSP se documentó contra manuales de
> servicio, el esquema UREI y papers de medidas ([MDPI Moore 2020, AES 142,
> ARP 2011, masonaudio]); las cifras y su cita están en `docs/RESEARCH.md`.

## Qué hace hoy

- Lazo **realimentado** (el detector va después de la reducción de ganancia,
  como el aparato), con ratios **medidas** (4→5.1, 8→8.2, 12→11.5, 20→20.5),
  rodilla suave que se endurece al subir el ratio y umbral que sube con él.
- **ATTACK** 20–800 µs dependiente del dial **y de la frecuencia** (los
  graves atacan más lento); **RELEASE** de doble constante
  (program-dependent): rápida tras transitorios, lenta tras señal sostenida,
  con *transition time* — como describe el manual del 1176 de UAD.
- **Transformador de entrada** modelado (saturación con flujo ∝ 1/f + HPF):
  el "grit" emerge al limitar graves (THD medida con el DML Chirimbolo:
  ~1.6 % a 1 kHz, ~15 % a 60 Hz en settings agresivos) y el modo
  **all-buttons-in** sube la distorsión ×3, añade lag al ataque y deja la
  aguja del medidor cerca de máximo.
- Cambios de parámetros sin clics (inercia del CV). (14-dic: el **bypass es
  del host** —botón Bypass de REAPER—, no del plugin: el aparato no tiene
  LED ni conmutador de bypass; el plugin tampoco.)
- Ventana X11 embebible de 1200×222 (formato 2U fiel) con aguja de balística
  VU clásica.

## Verdad de campo

```bash
./build.sh            # -> 6x "RESULTADO: TODO OK" (bateria DSP + 4 probes
                      #    + mini-host CLAP)
./build.sh install    # -> ~/.clap/dml1176.clap
```

Sondas de medición incluidas (tablas CSV a stdout, con invariantes):
`build/probe_response` (GR vs nivel × ratio), `build/probe_times` (ataques y
releases reales por dial), `build/probe_clicks` (peor salto en cambios
calientes), `build/probe_wav` (pistas de prueba a `build/wav_*.wav`).

Batería de escucha a ciegas para calibrar a oreja:

```bash
./tools/battery.sh                       # pista sintética interna
./tools/battery.sh mi-toma.wav           # con tu material (respeta su SR)
BLIND=1 ./tools/battery.sh mi-toma.wav   # baraja: puntúa sin ver la receta;
                                         # la clave, en INDEX.txt (no abrir
                                         # hasta terminar)
```
Integración objetiva con el [DML Chirimbolo](https://github.com/dlazarus/dml-chirimbolo):

```bash
CHIRIMBOLO_MEASURE=thd ../dml-chirimbolo/build/chirimbolo-cli build/dml1176.clap --param 2=0
```

## Frontal (congelado en `mockup/index.html` v47)

- **INPUT** y **OUTPUT**: perillas grandes con la escala de puntos y cifras
  0…48/∞ del frontal con **taper logarítmico** como los potenciómetros
  originales («AUDIO TAPER»): en el mínimo hay **silencio total** (−∞
  concentrado en un recorrido corto del pote); 12 h = unity; arriba, la
  ganancia calibrada según documentación. **Interacción estándar**
  (decisión 14-dic): girar a la
  derecha / rueda arriba = más; el puntero sigue al ratón. (La serigrafía
  conserva la escala del aparato, que crece al revés: a las 12 h —unity—
  coinciden; fuera de ahí los números son decorativos. Los valores del dial
  no son dB).
- **ATTACK** y **RELEASE**: perillas pequeñas con sus cifras 1–7, sin OFF
  (decisión 14-dic: el attack del aparato no lleva OFF; para «sin
  compresión» se sacan los cuatro botones RATIO).
- **RATIO**: cuatro botones basculantes 4 / 8 / 12 / 20, pulsables de forma
  independiente (incluido el mítico *«all buttons in»*).
- **Medidor** ámbar con aguja: doble escala VU/GR, arco rojo, conmutador
  **METER** (GR / +8 / +4 / OFF). (Sin LED de bypass: decisión 14-dic.)
- Ventana horizontal (2U fiel, 5.4:1). Las serigrafías son reproducción de
  las originales: se mantienen como homenaje educativo, con el mismo criterio
  que en dml-1073 (ver "Licencia y marcas").

## Requisitos

- Linux x86‑64 con `libcairo` y `libX11` (GUI bajo Wayland vía XWayland).
- Un host CLAP; el host de referencia es **REAPER 7.84+**.

## Licencia y marcas

- Código: **GPL‑3.0** (ver `LICENSE`).
- **DML 1176 es un proyecto independiente, educativo y no comercial.** Está
  *inspirado* en el 1176LN; no está afiliado, autorizado ni respaldado por
  Universal Audio ni por ninguna otra marca. «1176», «1176LN», «Limiting
  Amplifier» y «Universal Audio» son marcas de sus respectivos propietarios.
  El frontal se serigrafia con la marca **DML-AUDIO** (sin logo ni wordmark de
  Universal Audio); la leyenda «1176LN LIMITING AMPLIFIER» se conserva como
  descriptor del aparato que el modelo emula, con la nota de no afiliación de
  arriba — el mismo criterio que en dml-1073. Si algún titular de marca lo
  solicita, se retira. Las fotos y documentos de referencia viven en
  `docs/ref/`, fuera del historial de git.
