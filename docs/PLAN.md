# PLAN / ESTADO — DML 1176 (1176LN Limiting Amplifier, CLAP)

> **post-v0.2.0: paso 20 CERRADO — publicado v0.2.1 (15-dic)**: ATTACK/RELEASE
> continuos, oído OK del usuario — ver «Fase post-v0.2.0» más abajo.
>
> **post-v0.2.1: paso 21 CERRADO — publicado v0.2.2 (15-dic)**: medidor
> all-in = voltaje extra a la DERECHA (reposo clavado sobre el 0 VU, lectura
> ~8 dB a la derecha); visto OK del usuario — ver «Fase post-v0.2.1».
>
> **17-dic-2026: interfaz CONGELADA** — OK del usuario a `mockup/index.html` (v47).
>
> **18-dic-2026: fases 1–4 COMPLETAS** — plugin CLAP funcional con DSP v3
> medido (trafo+THD, all-in, release program-dependent, agujas balísticas);
> `./build.sh` = 6x `RESULTADO: TODO OK`. En curso: paso 15 (calibración a
> oreja en REAPER con el usuario; andamiaje listo: `tools/battery.sh`).
> La verdad de campo operativa está en README.md; el historial de decisiones
> finas, en los commits `feat(dsp):`/`docs:`.

> Al reanudar: leer esto primero. Verdad de campo (cuando exista el plugin):
> `./build.sh` debe acabar en `RESULTADO: TODO OK`. La maqueta vive en
> `mockup/index.html`. Método de GUI heredado: `docs/GUI-METHOD.md`
> (portado de DML‑206xqp).

## ✅ Plan concluido — v0.2.0 publicada (16-dic-2026)

Decisión del usuario: *«de momento podemos dar el plan por concluido y el plugin
como totalmente operativo, ahora solo será ir usándolo y valorar si en algún
momento hay que modificar algo»*. No queda **ninguna** tarea de ingeniería
abierta; el único trabajo por delante es el uso real.

> **ACTUALIZACIÓN (post-v0.2.0)**: el uso con DML-Chirimbolo detectó un fallo de
> fidelidad en ATTACK/RELEASE y el plan **se reabre** con el paso 20 (sección
> «🔴 Fase post-v0.2.0» al final de este documento; ledger `.autopilot/` al día).

- **Publicado**: release **v0.2.0** (completa, ya no prerelease)
  <https://github.com/dlazarus/DML-1176/releases/tag/v0.2.0> — tag anotado
  `v0.2.0` sobre `2607119`, `main` = `origin/main`. Lleva adjunto el binario
  `DML-1176.clap` (Linux x86‑64, compilado en Arch/glibc 2.44) y las notas salen de
  **`CHANGELOG.md`**. `v0.1.0` queda como preview histórica.
- **Cerrado en esta versión**: vúmetro a norma **IEC 60268‑17** y fiel al aparato
  (GR *downscale*, cero alineado con el tono de prueba: `0 VU` = −18 dBFS); mandos
  de nivel a spec (INPUT +27,5 dB de drive, OUTPUT +22 dBm = 0 dBFS, suelo del
  INPUT al mínimo −48 dB, techo del limiter desde el 0,983 del INPUT como las
  curvas Urei); y la regla de los roquers **2+ botones de ratio = `all buttons
  in`**.
- **Verdad de campo con la que se cierra**: `./build.sh` → **8× `RESULTADO: TODO
  OK`**; `./build/probe_meter`, `./build/probe_levels`, `./build/probe_times`,
  `./build/probe_response`, `./build/probe_clicks`, `./build/probe_wav` → OK;
  **Chirimbolo `RESULTADO: OK`** sobre `~/.clap/DML-1176.clap`; smoke del `flush()`
  **PASADO en REAPER 7.84**.
- **Si algún día hay que tocar algo**: primero los hooks sin recompilar
  (`DML_THR`, `DML_RELSLOW`, `DML_RELTRANS`, `DML_ATKTAB`, `DML_RELTAB`,
  `DML_ALLIN_EFF`, `DML_VUREF`, `DML_VUF0`, `DML_VUZ`, `DML_VUTH`, `DML_SNAPALL`,
  `DML_INGAIN`, `DML_OUTGAIN`, `DML_INFLOOR`, `DML_OUTSAT`/`DML_OUTSATN`) y las
  anclas con fuente en `docs/RESEARCH.md` y `docs/VU-BALLISTICS.md`.

## Fase post-v0.2.0 — paso 20 CERRADO: publicado en **v0.2.1**

- [x] **20. ATTACK/RELEASE continuos** (fallo de fidelidad detectado por
      análisis con DML-Chirimbolo, criterio del usuario; **corregido 15-dic**).

      **El fallo**: la interfaz mueve estos dos mandos de forma **continua**
      (`PARAM_DEFS` `stepped=0`, rango 1..7, `src/params.h:68-69`; el drag de la
      GUI produce valores fraccionarios, `src/gui.cpp:418`), pero el DSP
      **cuantizaba a dial entero**: `int atDial = (int)(p[P_ATTACK]+0.5)` y lo
      mismo en release, y luego indexaba **tablas de 7 puntos sin interpolar**
      (`atkTabUs_`/`relTabMs_`). Cualquier posición intermedia caía al dial más
      próximo ⇒ la respuesta saltaba de 7 en 7 mientras la perilla giraba suave.
      El aparato real es un potenciómetro continuo: las cifras 1..7 son solo la
      escala impresa.

      **El arreglo** (`src/dsp.h`):
      - Nuevo helper `dialTauLog(v, tab)`: interpola la tau **en dominio log**
        entre las dos anclas vecinas de la tabla con el dial fraccionario
        (dial 3.5 = media geométrica de 3 y 4). En dial entero devuelve
        EXACTAMENTE el ancla ⇒ las tablas calibradas (`DML_ATKTAB`/`DML_RELTAB`,
        ahora anclas de la interpolación) y todos los anclajes de spec NO se
        mueven; solo cambia el comportamiento entre cifras.
      - `process()` usa `dml_clamp(p[...], 1, 7)` continuo + `dialTauLog` en vez
        del `(int)(p+0.5)` y del indexado directo.
      - Cosmética (`src/plugin.cpp`, `value_to_text`): en cifra del aparato (±
        0,05) se muestra el entero impreso; entre cifras, un decimal («3.5»).
        `text_to_value` ya aceptaba fraccionarios.

      **Verificación medida (15-dic)**:
      - `dsp_test` 8b: tau63 de la CV muestra a muestra — at3=**51**, at3.5=**38**,
        at4=**22** µs (estrictamente entre, >8 % de separación de cada ancla);
        9b: release t63 re4=**226**, re4.5=**177**, re5=**138** ms. Anclas enteras
        intactas: at7=5 µs, at1=1451 µs, re7=50 ms, re1=1047 ms (spec 20/800/
        50/1100; mismos criterios y margen que antes del cambio).
      - `probe_times`: nuevo barrido en medios. Release burst 1→7 en pasos de
        0,5: 526→419→333→268→215→172→137→111→91→76→63→53→43 ms (monótono
        estricto, sin plateaus). Ataque: dial 1.5=2.24 ms es intermedio entre
        2.0 y 1.0; el plateau 7.0..2.0 es resolución de bloque del probe
        (~1,45 ms), anotado en su salida (nota en el propio probe); el check
        estricto muestra a muestra vive en `dsp_test`.
      - `clap_host_test`: `value_to_text(3.5)="3.5"`, `value_to_text(4.02)="4"`,
        `text_to_value("4.5")=4.5`.
      - **`./build.sh` → 8× `RESULTADO: TODO OK`** y **Chirimbolo
        `RESULTADO: OK`** sobre `~/.clap/DML-1176.clap` (instalado el nuevo
        binario).

      **CERRADO**: oído en REAPER por el usuario («funciona bien») y publicado:
      release **v0.2.1** <https://github.com/dlazarus/DML-1176/releases/tag/v0.2.1>
      (completa, asset `DML-1176.clap`, notas = entrada del CHANGELOG; tag
      anotado `v0.2.1` sobre `d6ebb4e`; `DML_VERSION` 0.2.1 verificada en el
      .clap con `strings`; `main` = `origin/main`).

## Fase post-v0.2.1 — paso 21 CERRADO: publicado en **v0.2.2**

- [x] **21. Medidor all-in** (detectado por el usuario usando el plugin en
      REAPER y **contrastado con vídeos de la unidad real**, 15-dic). Compor-
      tamiento del aparato con meter en GR: en **reposo**, al meter los 4
      botones la aguja **se clava en el máximo del recorrido — a la DERECHA**;
      con **audio** sigue funcionando pero lee **varios dB a la derecha** de lo
      debido («como un voltaje extra»). Investigación completa con citas en
      `docs/RESEARCH.md` §5-quater: *«the gain reduction meter will swing
      wildly and often rest at maximum»* [ACCESS 2025]; UAD: GR + multi-botones
      = «behave strangely… normal»; y la clave eléctrica [UREI §4.6]: en GR la
      corriente es **máxima con 0 dB de reducción** (aguja en 0 VU), limitar la
      REDUCE → la izquierda. «Maximum» = máximo desvío = **derecha**.
      **Corregidos dos intentos previos AL REVES** (ambos del 15-dic, el +8
      original de v0.2.0 clavaba la lectura media escala abajo y el «20» de la
      mañana la clavaba en el final de escala izquierdo).
      **Implementación final**: `DML_ALLINMTR` (default **8 dB**) **resta** a la
      lectura GR = desplazamiento a la derecha; reposo → −8, que `needleAngle`
      clampa en el **+3** (fin de la banda roja) = clavada; `P_GR` ampliado a
      **−8..20** (negativo = aguja por encima del 0 VU); `layout.h` acepta
      `grDb` negativo en modo GR. `dsp_test` 20 reescrito: GR real 9,0 →
      lectura 1,0; reposo all-in → −8 (clavada derecha); fuera del all-in → 0.
      `./build.sh` → 8× `RESULTADO: TODO OK`; Chirimbolo `RESULTADO: OK` sobre
      `~/.clap/DML-1176.clap` instalado.
      **CERRADO**: visto en REAPER por el usuario («ahora va bien») y publi-
      cado: release **v0.2.2** <https://github.com/dlazarus/DML-1176/releases/tag/v0.2.2>
      (completa, asset `DML-1176.clap`, tag anotado sobre `aab7adb`,
      `DML_VERSION` 0.2.2 verificada con `strings`, `main` = `origin/main`).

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
      Nota fiel (histórica; 14-dic invertido por el usuario: horario = más):
      las perillas grandes subían ANTIHORIO (0 a las 5 h -> ∞ a las
      7 h), como el aparato.
- [x] 6. Iterar en el navegador hasta el **OK explícito → CONGELADA** como
      especificación (commits `mockup:`; v47, 17-dic). Sin OK no se toca el plugin.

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
| 0 | Input | 0..10 | 5.0 | 0…48/∞ impreso (10=∞); 5.0 ≈ "24" = 12 h unity [MANUAL Step5]; **taper log: dial 0 = silencio −∞** [pot «AUDIO TAPER» (Studio Electronics) + «passive attenuator» (2-1176 Manual); hooks DML_INK/DML_OUTK, K=3]; **sube horario** (interacción 14-dic; la serigrafía sigue creciendo al levogiro — ver nota); +input ⇒ +umbral+drive+THD [RESEARCH §2] |
| 1 | Output | 0..10 | 5.0 | make-up solo; no afecta a la compresión [PLUGIN]; taper log igual (0 = silencio) |
| 2 | Attack | 1..7 | 4.0 | **sin OFF** (decisión 14-dic; el 0=OFF histórico [MANUAL (3)] queda fuera: sin compresión = sacar los 4 botones); 7=20 µs, 1=800 µs [MANUAL Spec]; sube horario; 1–4 casi indistinguibles [MDPI] |
| 3 | Release | 1..7 | 4.0 | sin OFF; 7=50 ms, 1=1.1 s [MANUAL Spec]; profesionales usan 5–7 [MDPI Tab3] |
| 4–7 | Ratio4 / Ratio8 / Ratio12 / Ratio20 | bool | 4=true, resto false | independientes (permiten all-buttons = los 4 true); ratio real ~5.1/8.2/11.5/20.5 medidos [MASON]; umbral y rodilla suben con el ratio [MANUAL/ARP] |
| 8 | MeterMode | 0 GR / 1 +8 / 2 +4 / 3 OFF | 0 | en el plugin OFF = apaga SOLO el medidor (el aparato apaga el aparato) [MANUAL (7)] |
| 9 | GR (read) | 0..20 dB | — | lectura del medidor, NO automatable (param-indication) |
| 10 | VU (read) | dB | — | lectura, no automatable |

> **14-dic-2026 — P_BYPASS (antiguo id 9) ELIMINADO**, decisión del usuario:
> el aparato no lleva LED ni conmutador de bypass, y el bypass en el DAW lo
> gestiona el host (botón Bypass de REAPER). Fuera el parámetro, el LED de la
> GUI y la rampa de crossfade del DSP; GR/VU suben a ids 9/10 y el stream de
> estado pasa a 11 params + 20 doubles (saves antiguos incompatibles — sin
> usuarios aún, v0.1.0 sin tag). El mockup v47 conserva el LED como histórico: no se
> re-exporta la placa (el LED era 100% vectorial, no horneado — verificado).
>
> **14-dic-2026 — ATTACK sin OFF**: rango 1..7 (antes 0..7 con 0=OFF). El
> ataque del aparato real no lleva OFF. Cambios: params min 1; fuera el texto
> "OFF" y su parsing (se RECHAZA "OFF" al cargar); fuera el ángulo -160 y el
> tooltip; en el DSP fuera `atkOff` (sin compresión = máscara de roquers 0);
> tests que usaban OFF para aislar el trafo usan ahora ratio 0; la placa se
> RE-EXPORTÓ sin la serigrafía OFF (v48 del mockup, chromium).
>
> **15-dic-2026 (2) — Dial 1 a spec 800 µs; INTENTO de topología CV-RC
> REVERTIDO**. El primer intento de clavar 20/800 (rectificador rápido
> DML_ENVCH + rama de ataque RC en la CV + divisor DML_ATKLK=4) logró tau63
> honesto 20/125/790 µs (dials 7/4/1), pero introdujo un artefacto nuevo que
> el usuario detectó en la pantalla de DINÁMICA de Chirimbolo: el peak-hold
> del detector (que solo descarga por τR) mantenía la demanda alta mientras la
> CV atacaba -> sobrecompresión + una "release" antes de alcanzar el nivel
> estable (y esa recuperación cambiaba al mover RELEASE), más leves
> transitorios fugaces con ataque 7. Queja del usuario 15-dic -> REVERTIDO a
> la arquitectura buena (77806c2: detector carga τA / descarga τR, CV
> algebraica, slew solo en guardia de 2 ms).
>
> Solución final: **tabla de tau del detector por dial (hook DML_ATKTAB)** con
> el **dial 1 = 3016 µs -> tau63 MEDIDO honesto 816 µs = spec 800** (criterio:
> 63.2% con tono arrancando EN EL PICO a 100 Hz y ATTF=0; a 1 kHz la senoide
> decae durante el ataque lento y la lectura sube a ~1.4 ms). Dials 2-7 = mapeo
> log spec INTACTO (calibrarlos todos al spec honesto enlentecía el ataque
> medio 2-4x, cambiaba el caracter aprobado a oreja y movía el anclaje UREI).
> Dial 7 honesto ~5 µs, MAS rápido que spec a propósito: forzar 20 µs exige
> enlentecer el detector ~175 µs y degrada la captura de transitorios (el
> aparato real es superrápido ahí; el usuario priorizó la captura).
> Verificado: overshoot de vuelta a <=0.2 dB, chirimbolo sanity identico a la
> base buena, pico post-paso at7=0.119 (captura intacta) / at1=0.567
> (transitorio sobrevive = ataque lento real). dsp_test 8b re-ataado al
> criterio honesto; probe_times: la invariante de frecuencia se mide ahora en
> dial 3 (el dial 1 satura la resolucion de bloque). El intento revertido
> (DML_ENVCH/DML_ATKLK, ALLINTHD 3->4) queda en el historial git (cec72ae) por
> si se quisiera retomar: exigiria un rectificador+CV con fuga de release
> propia para no reproducir el artefacto.
>
> **16-dic-2026 — RELEASE: tau63 medido clavado a spec (50 ms..1.1 s) + fix
> del cronometro sustain**. Dos hallazgos con la sonda honesta (GR asentada
> tras tono de 110 ms, corte, t63 = caer al 36.8%): (a) la relacion entre la
> CONSTANTE tauR del mapa log y el t63 MEDIDO no es proporcional (0.54x en
> dials rapidos, ~1.0x en lentos: la GR cae lineal en dB y la rodilla recorta
> el recorrido) -> dial 7 medía 27 ms con constantes spec. Solución: **tabla
> DML_RELTAB** por dial (defaults 1040/658/428/272/183/128/88 ms, Newton 3
> rondas con relcalib.cpp) -> medido 1101/657/392/232/142/87/51 vs spec
> 1100/657/393/234/140/84/50 (**±4%**). (b) **Bug del cronometro de la doble
> constante**: tras el corte, la envolvente de entrada residual sumaba al
> cronometro y el transformador (HPF 25 Hz, tau ~6 ms) retenia ~12 ms mas:
> cualquier sonido >~90-120 ms cruzaba DML_RELTRANS al cortar y soltaba a
> ritmo LENTO x4 — la constante rapida casi no existia en material real. Fix:
> congelar con la ENTRADA BRUTA (criterio del manual: senal presente al
> cortar; el NIVEL lo sigue decidiendo la envolvente post-trafo vs DML_SIN).
> Consecuencia audible: los transitorios cortos sueltan ahora ~4x antes que
> las sostenidas (antes, casi todo era lento). La lenta x4 (DML_RELSLOW)
> sigue siendo hipotesis [RESEARCH §5]: medidos ~142..1701 ms sostenidos
> (t50); pendiente de oido. Nuevo check dsp_test 9b ata los extremos rapidos
> (dial 7: 35..65 ms; dial 1: 0.85..1.35 s) + escalera >4x. Colateral:
> chirimbolo sanity default -0.65 dB (tauR dial 4 234->272: el peak-hold del
> detector descarga mas lento y el equilibrio es algo mas profundo);
> probe_response intacto (anclajes UREI ±0.02 dB).

Reglas de mapeo mando→modelo: se fijarán en fase 4/5 desde
`docs/SCHEMATIC-NOTES.md` (índices del dial no son dB [PLUGIN "Input"]); el
parámetro CLAP expone el índice del dial (fe del frontal), no dB.

## FASE 3 — Portar la GUI congelada

- [x] 9. Export placa 2× (`tools/export_plate.sh` → `src/assets/plate.png`,
      embed vía `tools/embed.py`), `src/theme.h` transcrita de los tokens CSS,
      `src/layout.h` en unidades de diseño del mockup, `DML_VERSION` en placa.
- [x] 10. `src/gui.cpp` X11/Cairo: knobs con puntero, botones ratio
      iluminados, aguja VU animada, textos de valor al pasar el ratón
      (los textos/hover se ELIMINARON 14-dic por decisión del usuario).
      Mini‑host renderiza `gui_default.png`/`gui_preview.png`; A/B contra la
      captura del mockup congelado (diff medio 1.95).

## FASE 4 — DSP v0 + glue CLAP

- [x] 11. `src/dsp.h`: detector sobre la salida (lazo realimentado), curva
      con rodilla dependiente de RATIO, ataque program‑dependent, release de
      doble constante con OFF, OUTPUT al final, bypass sin clics (5 ms).
      Hooks `DML_*` por entorno para calibrar sin recompilar.
- [x] 12. `src/plugin.cpp` (params, state, audio‑ports, gui) + `test/host.cpp`
      (batería: params, bypass transparente, GR monótona, estado, GUI) →
      `./build.sh` = `RESULTADO: TODO OK`.

## FASE 5 — Fidelidad y calibración

- [x] 13. Refinar con las medidas de fase 2: transformador de entrada
      (saturación + por qué el ataque depende de frecuencia), THD coherente
      con el paper, modo all‑in, balística exacta del medidor.
- [x] 14. Probes: `probe_response` (GR vs nivel × ratio), `probe_times`
      (ataque/release medidos del plugin vs tablas de las fuentes),
      `probe_clicks`, `probe_wav`. Integración con el chirimbolo
      (`~/mygits/DML-Chirimbolo/build/chirimbolo-cli`): carga, params,
      respuesta, THD.
- [x] 15. Calibración a oreja en REAPER (baterías a ciegas estilo
      `tools/battery.sh` si hace falta) + verificación objetiva con chirimbolo.
      **CERRADO 16-dic-2026**: ataque y release clavados a spec en criterio
      tau63 (dial a dial, ±4%; tablas DML_ATKTAB/DML_RELTAB + fix del
      cronómetro sustain; checks dsp_test 8b/9b), oreja del usuario OK
      ("me suena bien"; preferencia de tiempos rápidos → la lenta se queda
      en ×4 pese a que [COX] sugiere ~7× en un Rev D), batería a ciegas de 12
      recetas pasada sin quejas ("el gusto se ve usando en mezclas"),
      chirimbolo OK sobre el `.clap` instalado. Difiere a iteraciones de uso:
      vúmetro (problema aún no concretado por el usuario) y smoke del flush()
      con transport parada.
      **Smoke del flush() PASADO (14-dic, REAPER 7.84)**: `test/test-reaper-dml1176.rpp`
      (track con el CLAP, STATE de defaults) + `test/smoke_flush.lua` (ReaScript:
      `TrackFX_SetParamNormalized(t,0,0,0.8)` con transporte parado → ok=true; el
      `<STATE>` que el PROPIO plugin graba en el `.rpp` al guardar guarda INPUT=8; la
      pestaña Param de REAPER lista 8.0 y, al cerrar y reabrir la GUI (Param→UI), la
      perilla INPUT lee 8). Semántica aprendida: la lectura inmediata de REAPER
      (`TrackFX_GetParamNormalized`) devuelve el caché del host (0.5) — REAPER entrega
      los eventos por `flush()` en idle/save, no sincrónico; el fix de `PR_flush`
      (`applyInEvents`) es lo que hace que el valor llegue al motor y se guarde (antes
      del fix el STATE grababa el valor viejo: es el bug de la mañana, "set 0.7 → read
      0.5"). Ejecución: Actions → "ReaScript: Run ReaScript (EEL2 or Lua)..." → el
      fichero (OJO: "Run last" cachea el contenido de la última carga, no relee).
      **Andamiaje listo (18-dic)**: `tools/battery.sh` (11 recetas clásicas,
      OUT compensado para empatar RMS, BLIND=1 a ciegas; con pista propia o
      con la pista sintética; WAVs verificados con ffprobe). La verificación
      objetiva con los defaults actuales ya está hecha (thd 1.34 % @1 kHz/0 dB,
      eq plano, rodilla progresiva, dyn sin clics); queda RE‑ejecutarla tras
      los ajustes que salgan de la oreja, y el smoke de GUI incrustada en
      REAPER (primera ventana real; el editor sin mapear ya pasó).

## FASE 6 — Publicación

- [x] 16. README final (disclaimer de marca estilo 1073; decidir serigrafías/
      logo tras revisar legal), `docs/PLAN.md` al día, `./build.sh install` →
      `~/.clap/DML-1176.clap`; bump + tag + release cuando esté presentable.
      **CERRADO 16-dic-2026**: README con estado v1.0 (cifras medidas) y
      sección "Licencia y marcas" (no afiliación Universal Audio; frontal
      serografiado DML-AUDIO sin logo UA —decisión de marca previa—; la
      leyenda «1176LN LIMITING AMPLIFIER» queda como descriptor, retirable a
      solicitud; mismo criterio que DML-1073). Bump DML_VERSION 0.1.0 → 1.0
      (casa: 1073 va por v1.1), build 6x TODO OK, install verificado,
      tag anotado **v1.0** + release en GitHub. **RE-NOMBRADO el mismo día a v0.1.0** (decisión del usuario: es la primera pública y quedan fallos claros —vúmetro, smoke del flush, gustos—; la release queda marcada como prerelease).

## Medidor re-ajustado a norma (15-dic) — CERRADO

Pendiente nº1 del handoff (14-dic) resuelto. Investigación con citas duras en
**`docs/VU-BALLISTICS.md`**; aquí solo el resumen de lo cambiado y su medida.

- **Qué se usó**: IEC 60268-17 / IEEE Std 152-1991 / ASA C16.5 (por McKnight,
  MRL), Fidler, Wikipedia VU/PPM (tabla ITU-T J.15), manual Urei 1176LN
  original (§3.3.1/3.3.2, §4.6, §5.3.3/5.3.4), manual UA reissue (§(6)(7)),
  hoja de calibración AXT y procedimientos de Mason.
- **Balística única** (un solo galvanómetro para VU y GR): resonador 2º orden
  `DML_VUF0=2.1 Hz`, `DML_VUZ=0.82`, pre-smooth `DML_VUPRE=0` (antes 3,2 Hz,
  ζ 0,707 y 25 ms). Medido con `probe_meter`: **T99 subida 314 ms / bajada
  308 ms, sobretiro 1,11% (0,096 dB), integration time 182 ms**. Norma: 300 ms
  ±10% en ambas direcciones, sobretiro 1,0–1,5%, VU ~165 ms. Checks atados en
  `dsp_test` 21/21b/22.
- **Calibración**: `0 VU = senoidal 1 kHz con la SALIDA a −18 dBFS RMS`
  (`DML_VUREF`, decisión del usuario 15-dic). La normalización contra el pico
  de 0 VU ya se lleva el factor de forma (2/π = +0,92 dB) y el √2, así que
  `DML_VUFORM` queda como trim fino. Medido: **−18,00 dBFS → −0,00 VU**.
  Planicidad: desvío ≤0,10 dB de 35 Hz a 10 kHz (norma ≤0,2).
- **Zona muerta del rectificador** (replicada a pedido del usuario): rodilla
  suave `DML_VUTH/DML_VUTHK` (−40/−40 dB bajo el pico de 0 VU). Cae −1,9 dB en
  −20 VU, −3,7 en −25, clavada hacia −35. Los documentos dan el rodillón en
  0,2–0,4 V [WIKI-VU] (= −19…−13 dB), pero como rodilla DURA clavaba la aguja
  por debajo de −15 VU, incompatible con leer −20 VU con 20 dB de GR
  [UREI §5.3.3]: en el 1176 el medidor lo mueve un amplificador (IC1), así que
  el rodillón queda donde el diseño lo pone. Con `DML_VUTH=-34` sale la versión
  dura (−3,5 dB en −20 VU); con `DML_VUTH=-80`, sin zona muerta.
- **Dirección y escala del GR (el fallo de fidelidad)**: la aguja **arranca en
  0 VU y CAE** al comprimir [UREI §4.6: *“the needle deflects downscale”*],
  **1 dB GR = 1 división VU** con tope abajo en −20 [UREI §5.3.3 / AXT /
  Mason: 10 dB GR → −10 VU]. Antes subía desde abajo-izquierda y estiraba
  0–10 dB al arco entero. `P_GR` conserva dB positivos; `needleAngle()` les
  cambia el signo. La fila de puntos 0…100 del cristal es el **% de escala**,
  no dB [FOTO].
- **Modos** [UREI §3.3.1, UA §(7)]: `+4` → 0 VU = +4 dBm de salida; `+8` → la
  misma salida lee **4 dB más abajo**; `OFF` → la aguja al tope mecánico
  (bajo −20). `P_VU` pasa a reportar **dBu de salida** (rango −60…+20).
- **Nada tocado en el lazo DSP**: solo la rama del medidor. La batería
  completa pasó sin tocar ningún check de sonido (ratios, pendientes,
  transitorios, THD) y el Chirimbolo sigue en `RESULTADO: OK`.
- **Añadido**: `test/probe_meter.cpp` (sonda de norma: paso, integration time,
  calibración, planicidad, curva de zona muerta) y checks nuevos en `dsp_test`
  (21, 21b, 21c, 21d, 22, 22b). La batería es ahora **7x `RESULTADO: TODO OK`**.
- **Siguiente paso acordado**: calibración fina de niveles (qué da 0 VU con
  las manoplas del aparato y su relación con los dBu del host), y luego gusto.

## Niveles finos (15/16-dic) — fase 18 CERRADA

Segunda ronda del handoff (el usuario: *«la aguja va bien, pero faltaría ajustar
niveles mejor»*). Sonda nueva **`test/probe_levels.cpp`** (gate de `build.sh`;
ahora **8× `RESULTADO: TODO OK`**) contra las anclas absolutas del aparato.

### Anclas usadas (todas con fuente)

| Ancla | Valor | Fuente |
|---|---|---|
| 0 VU en modo `+4` | +4 dBm ⇒ **tono de −18 dBFS** (decisión usuario; 16-dic: pico ≡ RMS del tono) | [MANUAL (7)] |
| Unity de mandos | INPUT = OUTPUT = «24» (dial 5) ⇒ ganancia 0 dB | [MANUAL Step 5] |
| Ganancia interna | 45 dB ±1 | [MANUAL Specifications] |
| Tope de salida | +22 dBm con ≤0,5 % THD = **+18 dB sobre el 0 VU** = 0 dBFS | [MANUAL Specifications] |
| Curva de transferencia | ganancia **+26 dB** en la posición del gráfico, rodilla **+2,5 dBu** (−1,5 VU), techo 12:1/20:1 **+3,7 dBu** (−0,3 VU) | **curvas Urei 1972 y 1989** (`docs/ref`, dos ediciones que coinciden) |

Derivación coherente: si en «24» la ganancia global es unity y el pote de
salida atenuaba ~17,5 dB (para poder subir hasta +22 dBm), el de entrada
atenuaba 45 − 17,5 = **27,5 dB**; en «∞» no atenúa nada ⇒ el pote de INPUT llega
a **+27,5 dB de drive**. El gráfico Urei, por su cuenta, está tomado a +26 dB de
ganancia ⇒ cuadra a ~1 dB.

### Cambios (todos con hook para A/B sin recompilar)

| Cosa | Antes | Ahora | Por qué |
|---|---|---|---|
| Drive del INPUT sobre «24» | 2,0 dB/dial (tope +10) | **5,5 dB/dial (tope +27,5)** — `DML_INGAIN` | tope del pote real (derivación above) |
| Salida del OUTPUT sobre «24» | 2,0 dB/dial (tope +10) | **3,6 dB/dial (tope +18)** — `DML_OUTGAIN` | +22 dBm documentado = +18 dB sobre el 0 VU |
| **Suelo del INPUT al mínimo** | −∞ (silencio) | **−48 dB** (señal fuerte-atenuada, no cero) — `DML_INFLOOR` | *decisión usuario 15-dic revirtiendo el −∞ del 14-dic*: el aparato entra por un **atenuador pasivo puente-T de 600 Ω** [MANUAL Specs], que se cortocircuita pero no se abre; dato de experiencia del usuario: «al mínimo baja unos 45 a 50 dB» (−48 = punto medio y coherente: 27,5 dB en «24» + ~20 dB del tramo bajo del pote). **SOLO el INPUT**: el OUTPUT conserva −∞ |
| **Ancla absoluta del lazo** | `DML_THR` −20 dBFS (techo del limiter en **−5,5 VU**) | **−14 dBFS (techo medido −0,3 VU = +3,7 dBu)** | el detector es de **picos** (attack 20–800 µs) y el medidor/las curvas están en **RMS**: 3,01 dB + ~1,5 dB de rodilla. Con −14 la **curva Urei queda reproducida a ~1 dB** (tabla abajo). El hook `DML_THR=-20` devuelve el punto de trabajo de la batería aprobada del 14-dic |
| **Cero del medidor** (16-dic) | `0 VU` = **tono de prueba a −18 dBFS** (pico, como lo da la DAW). `vuRefPk_` pierde el √2: la aguja lee +3,01 dB sobre el RMS verdadero; el techo Urei (+3,7 dBu) se lee ≈ +2,7 VU; revertible con `DML_VUREF=-21` | decisión usuario 16-dic (prueba en REAPER) |
| Techo de la etapa de salida | `softSat` xs=6, n=2 ⇒ techo **+35 dBFS** (se comía el headroom del host) | **xs=1,05, rodilla dura n=8** (`DML_OUTSAT`/`DML_OUTSATN`) ⇒ techo ~**0 dBFS** | +22 dBm = 0 dBFS con esta convención; la rodilla dura mantiene el ~0,5 % THD del trafo ya calibrado |

### Verdad de campo (`./build/probe_levels`)

```
GANANCIA sin compresion (pico/pico, 1 kHz):        IN=5/OUT=5  -0,02 dB  (unity 24/24)
  IN 0 / 0,5 -> -48,02   IN 1 -> -41,96   IN 2 -> -23,89        (suelo del INPUT)
  IN 5 -> -0,02  IN 6 -> +5,48  IN 8 -> +16,48  IN 10 -> +27,48 (drive 5,5 dB/dial)
  OUT 10 (con IN 5) -> +17,98 dB                              (= +22 dBm de tope)
RODILLA/TECHO en VU (IN=OUT=5, entrada -6 dBFS RMS):
  r12 techo -0,27 VU | r20 techo -0,78 VU   (grafico Urei: -0,3 VU)
  r20 doblante (GR 3 dB) en -3,14 VU        (grafico: doblante -1,5 VU; la nuestra
                                             es rodilla PROGRESIVA -> mas blanda)
CURVA Urei reproducida (drive +26 dB, IN dial 9,73, OUT 5), salida en dBu RMS:
  in  -35    -30    -25    -20    -15    -10
  r20 -9,02  -4,02  +0,11  +1,35  +2,36  +3,23   (grafico: -10 .. +3,7 en el techo)
  r12 -9,02  -4,02  -0,46  +1,23  +2,59  +3,73
  r4  -9,02  -4,05  -1,04  +1,37  +3,38  +5,11
TECHO DE SALIDA (IN=OUT=10, tono muy caliente): pico +0,43 dBFS (asintota 1,05) OK
```

### Consecuencia práctica (avisar al usuario al abrir REAPER)

A igualdad de dial el plugin **comprime ~5 dB menos** que antes (el umbral
absoluto subió 6 dB), pero los mandos llegan mucho más lejos: a partir de las
12 h cada división de INPUT son 5,5 dB en vez de 2. Para recuperar el punto de
los presets viejos hay que subir INPUT ~1 división. Comprobado sin regresión:
`probe_times` vuelve a dar **burst d7 = 43 ms / d1 = 526 ms** (antes 43/529) y
`dsp_test` **release dial 7 = 50 ms, dial 1 = 1047 ms**, con los checks de tiempos
**al mismo punto de trabajo** (drive +6 dB = dial 6,09 y tono 0,3→0,6 = +6 dB);
las tablas de tau por dial no se han tocado ni un byte. Chirimbolo:
`RESULTADO: OK`.

## Combinaciones de los botones de ratio (16-dic)

Decisión del usuario: **no hace falta más oferta de compresiones**, así que
**pulsar dos o más botones de ratio —sean los que sean— activa directamente el
modo `all buttons in`** y marca los cuatro como pulsados; desde ahí, pulsar un
único botón vuelve al modo normal con ese botón como único seleccionado.

- Estado posible: `0` botones = sin limitación · `1` botón = su ratio ·
  `2..4` botones = all-in (eff 16,5 + lag de ataque + THD ×3 + aguja de GR
  sesgada + bias de umbral [PLUGIN «All Button Mode»; ARP §2.2]).
- Implementación: `dml_ratio_snap()` en `src/params.h`, aplicado en
  `Dsp::process` (vale también si el host o la automatización dejan 2 botones),
  en el pintado de roquers (`layout.h:rock_down`) y en el gesto de clic
  (`gui.cpp`), más el mockup. Reversible sin recompilar: **`DML_SNAPALL=0`**
  (recupera la hipótesis antigua «max-ratio», `DML_MULTIR`).
- Medido (`dsp_test` 20c): 4+20 y 8+12 dan **exactamente** lo mismo que los 4
  (GR 5,65 dB · THD 20,4 % a 100 Hz) y distinto de «20 solo» (8,80 dB · 2,7 %).
  La hipótesis del mapa multi-botón queda retirada de `docs/RESEARCH.md`.



- Maqueta: `file://…/DML-1176/mockup/index.html` (navegador; autoescala; la
  aguja ya lleva la balística de norma y la zona muerta del rectificador).
- `./build.sh` — compila y pasa la batería (dsp_test + 6 probes + mini‑host);
  8x `RESULTADO: TODO OK`. `./build.sh install` → `~/.clap/DML-1176.clap`.
- Medidor: `timeout 120 ./build/probe_meter` (balística/calibración/zona
  muerta). Sin recompilar: `DML_VUZ`, `DML_VUF0`, `DML_VUREF`, `DML_VUTH`.
- `./tools/battery.sh [pista.wav] [outdir]` — batería de escucha a ciegas
  (BLIND=1 baraja; la clave queda en INDEX.txt de /tmp/dml-bateria).
- `./tools/export_plate.sh` — placa 2× desde el mockup congelado (Chromium).
- Chirimbolo: `CHIRIMBOLO_MEASURE=thd|eq|transfer|dyn
  ~/mygits/DML-Chirimbolo/build/chirimbolo-cli build/DML-1176.clap
  [--param INDICE=VALOR]`.

## Avisos duros (heredados de 206xqp)

- No portar/cambiar nada del plugin sin OK explícito del usuario sobre la
  maqueta congelada.
- `docs/ref/` gitignoreado desde el día 1: el historial debe poder publicarse.
- Commits en español, sin ideogramas (revisar antes de commitear).
