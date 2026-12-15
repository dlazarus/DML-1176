# RESEARCH — 1176LN: fuentes y hechos (fase 2)

> Todo hecho relevante lleva **cita de origen**. Los documentos están en
> `docs/ref/` (gitignored). Etiquetas de fuente:
>
> - **[MANUAL]** Manual de usuario UA 1176LN (2009, reissue), PDF oficial
>   (`media.uaudio.com/assetlibrary/1/1/1176ln_manual.pdf` → `1176ln_ua_manual.pdf`)
> - **[PLUGIN]** Manual UAD "1176 Classic FET Compressor" (help.uaudio.com,
>   HTML en `ua_uad_1176_help.html`)
> - **[MASON]** masonaudio.org/diy/comp1176 (build DIY rev F: topología,
>   medidas y calibración; 9-2019 aprox.)
> - **[MDPI]** Moore A., "Dynamic Range Compression and the Semantic
>   Descriptor Aggressive", Applied Sciences 10(7):2350, 2020 (open access)
> - **[AES142]** Moore & Wakefield, AES 142 preprint (paper homólogo ampliado)
> - **[ARP]** Moore A., "All buttons in: an investigation into the use of the
>   1176 FET compressor in popular music production", ARP Journal 2011
> - **[GYRAF]** esquema UREI rev F (gyraf.dk/gy_pd/1176/1176sch.gif, 3440×1592)
> - **[AXT]** axtsystems.com 1176lnr: esquema (`1176lnr_axtsystems_sch.pdf`),
>   FET-matching y calibración
> - **[FOTO]** fotos del reissue negro en `docs/ref/` + zooms (GEOMETRY.md)

## 1. Topología (cadena de señal)

- **Feedback compressor**: la sidechain se toma DESPUÉS de la ganancia
  (salida) y la CV vuelve al elemento de control [ARP §2.1 "the audio is sent
  through the FET and then a side chain signal is sent to the detector";
  MASON §3 "signal used for gain control is sensed after the gain reduction
  (feedback style)"].
- Cadena [MASON §3]: **potenciómetro de entrada (atenuador) → transformador
  de entrada → amplificador clase A → etapa GR con FET → amplificador push-pull
  clase AB → transformador de salida** (el trafo de salida forma parte de la
  realimentación del etapa de salida).
- El elemento de GR es un **FET como resistencia variable** en un atenuador
  (el manual UA lo describe: "acts like a resistor whose resistance is
  controlled by the voltage applied to its gate…" [ARP §2.1 citando MANUAL]).
  Entrada "bridged T-control" 600 Ω [MANUAL Specifications].
- Dos FET BF245A: uno para GR y otro para el medidor [MASON §7].
- El "LN" (low-noise) es la revisión C/D/E de Brad Plunkett (1970–73,
  blackface); el reissue actual de UA es reissue fiel de **rev D/E**
  [ARP §2.1 lista de revisiones; MASON §2]. El trafo de entrada existe en
  estas revisions (rev G lo eliminó [MASON §2]).

## 2. Mandos — hechos con fuente

### INPUT
- Controla **umbral y cantidad de señal a la vez** [MANUAL (1); PLUGIN
  "Parameters"]: "Higher settings will therefore result in increased amounts
  of limiting or compression" [MANUAL].
- **"the label values are somewhat arbitrary; the knobs are not calibrated to
  any particular dB values"** [PLUGIN "Input"]. "Incluso en ∞ pasa señal"
  [PLUGIN].
- **"24" (12 h) ≈ unity gain** para arrancar [MANUAL Step 5]. Y 0 VU = +4 dBm
  [MANUAL (7)] ⇒ en el plugin `0 VU = -18 dBFS` (decisión usuario) ⇒
  0 dBu = −22 dBFS. Con la ganancia interna de 45 dB ±1 [MANUAL Specs] y el tope
  de +22 dBm (=+18 dB sobre el 0 VU), el pote de entrada atenúa ~27,5 dB en "24"
  y el de salida ~17,5 dB: el recorrido real del INPUT es **hasta +27,5 dB de
  drive** y el del OUTPUT **hasta +18 dB** (15-dic, `DML_INGAIN=5,5` y
  `DML_OUTGAIN=3,6 dB/dial`; contraste independiente: las curvas Urei 1972/1989
  están tomadas a +26 dB de ganancia). Ver `docs/PLAN.md` "Niveles finos".
- **Al mínimo NO silencia** (corrección del usuario 15-dic, revierte el −∞ que
  se asumió el 14-dic a partir del "passive attenuator" del [2-1176 Manual]): la
  entrada es un **atenuador pasivo puente-T de 600 Ω** [MANUAL Specs] con pote
  10K audio taper [STUDIOELECTRONICS] — cortocircuitado, no abierto: atenuación
  **acotada**. Dato de experiencia del usuario: «al mínimo baja unos 45 a 50 dB»
  ⇒ `DML_INFLOOR = −48 dB` (medido −48,02 en `probe_levels`). El OUTPUT sí
  conserva −∞ (el usuario pidió cambiar solo el INPUT).
- Subir INPUT **aumenta la distorsión** [PLUGIN "Input" Note].
- **Sentido de giro (documentado como contradicción UA)**: la serigrafía
  impresa del frontal (medida en [FOTO]/GEOMETRY.md) pone **0 a las 5 h, 24 a
  las 12 h, ∞ a las 7 h → los números CRECEN ANTIHORARIAMENTE**. La prosa de
  ambos manuales UA dice "rotate clockwise to increase" [MANUAL p.8, PLUGIN
  "Input"], y [ARP] anota "The control for attack and release works counter
  clockwise". Decisión de proyecto: **el plugin sigue la serigrafía impresa**
  (valor del parámetro = número impreso; el puntero crece antihorario en las
  perillas grandes). Es además lo que hace el mockup congelado.

### OUTPUT
- Solo nivel final (make-up): "The Output control does not affect the amount
  of compression" [PLUGIN "Output"]. Subirlo también aumenta distorsión
  [PLUGIN Note]. Mismo dial 0…48/∞ [FOTO].

### ATTACK
- Rango **20 µs … 800 µs**; lo más rápido, tope horario (CW); lo más lento,
  CCW; **CCW-del-todo = OFF**: sin compresión, la señal sigue pasando por el
  circuito y añade "color" [MANUAL (3); MANUAL Step 8; PLUGIN "Attack"].
- Escala impresa: cifras 1/3/5/7 en las 4 esquinas (1 abajo-izq, 7 abajo-cha,
  sentido **HORARIO**, [FOTO zoom]); "OFF" impreso bajo ATTACK [FOTO].
- **"muy poca diferencia audible entre posiciones 1 y 4" de ataque** (crítica
  de escucha del autor) [MDPI §3.1].
- El ataque real **depende del ratio**: "lower ratios will maintain the
  fastest attack times" [PLUGIN "Attack"].
- Nota: el manual de ARP escribe "200-800 µs" [ARP §2.1] — errata del paper;
  el MANUAL y PLUGIN dicen 20–800 µs.

### RELEASE
- Rango **50 ms … 1.1 s**; lo más rápido, CW [MANUAL (4); PLUGIN "Release"].
  **No tiene OFF** (el Step 6 del MANUAL pone "Attack and Release fully CCW
  (in the case of the Attack knob, to its OFF position)" — solo ATTACK tiene
  OFF; confirmado por [FOTO]: "OFF" está pegado al ATTACK).
- **Release program-dependient, tres piezas** [PLUGIN "About Program-Dependent
  Release"]: (a) release RÁPIDO tras transitorios, (b) release LENTO tras
  señal sostenida de alto RMS, (c) **transition time**: cuánto tiempo debe
  estar "en compresión" para que active el lento. Motivación citada: evitar
  dropouts prolongados tras transitorios y evitar pumping en compresión
  sostenida.
- Regla de uso: rápido → "pumping/breathing"; lento → el material suave queda
  tapado por la GR del fuerte [MANUAL (4)].

- **16-dic: EVIDENCIA CUANTITATIVA de la doble constante — mediciones en
  hardware real [COX]** (Zachary Cox, "Compression Study 4: UREI 1176LN Rev D
  GR Curves", blog inside-blackbird/zacharycoxaudio, feb-2016; envolventes GR
  fotografiadas, dial RELEASE 7, ratio 4:1, 1 kHz):
  - transitorio (burst): "the release throws back the gain in a steep scoop,
    lasting **just over 200 ms**"
  - señal sostenida: "lasting **around 1400 ms**" -> ratio sostenido/burst ~7x
  - a 5 kHz: burst "around 100 ms", sostenido "850 ms" (ratio ~8,5x) -> la
    release hardware depende además del programa/frecuencia (más allá de
    nuestra doble constante)
  - COMPARACIÓN con nuestro modelo (retorno completo GR<0.5 dB, IN 8, r4,
    dial 7, 1 kHz): RAPIDO 107 ms (Cox ~200), SOSTENIDO 392 ms (Cox ~1400),
    ratio nuestro 3.7x (Cox ~7x). Es decir: la DIRECCION de la hipotesis (y
    su realidad fisica) CONFIRMADA en aparato; la MAGNITUD del x4 es
    CONSERVADORA (hardware sugiere ~7x, y el sostenido del dial 7 real mas
    largo aun). Ojo: lecturas a ojo sobre graficos, unidad Rev D concreta;
    [PLUGIN] advierte de que lenta y transition TIME varian entre
    revisiones (Bluestripe/AE vs Blackface). Palancas sin recompilar:
    DML_RELSLOW (hoy 4; 6-8 acercaria al ratio medido) y DML_RELTRANS (120 ms).
  - DECISION FINAL (16-dic, oreja del usuario): se mantiene x4 — "me suena
    bien"; preferencia de tiempos RAPIDOS en este aparato. Cox queda como
    referencia, no como objetivo.
  - Wikipedia [WIKI-1176] corrobora la formulacion exacta: "The release time
    is program-dependent: it is quicker after transients to obtain a more
    consistent level, but it slows down after sustained and heavy compression
    to reduce pumping artifacts."

### RATIO (4 botones)
- 4/8/12/20; 12 y 20 se usan como limiting [MANUAL (5); ARP citando Shanks
  2003]. **El umbral sube con el ratio**: "selecting higher ratios also
  raises the threshold level" [MANUAL (5) y ARP §2.1 citando el mismo].
- **La rodilla también depende del ratio**: alta ratio = rodilla dura; baja =
  rodilla suave (características de transferencia Urei 1989, Fig. 1 [ARP]).
- **Combinaciones de botones — RESUELTA POR DECISIÓN DEL USUARIO (16-dic)**: no
  hace falta más oferta de compresiones. **Pulsar dos o más botones de ratio,
  sean cualesquiera, equivale al «all buttons in»** (el estado se convierte a los
  4 y la placa marca los 4); desde ahí, pulsar un solo botón vuelve al modo
  normal con ese botón único. El espacio de estados es, por tanto: 0 botones =
  sin limitación | 1 botón = su ratio | 2–4 botones = all-in. Implementado en
  `dml_ratio_snap()` (params.h) y se aplica en el DSP (`Dsp::process`), en la GUI
  (clic y pintado de roquers) y en el mockup; reversible con `DML_SNAPALL=0`.
  Medido en `dsp_test` 20c: 4+20 y 8+12 dan **exactamente** lo mismo que los 4
  (GR 5,65 dB y THD 20,4 % a 100 Hz) y distinto de 20 solo (8,80 dB / 2,7 %).
  Así se retira la hipótesis «max-ratio» (que no tenía fuente dura: ningún
  documento describe ratios intermedias con 2 o 3 botones; los contactos del
  roker cierran en paralelo las trayectorias de realimentación del FET
  [PLUGIN «All Button Mode»]).
- **Ratios medidas** (build rev F, a 0 dBu, Δin/Δout) [MASON §9]:
  4→**5.1**, 8→**8.2**, 12→**11.5**, 20→**20.5** (las curvas del clon
  coinciden con las del manual UREI original).
- **Ratio program-dependient**: "comprime fielmente al ratio elegido para
  transitorios, pero el ratio sube un poco después del transitorio; en qué
  grado depende del material" (Shanks 2003, UA Webzine, citado en [ARP §2.1]).

### All-Buttons ("all buttons in", "British Mode", "Nuke")
- Pulsar las 4 ratio a la vez. Efectos [PLUGIN "All Button Mode"; MANUAL (5)]:
  ratio real **entre 12:1 y 20:1**; **cambian los bias** de todo el circuito;
  **lag en el ataque de los transitorios iniciales**; **distorsión sube
  radicalmente**; el medidor "enloquece, a menudo descansando en máximo";
  curva "plateau", casi brick-wall pero lenta a transitorios [ARP §2.2].
- Uso típico: drums/rooms, "dirty" bass/guitar, vocals in-your-face
  [MANUAL (5); ARP §3].
- En el plugin UAD se activa con Shift-click en cualquier botón ratio
  [PLUGIN]. En el nuestro: los 4 botones pulsados (independientes) — igual
  que en el aparato.

### "Grit" / comp-distorsión
- Ataque+release al máximo (rápidos) = las micro-fluctuaciones de nivel se
  oyen como distorsión, sobre todo en all-buttons [PLUGIN "Grit"]. Mecanismo
  físico [ARP §2.2 citando Izhaki/Case]: si ataque/release son más rápidos
  que una fracción del periodo de la baja frecuencia, el compresor atenúa **dentro de cada
  ciclo** → armónicos (distorsión de bajas frecuencias).
- Medida: un 1176 hardware en settings agresivos midió **1.58 % THD** frente a
  0 % del software limpio usado como control [AES142 §1; correlación fuerte
  "aggressive"↔distorsión y ↔roughness en MDPI].

### METER
- Conmutador de 4 posiciones **GR / +8 / +4 / OFF**; OFF apaga el aparato;
  cualquier otra posición enciende; en +8/+4 la lectura 0 = +8/+4 dBm en la
  salida [MANUAL (6)(7)]. En GR se ve la reducción aplicada [MANUAL Step 9].
- Escala impresa del cristal (medida en [FOTO] zoom): fila superior VU
  **−20 −10 −7 −5 −3 −1 0 +1 +2 +3** (rojo de +1 a +3, banda); fila inferior
  **0 20 40 60 80 100** (GR) en la mitad IZQUIERDA del arco (descanso = 0 GR
  abajo-izquierda; 100 ≈ centro). Rombo UA dentro del cristal abajo-centro.
- Calibración GR [MASON §9 paso 4]: con 10 dB de caída real, el VU debe marcar
  −10 VU y el GR se ajusta (trim "zero" y "tracking") para leer su escala con
  short/abierto del lazo de bypass.
- En GR mode con all-buttons "el medidor se comporta extrañamente — es normal
  en el hardware" [PLUGIN "Meter Function"].
- ~~Mockup actual: GR mapeado lineal 0…10 dB → −50°…0° del arco~~ **CORREGIDO
  15-dic**: la aguja arranca en 0 VU y cae 1 dB por dB de GR (tope en −20);
  `+8`/`+4` leen la salida con 0 VU en +8/+4 dBm y `OFF` aparca la aguja bajo
  el −20 [UREI §4.6/§5.3.3, §3.3.1]. Ver `docs/VU-BALLISTICS.md` §3.

## 3. Specificaciones del aparato (reissue) [MANUAL Specifications]

| Parámetro | Valor |
|---|---|
| Impedancia entrada | 600 Ω, bridged T-control (floating) |
| Impedancia salida | 600 Ω (floating) |
| Respuesta | 20 Hz–20 kHz ±1 dB |
| Ganancia | 45 dB ±1 |
| Distorsión | 0.5 % THD 50 Hz–15 kHz **limitando**, en release 1.1 s; +22 dBm de salida con ≤0.5 % THD (el PDF imprime ">0.5%": por contexto es ≤0,5 %) |
| **Ancla absoluta del lazo (derivada)** | con 0 VU = +4 dBm = −18 dBFS, el tope de +22 dBm cae en **0 dBFS** y el techo del limiter del gráfico Urei (+3,7 dBu) en **−0,3 VU** ⇒ en el plugin, `DML_THR = −14 dBFS` (detector en picos, medidor en RMS: 3,01 dB + ~1,5 dB de rodilla) |
| SNR | >81 dB (30 Hz–18 kHz, señal al umbral de limitación) |
| Attack | 20–800 µs |
| Release | 50 ms–1.1 s |
| Dimensions | 19″ × 3.5″ × 12.25″ (2U) |

## 4. Costes/medidas de uso (para defaults y calibración)

- Presets profesionales de voz (contenido analizado del plugin UAD)
  [MDPI Tabla 3]: **attack pos. 1–4 = 93.3 %** de los presets; **release pos.
  5–7 = 100 %**; ratio 4:1 el más frecuente; all-buttons para coloración
  extrema.
- Combos usados en estudios [MDPI §3.1]: A3R7, A1R7, A3R5, A1R5 (en 4:1 y
  all-buttons).
- "Dr Pepper": attack 10 h, release 2 h, 4:1, input alto — voz gruesa
  (Clouser/Jim Scott) [ARP §3].
- CLA (voces): 4:1 + release rápido; Elmhirst (Rehab): ataque muy rápido,
  release "super-fast", ~10 dB de compresión [ARP §3].
- Bass: 4:1 el más común; mantenerse lejos de los ajustes más rápidos para no
  distorsionar graves (Senior 2009) [ARP §3]; Owsinski: 8:1, attack ~12 h,
  release 3–4 h [ARP §3].
- Drums/rooms: all-buttons o GR 3–5 dB con mono room mic (Newland) [ARP §3].

## 6. Curva de transferencia — UREI 1989 (digitalizable)

`docs/ref/urei_transfer_characteristics_1989.jpg` (Fig. 1 del paper ARP,
cortesía del manual Urei 1989; también `UREI_compression_ratios_manual.jpg` y
`1176_compression_ratios_mason.gif` con la versión del manual y la medida del
clon DIY, casi idénticas). Lectura cualitativa de la figura (ejes: dB input
−35…−10, dB output −10…+14):

- Zona lineal 1:1 desde −35 hasta ≈ −27 dBu de entrada.
- **Rodilla progresiva y muy suave en todos los ratios**; no hay codo: la
  curva se separa de la diagonal gradualmente ("compression" rotulado desde
  ≈ −22 dB con la "THRESHOLD" ≈ −25 dB @ +2 dB de salida).
- **Ratio más alto = la curva se separa antes (umbral efectivo más alto) y
  aplasta antes**: a input −10, 4:1 queda ≈ +3.4 de salida, 8:1 ≈ +3.1, 12:1
  ≈ +2.9 y 20:1 ≈ +2.7 (todas convergiendo a ~+3…+4; el 20:1 se aplana ya
  desde ≈ −18 de entrada). Cuantitativo basta para el arranque del modelo;
  **pendiente fase 4: digitalizar la rejilla de la figura** y ajustar la
  curva del DSP a los puntos (con `DML_*` hooks).
- Coherente con la prosa: umbral crece con el ratio [MANUAL (5)], rodilla
  blanda→dura al subir ratio [ARP Fig.1].

También descargada: `1176_block_diagram.png` (diagrama de bloques del
manual: entrada→atenuador→trafo→ampl. clase A→GR→clase AB→trafo salida,
feedback al detector).

## 5-ter. Paso 14 (18-dic): verdades de campo medidas por los probes

- **probe_response** (1 kHz, INPUT 5, CV cruda): GR dB por nivel (dBFS) ×
  ratio: r4 / r8 / r12 / r20 / all-in ≈
  -20 → 4.0/4.1/4.0/3.8/3.8; -10 → 10.2/11.1/11.5/12.0/11.5;
  0 → 16.8/18.4/19.2/20.1/17.6; +5 → 19.9/21.8/22.7/23.8/19.2 (tabla tras
  THROCT=0.75: r20 ya da MAS GR que r4 a igual nivel, orden correcto en toda
  la tabla; all-in entre 12 y 20 como dice [PLUGIN]). Pendientes locales
  (-16..-3 dBFS): 0.331/0.27/0.24/0.19 vs asintóticas 1/eff
  0.196/0.122/0.087/0.049 — la
  rodilla deja todo por encima; pendiente absoluta del dial INPUT ≈ 1.2 dB
  de GR por dial a −10 dBFS (monótona). El hallazgo r20-vs-r4 invirtió
  DML_THROCT (ver decisions).
- **probe_times**: t90 ataque dial 7→1 a 1 kHz ≈ 0.8→2.2 ms (el número
  incluye dinámica del lazo; lo importante: orden correcto y 50 Hz ~3× más
  lento que 1 kHz desde el fix del estimador). Release al 50%: burst
  (rápida) 24 ms@d7 … 559 ms@d1; sostenida (lenta) 81 ms@d7 … 1814 ms@d1.
  La spec [MANUAL] 50 ms/1.1 s es la constante rápida; nuestra métrica de
  semivida con la rodilla softplus encoje ~2× (ajustable con DML_RELMIN/MAX
  en el paso 15 a oreja). Ratio 4 vs 20 al mismo dial: sin inversión de
  ataque (cita "lower ratios fastest" cumplida de forma laxa).
- **probe_clicks**: 12 cambios en caliente con slew del CV (DML_CVSLEW=0.6):
  peor salto 0.11 (límite 0.35; natural 0.071). Sin slew: 0.66 (INPUT 10→0).
- **chirimbolo** (nivel 0 dB, ATTACK=0 → THD solo trafo/salida): 1 kHz 1.65 %
  (≈ spec 0.5 % a −10.5; la THD escala con nivel²), INPUT 9: 8.3 %, 60 Hz:
  14.9 %, all-in (4 basculantes): 10.9 % vs r20 solo 1.65 % — "la distorsión
  sube radicalmente" [PLUGIN] cuantificado. Respuesta (eq con ATTACK=0):
  plana con offset −0.57 dB (compresión del nivel de test por trafo), fase
  < 2° en todo el barrido.

## 5-bis. Paso 13 (18-dic): transformador, THD, all-in y agujas — lo modelado

- **Trafo de entrada** (src/dsp.h `softSat` + HPF): saturación suave
  y = x/√(1+(x·d/xs)²) con drive d = DML_THD·(f0/f)^DML_SATF·(allin?
  ALLINTHD:1). Justificación física: flujo φ ∝ V/(2πf) (a igual amplitud, los
  graves saturan el núcleo antes) sobre la cadena de [MASON §3]. THD
  senoidal ≈ Q²/8 con Q=A·d/xs. xs=3 → **0,15% a −10,5 dBFS/1 kHz** (spec
  0,5% "limitando" [MANUAL]: nuestro nominal es SIN limitar; en settings
  agresivos a 1 kHz medimos **1,4%**, coherente con el **1,58% medido** en
  hardware agresivo [AES142 §1]; a 60 Hz: 2,0% nominal y **12,2% grit**
  at7/re7/r20/IN8 — el "grit" de [ARP §2.2] emerge sin modelo extra).
  OUTPUT satura suave el final (DML_OUTSAT=6): "Output subido aumenta la
  distorsión" [PLUGIN Note].
- **All-in**: ratio 16.5 + ataque ×2.5 (DML_ALLINATK; "lag en el ataque de
  los transitorios iniciales" [PLUGIN]; medido: t90 3,7 ms vs 0,8 ms en 20:1
  al dial 1), THD ×3 (DML_ALLINTHD; 9,1% vs 1,5% en 12 solo a 100 Hz),
  aguja GR +8 dB de sesgo (DML_ALLINMTR; "descansando en máximo")
  — **sentido CORREGIDO 15-dic**: el sesgo es un desplazamiento a la DERECHA
  (RESTA GR); ver 5-quater y umbral
  DML_ALLINTHR=0 default (la fuente no dice dirección del bias de umbral).
- **Balística (VU y GR = la misma)** — RESUELTA 15-dic con fuentes duras y
  re-ajustada: ver **`docs/VU-BALLISTICS.md`**. El aparato lleva *«a standard
  VU meter»* [MANUAL (6)], o sea UN galvanómetro: IEC 60268-17 / IEEE 152 /
  ASA C16.5 [SVI-QA][SVI-MEAS][FIDLER][WIKI-VU] piden 99% en **300 ms ±10%**,
  **igual en bajada**, sobretiro **1,0–1,5%** y resonancia **2,1 Hz ±10%**.
  El modelo (resonador 2º orden f0 2,1 Hz, ζ 0,82) mide **T99 314/308 ms,
  sobretiro 1,11% (0,096 dB) e "integration time" 182 ms** (la tabla
  ITU-T J.15 da ~165 ms al VU: valida el modelo). Antes: 195 ms y 3,55%.
  VU en dominio LINEAL con **zona muerta** del rectificador (replicada) y
  calibración **0 VU = senoidal a −18 dBFS RMS** (la normalización al pico de
  0 VU ya incluye el factor de forma 2/π: antes se leía −0,92 dB de más).
- **GR** — RESUELTA 15-dic: la aguja es **lineal en dB de GR** (el trim de
  *tracking* calibra 1 dB GR = 1 división VU: 10 dB → **−10 VU** [UREI §5.3.3,
  AXT VR54/VR55, MASON §1.4]) y **cae desde 0 VU**: *«Zero gain reduction is
  indicated by a quiescent current through the VU meter. When limiting occurs
  … the current in the VU meter is reduced … **the needle deflects
  downscale**»* [UREI §4.6]. Sin GR la aguja está en 0 VU; sin corriente (OFF)
  en el tope mecánico «justo debajo del −20 VU» [hoja de calibración Urei].
  Hasta 15-dic lo hacíamos **al revés** (0 dB GR abajo-izquierda, 0-10 dB
  estirados al arco) y con τ asimétricas 25/150 ms (sin base: mismo metal).
- **Bicho gordo corregido** (hallazgo del probe THD): el estimador de
  frecuencia por cruces calculaba f en kHz pero el guard estaba en Hz →
  fEst_ nunca se actualizaba y la dependencia de ataque con la frecuencia
  estaba APAGADA en v1; además el suavizado era "por muestra" dentro de un
  update "por cruce" (τ real ~18 s). Corregido: f=500/t[ms], τ 50 ms por
  cruce, y el reloj de cruces entra en el stream de estado.
- Lo que sigue siendo hipótesis (probes paso 14): exponente SATF=0.5 (¿lineal
  en 1/f o menos?) y el notch ~1,5 kHz del all-buttons (no modelado: sin fuente
  dura; ver §5 original). El mapa multi-botón dejó de ser hipótesis el 16-dic:
  por decisión del usuario 2+ botones = all-in (ver §2 RATIO).

## 5. Pendientes (fase 4/5 de DSP)

- Lectura a fondo del esquema [GYRAF]/[AXT]: red RC de attack/release, acoplamiento
  del detector, y **por qué el ataque depende de la frecuencia de la señal**
  (lore del 1176; falta cita dura — buscar en esquema + papers de Moore).
- ~~Qué equivale la escala GR 0–100 en dB~~ **RESUELTO 15-dic**: la fila de
  puntos 0…100 del cristal es el **% de desvío a fondo de escala** del vúmetro
  (100 cae bajo el 0 VU — ver docs/ref/vumeter*.jpg), NO una escala de dB. El
  GR se lee en la fila VU de arriba, 1 dB : 1 división, tope en −20 [UREI
  §5.3.3]. Ver `docs/VU-BALLISTICS.md`.
- El "notch ~1.5 kHz" que se oye en all-buttons: no aparece en estas fuentes;
  buscar en [ARP] §6/§7 o papers de Moore; si no, modelar como coloración
  ancha + distorsión y validar a oído.
- Manual de servicio con esquema del reissue (rev D/E) — buscar copia.

## 5-quater. Paso 21 (15-dic): medidor all-in — investigación y dirección correcta

El usuario detectó con **vídeos de la unidad real** que nuestro medidor all-in
iba en dirección equivocada (en el plugin la aguja caía a la izquierda; en los
vídeos, con el aparato en reposo y el meter en GR, al meter los 4 botones la
aguja **se clava a la derecha** y con audio lee desplazado a la derecha "como
un voltaje extra"). Fuentes:

- **[ACCESS 2025]** (accessanalog.com/1176-fet-compressor-explained/,
  consultado 15-dic): *"the compression curve is constantly shifting rather
  than sitting at a fixed slope, and **the gain reduction meter will swing
  wildly and often rest at maximum**. That is normal, and it does not harm the
  unit."*
- **[MANUAL Step 9]** (UA 1176LN v3): el modo All-Button se presenta como
  experimento libre ("Experiment by selecting different Ratios, and by trying
  'All-Button' mode…"); de aquí viene la cita "resting at maximum" que repite
  [PLUGIN].
- **[PLUGIN / manual UAD]** (help.uaudio.com, UA 1176 Classic Limiter
  Collection): *"When the Meter Function is set to GR mode and multiple Ratio
  buttons are engaged, the Meter will appear to behave strangely. This is
  normal behavior in the 1176 hardware, and it is faithfully recreated in the
  plug-in."*
- **Lógica eléctrica** [UREI §4.6, ya en VU-BALLISTICS §3]: en GR, 0 dB de
  reducción = **corriente quiescente** (la máxima que el galvanómetro empuja
  hacia la derecha: aguja en 0 VU); limitar **reduce** la corriente ⇒ aguja a
  la izquierda. O sea "rest AT MAXIMUM" = máximo **desvío/corriente** = la
  **DERECHA**, no "máximo de GR = izquierda". All-in "cambia los bias de todo
  el circuito" [PLUGIN All Button] ⇒ voltaje extra en el medidor.
- **Vídeos de la unidad aportados por el usuario (15-dic)**: reposo + all-in ⇒
  aguja clavada en el máximo del recorrido (derecha); con audio ⇒ funciona pero
  marca varios dB más a la derecha.

**Implementación (paso 21)**: `DML_ALLINMTR` (default **8 dB**) ahora **RESTA**
a la GR leída = desplazamiento a la derecha. En reposo la lectura es −8 y
`needleAngle` la clampa en el **+3** (fin de la banda roja) = clavada; con
audio la lectura va 8 dB a la derecha de la GR real. `P_GR` ampliado a
**−8..20** (negativo = aguja a la derecha del 0 VU). `dsp_test` 20 reescrito.
Errores históricos que esta sección deja sin efecto: el +8 de v0.2.0 (signo
al revés: aguja media escala abajo) y el +20 del 15-dic por la mañana (clavada
en el final de escala IZQUIERDO).
