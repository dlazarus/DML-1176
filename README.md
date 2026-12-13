# DML 1176

> [!NOTE]
> **Nota del autor:** no sé programar. Este plugin está hecho íntegramente con
> *vibe coding* (lo escriben agentes de IA bajo mi dirección, y yo lo pruebo a
> diario en REAPER). Tampoco soy un experto en GitHub: tenlo en cuenta al leer
> el código. Mi intención es compartir: como amante del software libre, quiero
> que cualquiera pueda usarlo, clonarlo y mejorarlo.

**DML 1176** es un plugin de audio en formato **[CLAP](https://clap.audio)**
para **Linux (x86‑64)**: un compresor/limitador inspirado en el clásico
**Universal Audio 1176LN** (el negro, *Limiting Amplifier*), escrito en C++17
con Cairo y sin ningún framework.

> **Estado: FASE 1 — maqueta de interfaz.** El frontend se diseña primero en
> `mockup/index.html` (especificación viva); cuando el propietario dé el OK y
> se congele, se porta al plugin con el método híbrido (`docs/GUI-METHOD.md`)
> y empieza la implementación del DSP, basada en manuales de servicio,
> esquemas y papers de medidas (véase `docs/PLAN.md`).

## Frontal previsto (fiel al aparato)

- **INPUT** y **OUTPUT**: perillas grandes con la escala de puntos y cifras
  0…48/∞ del frontal.
- **ATTACK** y **RELEASE**: perillas pequeñas con sus cifras y la posición
  OFF del release.
- **RATIO**: cuatro botones basculantes 4 / 8 / 12 / 20, pulsables de forma
  independiente (incluido el mítico *«all buttons in»*).
- **Medidor VU** ámbar con aguja: doble escala (VU ±3 / GR), arco rojo, y
  conmutador **METER** (GR / +8 / +4 / OFF).
- Serigrafías «1176LN LIMITING AMPLIFIER · UNIVERSAL AUDIO» y tornillos de
  rack. Ventana horizontal ~880×400 (mismo «peso» visual que DML 1073).

## Requisitos (cuando haya plugin)

- Linux x86‑64 con `libcairo` y `libX11` (GUI bajo Wayland vía XWayland).
- Un host CLAP; el host de referencia es **REAPER 7.84+**.

## Licencia y marcas

- Código: **GPL‑3.0** (ver `LICENSE`).
- **DML 1176 es un proyecto independiente, educativo y no comercial.** Está
  *inspirado* en el 1176LN; no está afiliado, autorizado ni respaldado por
  Universal Audio ni por ninguna otra marca. «1176», «Limiting Amplifier» y
  «Universal Audio» son marcas de sus respectivos propietarios. Las fotos y
  documentos de referencia viven en `docs/ref/`, fuera del historial de git.
