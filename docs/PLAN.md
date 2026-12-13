# PLAN / ESTADO — DML 1176 (1176LN Limiting Amplifier, CLAP)

> **17-dic-2026: interfaz CONGELADA** — OK del usuario a `mockup/index.html` (v46).

> Al reanudar: leer esto primero. Verdad de campo (cuando exista el plugin):
> `./build.sh` debe acabar en `RESULTADO: TODO OK`. La maqueta vive en
> `mockup/index.html`. Método de GUI heredado: `docs/GUI-METHOD.md`
> (portado de DML‑206xqp).

## Decisiones de proyecto (aprobadas al arrancar)

- Formato: CLAP, Linux x86‑64, mismo andamiaje que dml‑1073 y dml‑206xqp.
- Referencia visual: **1176LN negro** (foto `docs/ref/…1176-MAIN.jpg` = UA
  Classics reissue); proporciones tipo la unidad inferior de la galería UAD.
- **GUI horizontal fiel** al aparato. MEDIDO sobre las fotos (13-dic):
  panel real 5.4:1 (UA Classics reissue = 2U, 483×89 mm; la unidad inferior
  de la galería UAD mantiene 5.4:1 exacto). **880×400 (2.2:1) quedó
  descartado por hacinamiento**: con H=400 la perilla INPUT (Ø≈0.52·H=208 px)
  tocaría a la OUTPUT (separación de centros 0.203·W=211 px). Elegido panel
  Tras la ronda de feedback (el usuario pidió 1U y luego corrigió: el
  aparato es **2U**), panel definitivo **1080×200 = 5.4:1 exacto**
  (placa 2× 2160×400), área 216 kpx (entre 206xqp 170 k y 1073 334 k).
- RATIO como **4 parámetros booleanos** (4/8/12/20) en vez de un selector:
  es lo que permite el modo *all buttons in* del aparato.
- Flux de trabajo: **maqueta HTML → OK explícito del usuario → congelar →
  portar al plugin**. Nada del plugin se toca sin el OK (lección 206xqp).

## FASE 1 — Maqueta de interfaz (ACTIVA)

- [x] 1. Andamiaje del repo (CMakeLists/build.sh/.gitignore/tools/LICENSE/
      docs heredados de dml‑206xqp, adaptados a dml1176: placa 1080×200,
      export 2× = 2160×400, probes aparcados hasta el DSP).
- [x] 2. Imágenes de guía a `docs/ref/` (gitignored) + `docs/ref/README.txt`;
      README.md y este PLAN.md iniciales.
- [x] 3. Medición sobre las dos fotos (guion /tmp/measure1176.py y
      measure2.py; hallazgos en docs/GEOMETRY.md).
- [x] 4. `mockup/index.html` con todos los controles: INPUT/OUTPUT (perillas
      con puntos y cifras 0…48/∞), ATTACK/RELEASE (pequeñas + OFF), RATIO (4
      basculantes independientes), medidor VU ámbar con aguja (doble escala,
      arco rojo, logo) y METER (GR/+8/+4/OFF), serigrafías y tornillos.
- [x] 5. Widgets vivos: knobs arrastrables, rockers ratio independientes
      (all-in funciona), METER excluyente, aguja animada (rig con senal/GR y
      checkbox «animar»). **Pendiente de decidir por el usuario**: bypass =
      clic en el logo (atenúa el logo) + LED de proceso arriba-derecha.
      Nota fiel: las perillas grandes suben ANTIHORIO (0 a las 5 h -> ∞ a las
      7 h), como el aparato.
- [ ] 6. Iterar en el navegador hasta el **OK explícito → CONGELADA** como
      especificación (commits `mockup:`). Sin OK no se toca el plugin.

## FASE 2 — Investigación (documentada, cita por cifra)

- [x] 7. Bajar a `docs/ref/`: manual de servicio UA 1176LN
      (media.uaudio.com/assetlibrary/1/1/1176ln_manual.pdf), esquema
      (axtsystems 1176lnr‑02‑sch.pdf, masonaudio.org/diy/comp1176,
      waltzingbear Urei), manual del plugin UAD (help.uaudio.com), papers:
      MDPI Appl.Sci 10(7):2350 (THD/ataque/medido), preprint AES‑142 Moore &
      Wakefield (eprints.hud.ac.uk), ARP «All Buttons In». Volcar en
      `docs/RESEARCH.md` + `docs/SCHEMATIC-NOTES.md`: escalas reales de
      INPUT/OUTPUT (índices de dial, ganancia según ratio), mapas
      ATTACK→ms (0.8 ms…3 µs, dependencia de frecuencia/nivel por el
      transformador) y RELEASE→s (+OFF), ratios nominales vs medidos y rodilla,
      modo all‑in (notch ~1.5 kHz, más THD), balística del medidor VU/GR y
      conmutador +4/+8, cadena real (transformador → etapa → atenuador en T
      en lazo realimentado) y qué se modela/omite.
- [x] 8. Fijar en este PLAN la especificación de params CLAP: INPUT, OUTPUT,
      ATTACK, RELEASE (con OFF), RATIO_4/8/12/20 (bool), METER_MODE
      (GR/+8/+4/OFF), BYPASS (extra), lecturas de medidor; rangos y defaults
      según fuentes.

## Especificación de params CLAP (paso 8, con fuente en docs/RESEARCH.md)

| id | nombre | rango | default | notas |
|---|---|---|---|---|
| 0 | Input | 0..10 | 5.0 | 0…48/∞ impreso (10=∞); 5.0 ≈ "24" = 12 h unity [MANUAL Step5]; sube antihorario (serigrafía); +input ⇒ +umbral+drive+THD [RESEARCH §2] |
| 1 | Output | 0..10 | 5.0 | make-up solo; no afecta a la compresión [PLUGIN] |
| 2 | Attack | 0..7 | 3.0 | 0=OFF (sin GR, solo color [MANUAL (3)]); 7=20 µs, 1=800 µs [MANUAL Spec]; sube horario; 1–4 casi indistinguibles [MDPI] |
| 3 | Release | 1..7 | 5.0 | sin OFF; 7=50 ms, 1=1.1 s [MANUAL Spec]; profesionales usan 5–7 [MDPI Tab3] |
| 4–7 | Ratio4 / Ratio8 / Ratio12 / Ratio20 | bool | 4=true, resto false | independientes (permiten all-buttons = los 4 true); ratio real ~5.1/8.2/11.5/20.5 medidos [MASON]; umbral y rodilla suben con el ratio [MANUAL/ARP] |
| 8 | MeterMode | 0 GR / 1 +8 / 2 +4 / 3 OFF | 0 | en el plugin OFF = apaga SOLO el medidor (el aparato apaga el aparato; aquí bypass es aparte) [MANUAL (7)] |
| 9 | Bypass | 0/1 | 0 | extra del plugin (el aparato no tiene); mecanismo en GUI pendiente del OK del usuario |
| 10 | GR (read) | 0..20 dB | — | lectura del medidor, NO automatable (param-indication) |
| 11 | VU (read) | dB | — | lectura, no automatable |

Reglas de mapeo mando→modelo: se fijarán en fase 4/5 desde
`docs/SCHEMATIC-NOTES.md` (índices del dial no son dB [PLUGIN "Input"]); el
parámetro CLAP expone el índice del dial (fe del frontal), no dB.

## FASE 3 — Portar la GUI congelada

- [ ] 9. Export placa 2× (`tools/export_plate.sh` → `src/assets/plate.png`,
      embed vía `tools/embed.py`), `src/theme.h` transcrita de los tokens CSS,
      `src/layout.h` en unidades de diseño del mockup, `DML_VERSION` en placa.
- [ ] 10. `src/gui.cpp` X11/Cairo: knobs con puntero, botones ratio
      iluminados, aguja VU animada, textos de valor al pasar el ratón.
      Mini‑host renderiza `gui_default.png`/`gui_preview.png`; A/B contra la
      captura del mockup congelado.

## FASE 4 — DSP v0 + glue CLAP

- [ ] 11. `src/dsp.h`: detector sobre la salida (lazo realimentado), curva
      con rodilla dependiente de RATIO, ataque program‑dependent, release de
      doble constante con OFF, OUTPUT al final, bypass sin clics (5 ms).
      Hooks `DML_*` por entorno para calibrar sin recompilar.
- [ ] 12. `src/plugin.cpp` (params, state, audio‑ports, gui) + `test/host.cpp`
      (batería: params, bypass transparente, GR monótona, estado, GUI) →
      `./build.sh` = `RESULTADO: TODO OK`.

## FASE 5 — Fidelidad y calibración

- [ ] 13. Refinar con las medidas de fase 2: transformador de entrada
      (saturación + por qué el ataque depende de frecuencia), THD coherente
      con el paper, modo all‑in, balística exacta del medidor.
- [ ] 14. Probes: `probe_response` (GR vs nivel × ratio), `probe_times`
      (ataque/release medidos del plugin vs tablas de las fuentes),
      `probe_clicks`, `probe_wav`. Integración con el chirimbolo
      (`~/mygits/dml-chirimbolo/build/chirimbolo-cli`): carga, params,
      respuesta, THD.
- [ ] 15. Calibración a oreja en REAPER (baterías a ciegas estilo
      `tools/battery.sh` si hace falta) + verificación objetiva con chirimbolo.

## FASE 6 — Publicación

- [ ] 16. README final (disclaimer de marca estilo 1073; decidir serigrafías/
      logo tras revisar legal), `docs/PLAN.md` al día, `./build.sh install` →
      `~/.clap/dml1176.clap`; bump + tag + release cuando esté presentable.

## Comandos rápidos

- Maqueta: `file://…/dml-1176/mockup/index.html` (navegador; autoescala).
- `./build.sh` — por ahora solo clona el SDK CLAP y avisa; compilación real
  desde la fase 3/4.
- `./tools/export_plate.sh` — placa 2× desde el mockup congelado (Chromium).

## Avisos duros (heredados de 206xqp)

- No portar/cambiar nada del plugin sin OK explícito del usuario sobre la
  maqueta congelada.
- `docs/ref/` gitignoreado desde el día 1: el historial debe poder publicarse.
- Commits en español, sin ideogramas (revisar antes de commitear).
