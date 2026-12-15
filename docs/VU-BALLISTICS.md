# Balística y requisitos del vúmetro (investigación 15-dic-2026)

Motivo: el vúmetro es el único pendiente "objetivo" del proyecto (handoff 14-dic).
Antes de tocar nada, esto es lo que dice la norma de medidores y lo que hace el
aparato, con cita. Al final: gap medido contra nuestro código y especificación
propuesta. **Nada de esto está implementado todavía.**

## 0. Fuentes duras

| Clave | Fuente | Qué aporta |
|---|---|---|
| [SVI-QA] | J. G. McKnight (Magnetic Reference Lab), *Some Questions and Answers on the Standard Volume Indicator ("VU meter")*, 1971/2006 — discolathe.com/.pdfs/mcknight_qa-on-the-svi-6.pdf | Texto de las normas ASA C16.5-1942/1954, IEEE Std 152-1991 (retirada 1999) e **IEC 268-17 (= IEC 60268-17), 1990** (la que sigue viva): 300 ms ±10 % al 99 %, sobretiro 1.0–1.5 %, resonancia 2.1 Hz ±10 %, 1.228 V, 7.5 kΩ |
| [SVI-MEAS] | McKnight, *Measuring the Dynamics of a Standard Volume Indicator*, 1967 | Cómo se mide de verdad (Lissajous para f0; tarjeta + burst para sobretiro) |
| [FIDLER] | Michael Fidler, *Practical VU Meter Circuits* (michaelfidler.com) | Lista operativa de la norma: 99 % en 300 ms **en cualquier dirección**, sobretiro ≤1.5 % / subretiro ≥1 %, 0 dB con 1.228 V RMS (+4 dBu), respuesta ≤0.5 dB a 25 Hz y 25 kHz, 200 µA, 7.5 kΩ con 3.6 kΩ en serie |
| [WIKI-VU] | Wikipedia *VU meter* (cita ANSI C16.5, BS 6840, IEC 60268-17) | Rise 300 ms al 99 %, **fall time = rise time**, sobretiro 1–1.5 %, lectura 0 VU = 1.228 V RMS a 1 kHz sobre 600 Ω, escala −20…+3, picos de programa 6–10 dB sobre referencia, plancha 7.500 Ω |
| [WIKI-PPM] | Wikipedia *Peak programme meter* (IEC 60268-10/-18, ITU-R BS.645, ITU-T J.15) | Balística PPM (Type I 5 ms, 20 dB/1.7 s; Type II 10 ms, 24 dB/2.8 s) y **"integration time" del VU ≈ 165 ms** |
| [ACUÑA] | V. M. Acuña, *Method to Evaluate the Ballistics of Audio Meters*, AES e-Library 17844 | El VU no es ni media ni RMS: con crest factor, una subida de 3 dB de crest baja ≈ 6 dB (media), ≈ 3 dB (RMS) y **≈ 4 dB en el VU** |
| [UREI] | **Manual de usuario Urei 1176LN original** (archive.org `Urei_1176LN_owners_manual`) §3.3.2, §4.6, §5.3.3/5.3.4 | Cómo funciona y se calibra el medidor GR del aparato (dirección y 1:1 dB) |
| [MANUAL] | Manual UA 1176LN reissue (docs/ref/ua_manual.txt) p.10 §(6)(7), p.25-26 | "A **standard VU meter**"; GR/+8/+4/OFF; 0 = +8/+4 dBm de salida; OFF apaga la unidad; all-buttons "resting at maximum" |
| [AXT] | AXT Systems, *Dual 1176LN Calibration* (1176LN reissue) | Procedimiento con VR54 (tracking) / VR55 (zero): 0 VU sin GR, −10 dB con 10 dB de GR |
| [MASON] | masonaudio.org, *G1176 Calibration Procedures* 2005 | Idem con VR "GR meter Trck"/"Zero": 6 dB de GR reales → −6 dBVU |
| [FOTO] | docs/ref/vumeter*.jpg + foto de familia UA (docs/ref/1176_classic_limiter_collection_gallery_1.png) | La escala impresa: arriba VU −20 −10 −7 −5 −3 −1 **0** +1 +2 +3 (rojo +1…+3); abajo puntos **0 20 40 60 80 100** = **% de escala**, no dB |

## 1. Qué mide un VU (y qué no)

- **Rectificador de media + galvanómetro.** La aguja responde a la **media del
  valor absoluto** (no al RMS, no al pico), pero está **calibrada para leer el
  RMS de una senoidal**: 0 VU = 1.228 V RMS = +4 dBu a 1 kHz sobre 600 Ω, que en
  sistema terminated de 600 Ω son 2.5 mW = **+4 dBm** [SVI-QA §3, WIKI-VU]. La
  relación media|RMS de una senoidal es 2/π = 0.9002 → **−0.92 dB**: el
  amplificador del medidor lleva ese **+0.92 dB** dentro (o, en el VU pasivo, va
  en el valor de la resistencia de serie). Un VU digital que promedia |x| sin
  corregir ese factor lee **0.92 dB bajo** en tono.
- **Escala**: −20 … +3 VU con **−3 VU en el centro** exacto del arco [WIKI-VU];
  la fila de puntos 0…100 es **% de desvío a fondo de escala** (100 % = 0 VU),
  no una escala de dB [FOTO].
- **Uso real**: con música/voz los picos caen **6–10 dB por encima** de lo que
  marca el vúmetro [WIKI-VU]; de ahí el headroom de 10 dB (nivel máximo
  admisible) y el clip 6 dB más arriba. Un VU que "marca bajo" respecto al pico
  **es correcto**, no un fallo.
- **Plana en frecuencia**: la lectura no debe moverse más de **0.2 dB entre
  35 Hz y 10 kHz** ni **0.5 dB entre 25 Hz y 16 kHz** [WIKI-VU]; [FIDLER] da
  ≤0.5 dB a 25 Hz y 25 kHz. Un promediador |x| puro cumple esto de fábrica.
- **No linealidad de bajo nivel del hardware**: los dos rectificadores de óxido
  de cobre tienen su rodillón alrededor de 0.2 V y la aguja solo responde
  realmente por encima de ~0.4 V [WIKI-VU]. Es un defecto real del aparato, no
  un requisito; **no lo modelamos** (decisión: nuestro VU lee recto hasta −∞).
- **Ni media ni RMS**: con crest factor alto la balística del VU lo coloca a
  medio camino entre las dos lecturas (−4 dB por +3 dB de crest) [ACUÑA]. Es
  decir: la "media" del VU **con balística estándar ya** da ese compromiso; no
  hace falta inventar una ley mezcla.

## 2. Balística normativa (lo que hace "bien ajustado" a un vúmetro)

Todo del mismo paquete [SVI-QA §10][SVI-MEAS][WIKI-VU][FIDLER]:

| Requisito | Valor de norma |
|---|---|
| Tiempo de subida al **99 %** del paso (0 → nivel que lee 0 VU, senoidal 1 kHz) | **300 ms ±10 %** |
| Tiempo de **bajada** | **el mismo** (300 ms) — [WIKI-VU] "fall time is the same"; [FIDLER] "en cualquier dirección" |
| **Sobretiro** (overshoot) | **1.0 % – 1.5 %** del paso = **0.084 – 0.126 dB** |
| Frecuencia natural del galvanómetro | **2.1 Hz ±10 %** (período libre 0.47 s ±10 %) |
| "Integration time" (burst 5 kHz que lee 2 dB bajo referencia) | VU ≈ **165 ms** (frente a 5 ms PPM Type I / 10 ms Type II) [WIKI-PPM, ITU-T J.15] |
| Referencia | 0 VU = 1.228 V RMS (1 kHz), Z de entrada 7 500 Ω ±3 % |

**Modelo.** El galvanómetro es un **filtro de 2º orden** (masa + muelle +
amortiguamiento) [SVI-QA §10]: una baja-paso 2º orden con `f0` y `ζ` es el
modelo exacto, no un apaño. Con `OS = exp(−ζπ/√(1−ζ²))` y el 99 % en T99:

| f0 (Hz) | ζ | T99 subida | Sobretiro | T99 bajada | integ. −2 dB (burst 5 kHz) |
|---|---|---|---|---|---|
| 2.1 | 0.707 | 245 ms | 4.32 % (0.37 dB) | 245 ms | 174 ms |
| 2.1 | 0.80 | 298 ms | 1.52 % (0.13 dB) | 298 ms | — |
| **2.1** | **0.82** | **313 ms** | **1.11 % (0.10 dB)** | **313 ms** | **178 ms** |
| 2.1 | 0.85 | 338 ms | 0.63 % | 338 ms | 185 ms |
| 2.1 | 0.80 + pre-smooth 25 ms | 330 ms | 1.40 % | 330 ms | 187 ms |

(Simulación a 96 kHz de las mismas ecuaciones en diferencias que usamos en
`src/dsp.h`.) **Comprobación cruzada que valida el modelo**: con f0 = 2.1 Hz el
"integration time" sale **157–178 ms** frente al **≈165 ms** que la tabla de
[WIKI-PPM/ITU J.15] atribuye al VU. Es decir: el par `{f0 ≈ 2.1 Hz, ζ ≈ 0.8…0.82}`
reproduce a la vez los 300 ms, el 1–1.5 % y los 165 ms. No hay dos balísticas.

**Zona de cumplimiento**: T99 en 270–330 ms **y** OS en 1.0–1.5 % se solapa solo
para ζ ≈ 0.80–0.82 con f0 2.0–2.2 Hz. ζ = 0.707 (nuestro valor actual) es
**demasiado poco amortiguado** para la norma.

**Cómo se mide en un lab** (útil para nuestro probe) [SVI-MEAS]: f0 por
Lissajous tensión-corriente (cierre a línea = f0), y el sobretiro con una
tarjeta tapando la aguja y un paso de tensión, leyendo dónde "asoma" la aguja.

## 3. El medidor del 1176: qué hace el aparato (esto es lo gordo)

1. **Es un vúmetro normal y corriente, con sus balísticas de norma.**
   [MANUAL] §(6): *"Meter — A **standard VU meter** that displays either the
   amount of gain reduction, or output level…"*. Es decir: el **mismo**
   galvanómetro y **misma** balística sirve para VU y para GR; no hay una
   balística "de GR" aparte.
2. **Modos** [MANUAL §(7), UREI §3.3.1]: `+8`/`+4` = nivel de **salida**, con
   0 VU = +8 dBm o +4 dBm en la salida (al pasar de +4 a +8 la indicación
   **baja 4 dB** sin cambiar la salida real — prueba de norma). `GR` = reducción
   de ganancia. `OFF` **apaga la unidad** (no es "apagar el medidor").
3. **Dirección del GR: la aguja cae.** [UREI §4.6, textual]:
   > *"Gain reduction is indicated on the front panel VU meter by measuring the
   > bias on the VVR. […] **Zero gain reduction is indicated by a quiescent
   > current through the VU meter. When limiting occurs, and the VVR bias is
   > reduced, the current in the VU meter is reduced by an amount corresponding
   > to the amount of gain reduction, and the needle deflects downscale.**"*
   Con corriente = 0 (aparato sin alimentar) la aguja está en el tope
   mecánico: "the mark **just below the −20 VU**" [hoja de calibración Urei].
4. **El GR se lee en la escala VU, 1 dB : 1 división VU.** Procedimiento de
   calibración (tres fuentes independientes):
   - [UREI §3.3.2]: sin señal y con limiting desactivado (Attack OFF), el
     vúmetro en GR debe leer **"0"**.
   - [UREI §5.3.3] / [AXT]: con la unidad bajando la salida **10 dB**, elegir
     modo GR y ajustar el trim de *tracking* (R54/VR54) hasta leer **−10**;
     el trim de *zero* (R55/VR55) vuelve a 0 con attack OFF.
   - [MASON §1.4]: lo mismo con **6 dB** reales de GR → **−6 dBVU**.
   O sea: **aguja (dBVU) = −GR(dB)**, tope abajo en −20 (más de 20 dB de GR =
   aguja pegada al final de escala). Las cifras 0…100 de la fila inferior **no
   son la escala de GR**: son el % de desvío del vúmetro [FOTO].
5. **All-buttons** [MANUAL]: *"the meter will go wild, often **resting at
   maximum**"*. ~~"máximo" = máximo de GR = aguja abajo (izquierda)~~
   **CORREGIDO 15-dic (paso 21; vídeos del usuario + [ACCESS][PLUGIN]; ver
   RESEARCH 5-quater)**: "maximum" = máximo DESVÍO del galvanómetro =
   corriente máxima = la **DERECHA** (en GR la corriente es máxima con 0 dB de
   GR [UREI 4.6], aguja en 0 VU; limitar la REDUCE hacia la izquierda).
   All-in clava la aguja a la derecha en reposo y desplaza la lectura varios
   dB a la derecha con audio (`DML_ALLINMTR` = ese desplazamiento).
6. **Corriente quiescente**: en GR el driver del medidor *sostiene* la aguja en
   0 VU sin GR y la **resta** al comprimir. Por eso el "zero set" de GR se ajusta
   con corriente circulando, y por eso el null del driver (R74/R75 en el
   reissue, R71/R75 en el Urei) existe: anula el offset del amplificador del
   medidor.

## 4. Consecuencia: en qué dominio va cada filtro

- **Modo VU (+8/+4)**: el galvanómetro se alimenta de la **media rectificada de
  la tensión de salida** → la aguja es lineal en **tensión media**, la escala dB
  es la no-lineal impresa. Filtro en **dominio lineal** (como hacemos) ✔, más el
  **+0.92 dB** del factor de forma (§1), más el offset del modo (+8/+4).
- **Modo GR**: la calibración de *tracking* fuerza **1 dB de GR = 1 división
  VU**, luego la aguja es lineal en **dB de GR** (el lazo del 1176 es detector
  logarítmico: la CV es aproximadamente proporcional a dB, y eso es justo lo que
  el trim linealiza). Filtro en **dominio dB** y signo **negativo**.
- **La balística es una sola** (mismo metal): mismo `f0`, misma `ζ`, mismo T99
  arriba y abajo, en los dos modos. Nada de τ sube 25 ms / baja 150 ms.

## 5. Gap medido: lo que hacemos hoy vs la norma

Medido simulando las ecuaciones actuales de `src/dsp.h` (pre-smooth 25 ms +
resonador f0 = 3.2 Hz, ζ = 0.707 hardcoded como `1.414`) a 96 kHz:

| Requisito | Norma | Nosotros (medido) | Veredicto |
|---|---|---|---|
| T99 subida | 300 ±10 % (270–330 ms) | **195 ms** | ✗ 35 % rápido de más |
| T99 bajada | = subida | 195 ms (simétrico por construcción) | ✗ misma cifra |
| Sobretiro | 1.0–1.5 % (0.08–0.13 dB) | **3.55 % = 0.30 dB** | ✗ 2.4× |
| f0 del movimiento | 2.1 Hz ±10 % | **3.2 Hz** | ✗ |
| Integration −2 dB (5 kHz) | ≈165 ms | **117 ms** | ✗ (coherente con lo rápido que es) |
| Lectura de senoidal | = RMS (0.00 dB) | **−0.92 dB** | ✗ falta factor de forma +0.92 dB |
| Dirección GR | **downscale desde 0 VU** [UREI §4.6] | upscale desde abajo-izquierda (0 dB GR = aguja abajo) | ✗✗ **invertido** |
| Escala GR | 1 dB GR = 1 división VU, tope −20 | 0…10 dB GR → arco entero (`needleAngle`, `GR_ANG`, layout.h:124) | ✗ ~2× comprimida y en escala equivocada |
| Modo OFF | apaga la unidad (medidor sin corriente → tope mecánico bajo −20) | aguja a `ARC_AL` (extremo izquierdo del arco) | ~✓ (revisar: debe quedar **bajo −20**, en el tope) |
| Referencia 0 VU | +4 dBu (o +8) en salida | no definida (P_VU en dBFS sin dBu) | ✗ falta convención |
| Plana en frecuencia | ≤0.2 dB 35 Hz–10 kHz | promediador | ✓ (probar) |

Lo del **sobretiro y la velocidad** encaja con la queja típica "la aguja va
nerviosa/rebota": un vúmetro de norma es **más lento y más amortiguado** que el
nuestro. Lo del **GR invertido** es el fallo de fidelidad más gordo: en el
aparato la aguja **arranca en 0 (centro-derecha) y cae hacia la izquierda** al
comprimir; nosotros hacemos lo contrario.

## 6. Especificación propuesta (pendiente de OK del usuario)

1. **Balística única** (VU y GR): resonador 2º orden **f0 = 2.1 Hz, ζ = 0.81**
   (T99 ≈ 305 ms, OS ≈ 1.3 % = 0.11 dB, integration ≈ 175 ms). Pre-smooth del
   rectificador **0–10 ms** (suma retardo: con 25 ms hay que subir ζ a ~0.80 y
   se sale del rango; proponemos bajar `DML_VUPRE` a 5 ms y dejar ζ 0.82).
   Implementación: misma discretización actual (Euler simplético estable), pero
   `ζ` como parámetro (`DML_VUZETA`) en vez del 1.414 a pelo.
2. **Factor de forma**: `DML_VUFORM` = 1.1114 (**+0.92 dB**) sobre la media
   rectificada, para que una senoidal a la referencia lea **exactamente 0 VU**.
3. **GR en dB y hacia abajo**: aguja = **−GR dB** en la escala VU (pin por
   debajo de −20); eliminar `kGrUp_/kGrDn_` asimétricos y usar el mismo
   resonador sobre `gmax` en dB (`DML_GRUP/DML_GRDN` se retiran o quedan como
   compat).
4. **All-buttons**: el sesgo de reposo pasa de "+8 dB" a **aguja descansando en
   −8 VU** (equivalente bajo la convención correcta) — mismo efecto sonoro/visual,
   signo coherente.
5. **Referencia de línea**: `DML_VUREF` = nivel dBFS que lee **0 VU en modo +4**
   (default **−18 dBFS**, convención EBU/ITU de alineación; `+8` = aguja 4 dB
   más abajo). Documentado en README para poder linear con tono −18 dBFS.
6. **OFF**: aguja aparcada en el tope mecánico (por debajo de −20), no en el
   primer tick; opcionalmente atenuar la luz de la placa (gusto).
7. **Nueva herramienta `tools/probe_meter` (+ check en `dsp_test`)** que mide y
   ata en rojo: T99 subida/bajada, sobretiro en % y dB, integration time a
   −2 dB con burst de 5 kHz, lectura de senoidal vs RMS, y deriva de lectura
   35 Hz–10 kHz (≤0.2 dB) / 25 Hz–16 kHz (≤0.5 dB). Batteria: `RESULTADO: TODO OK`
   incluye estos números dentro de tolerancia de norma.
8. **No se toca el lazo de compresión** (nada de `DML_THR`, `DML_REL*`, tablas):
   esto es puramente la rama del medidor. Riesgo de regresión sobre el sonido
   aprobado: **cero** en DSP, solo cambia la aguja y el param `P_VU/P_GR`.

## 7. Preguntas abiertas (para el usuario)

1. **¿Dirección de la aguja en GR?** Fidelidad hardware = cae desde 0 VU
   [UREI §4.6]. La costumbre de plugin (UAD y compañía, y nuestro mockup hoy) es
   al revés. Proponemos fidelidad (es el criterio del proyecto), pero es un
   cambio que se nota a ojo.
2. **¿Qué viste tú en el vúmetro?** Si era "va rápido/rebota" → punto 6.1; si
   era "la aguja se mueve al revés que en el aparato" → punto 6.3.
3. **Referencia de alineación** (§6.5): −18 dBFS = 0 VU (propuesto) vs −20 dBFS
   (SMPTE) vs "que 0 VU caiga donde caiga hoy".
4. ¿Queremos **replicar la zona muerta del rectificador** de bajo nivel (§1) o
   mantener el VU recto? Proponemos: mantenerlo recto.


---

## 7. El cero del medidor: convención del tono de prueba (16-dic)

**Estado actual (decisión del usuario, 16-dic):** `0 VU` = **tono de prueba de
1 kHz a −18 dBFS**, tomando el nivel del tono **como lo da la DAW** (pico; para
una senoidal se asume el mismo valor como pico que como RMS). En el código es una
línea: `vuRefPk_ = db2lin(vuRefDbfs_)`, sin el √2 que llevaba antes.

### Por qué se cambió

El 15-dic se había anclado en RMS estricto (0 VU = senoidal con **RMS** −18 dBFS
= pico −15 dBFS), que es lo que haría el aparato: 0 VU = +4 dBm = **1,23 V RMS**
[MANUAL (7)], y el procedimiento de calibración de Urei se hace con **voltímetro
de CA** [UREI §5.3.2]. Al probarlo en REAPER, el generador de tono da la
**amplitud (pico)**, así que un tono «a −18 dBFS» tiene RMS −21 dBFS y la aguja
se quedaba en −3. El usuario eligió alinear con el número del tono: **0 VU con
el tono a −18 dBFS**, y aceptar que la aguja marque +3,01 dB sobre el RMS
verdadero.

### Medido (`dsp_test` 21c/21e y `probe_meter`; IN=OUT 12 h, sin ratio, modo +4)

| tono (pico) | RMS real | aguja |
|---|---|---|
| −21 dBFS | −24,03 dBFS | −3,02 VU |
| **−18 dBFS** | −21,03 dBFS | **0,00 VU** |
| −15 dBFS | −18,04 dBFS | +3,03 VU |
| −12 dBFS | −15,05 dBFS | +6,03 VU |

Planicidad con el cero nuevo: desvío ≤0,06 dB de 35 Hz a 10 kHz (norma ≤0,2) —la
zona muerta del rectificador sigue dando su caída progresiva hacia −20 VU (§1) y
no cambia: todo el conjunto se desplaza 3,01 dB.

### Lo que hay que recordar con esta convención

- La aguja **no** es una lectura de RMS: para comparar niveles reales (ruido,
 loudness, medida) están `rmsDb()` y las sondas, que sí son RMS verdaderos.
- El techo del limiter de las curvas Urei (+3,7 dBu, ancla física) se sigue
  comprobando en **dBu RMS** en `probe_levels`; en la aguja se lee **≈ +2,7 VU**.
- `P_VU` (dBu) sigue diciendo +4,0 dBu en 0 VU, o sea está en la misma convención
  del tono (3 dB por encima del dBu RMS real).
- Volver a RMS estricto sin recompilar: **`DML_VUREF=-21`**.
