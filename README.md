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

> **Estado: v0.2.2.** Cerrado en esta versión: el **medidor all-in** replica
> al aparato —un «voltaje extra» clava la aguja **a la derecha** en reposo
> (por encima del 0 VU) y desplaza la lectura ~8 dB a la derecha con audio
> («swing wildly and often rest at maximum»; investigado con fuentes en
> `docs/RESEARCH.md` §5-quater—, sin tocar el lazo de compresión. Cerrado en
> **v0.2.1**: **ATAQUE y RELEASE son ya
> continuos entre las cifras del dial** —la perilla giraba suave pero la
> respuesta saltaba de 7 en 7 (el DSP redondeaba a dial entero); detectado
> analizando con DML-Chirimbolo—. En las cifras enteras suena idéntico a la
> 0.2.0: las anclas de spec no se han movido. Cerrado en **v0.2.0**: el
> **vúmetro** —que en la 0.1.0
> estaba mal—, ahora ajustado a norma **IEC 60268-17** y fiel al aparato (ver
> abajo, «Medidor ajustado a norma»), con el **cero alineado con el tono de
> prueba** (`0 VU` = −18 dBFS); los **mandos de nivel** calibrados a spec (INPUT
> hasta +27,5 dB de drive, OUTPUT hasta +18 dB, techo del limiter a 0 dBFS y
> suelo del INPUT al mínimo, ver «Niveles»); y los **botones de ratio**, donde
> pulsar dos o más activa directamente el `all buttons in`.
> Seguimos sin 1.0 a propósito: solo queda el **ajuste de gusto** que irá
> saliendo con el uso real en mezclas.
> Cerrado ya: el smoke del flush (lectura de parámetros con el transporte parado)
> **PASADO en REAPER 7.84** el 14-dic (ver `test/test-reaper-dml1176.rpp`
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
  **all-buttons-in** sube la distorsión ×3, añade lag al ataque y mete un
  **voltaje extra en el medidor**: la aguja se desplaza a la **derecha** —en
  reposo se **clava en el máximo del recorrido** (por encima del 0 VU, banda
  roja) y con audio marca ~8 dB más a la derecha de lo debido—, como en el
  aparato: *«the gain reduction meter will swing wildly and often rest at
  maximum»* [UA manual/Access Analog; ver `docs/RESEARCH.md` §5-quater].
- Cambios de parámetros sin clics (inercia del CV). (14-dic: el **bypass es
  del host** —botón Bypass de REAPER—, no del plugin: el aparato no tiene
  LED ni conmutador de bypass; el plugin tampoco.)
- Ventana X11 embebible de 1200×222 (formato 2U fiel) con **medidor ajustado a
  norma** (ver siguiente sección).

## Medidor ajustado a norma (15-dic)

El vúmetro del 1176 es **un vúmetro normal** (*«a standard VU meter»*, manual
UA): un solo galvanómetro al que van a parar tanto el nivel de salida (modos
`+8`/`+4`) como la reducción de ganancia (`GR`). La investigación completa,
con citas, está en **[`docs/VU-BALLISTICS.md`](docs/VU-BALLISTICS.md)**; lo
que se corrigió:

| Cosa | Antes | Ahora (medido) |
|---|---|---|
| Balística (IEC 60268-17: 99 % en 300 ms ±10 %, igual bajando) | 195 ms | **T99 314 ms subiendo / 308 ms bajando** |
| Sobretiro de la aguja (norma 1,0–1,5 %) | 3,55 % (0,30 dB) | **1,11 % (0,096 dB)** |
| «Integration time» (burst 5 kHz a −2 dB; VU ≈ 165 ms) | 117 ms | **182 ms** |
| Dirección del GR | subía desde abajo | **cae desde 0 VU** — *«the needle deflects downscale»* (manual Urei §4.6) |
| Escala del GR | 0–10 dB = arco entero | **1 dB de GR = 1 división VU** (calibración Urei §5.3.3: 10 dB → −10 VU) |
| Lectura de una senoidal de referencia | −0,92 dB | **0,00 VU con la salida a −18 dBFS RMS** (1 kHz) |
| Zona muerta del rectificador | no existía | **replicada**: −1,9 dB a −20 VU, clavada hacia −35 dB |

Detalles: `P_VU` reporta ahora el nivel de salida en **dBu** (`0 VU` en modo
`+4` = +4 dBm = −18 dBFS; el modo `+8` lee 4 dB más abajo, como en el aparato).
`P_GR` sigue siendo la reducción en dB positivos y la aguja la pinta hacia
abajo. Hooks para seguir ajustando sin recompilar: `DML_VUF0` (2,1 Hz),
`DML_VUZ` (0,82), `DML_VUPRE`, `DML_VUREF` (−18 dBFS), `DML_VUTH`/`DML_VUTHK`
(zona muerta) y `DML_VUFORM` (trim de calibración). Todo esto va **solo por la
rama del medidor**: el lazo de compresión no se ha tocado.

> Consecuencia útil: el vúmetro **no es un instrumento de medida** —tiene
> 300 ms de inercia, zona muerta y lee los picos del programa 6–10 dB por
> debajo del pico real. Para medir niveles están `rmsDb()` y las sondas.

## Niveles (15-dic)

Anclas absolutas del aparato, todas con fuente y medidas en
`./build/probe_levels` (derivación completa en `docs/PLAN.md`, «Niveles finos»):

| Ancla | Valor en el plugin |
|---|---|
| 0 VU en modo `+4` | **tono de −18 dBFS** a 1 kHz (convención pico ≡ RMS del tono, 16-dic; su RMS real es −21 dBFS) |
| Unity de mandos | INPUT = OUTPUT = «24» (dial 5) ⇒ 0,00 dB (medido −0,02) |
| Tope del INPUT («∞») | +27,5 dB de **drive** (medido +27,48) |
| Tope del OUTPUT («∞») | +18 dB sobre el 0 VU = **+22 dBm** (medido +17,98) |
| INPUT al mínimo | **−48 dB**, no silencio (medido −48,02) |
| Techo del limiter (12:1/20:1) | **−0,3 VU** = +3,7 dBu (medido −0,27 / −0,78) — como las curvas Urei 1972/1989 |
| Techo de la etapa de salida | ~0 dBFS (= +22 dBm), con rodilla dura para no ensuciar el THD |

### El cero del medidor: `0 VU` = tono de prueba a −18 dBFS

**Decisión de proyecto del 16-dic:** la referencia se toma sobre el **nivel del
tono de prueba tal como lo da la DAW** —para una senoidal se usa el mismo número
como pico y como RMS—, de forma que un tono de **−18 dBFS clava la aguja en
0 VU**. Consecuencia asumida: la aguja lee **+3,01 dB por encima del RMS
verdadero** de la señal (un vúmetro estricto de RMS, como el del aparato —que se
alinea con voltímetro de CA: 0 VU = +4 dBm = 1,23 V RMS—, leería 3 dB más abajo
con ese mismo tono). Medido (`dsp_test` 21c/21e, IN=OUT 12 h, sin botones de
ratio, modo `+4`, 1 kHz):

| tono de prueba | su RMS | aguja |
|---|---|---|
| **−18 dBFS** | −21,0 dBFS | **0,00 VU** ✓ |
| −15 dBFS | −18,0 dBFS | +3,03 VU |
| −12 dBFS | −15,0 dBFS | +6,01 VU |
| −21 dBFS | −24,0 dBFS | −3,02 VU |

Dos cosas a saber con esta convención: (1) para alinear, dale el tono **tal cual
lo da REAPER** (−18 dBFS) y ya; (2) el techo del limiter, que en las curvas Urei
vale +3,7 dBu y se leía −0,3 VU, ahora **se lee ≈ +2,7 VU** —es la misma señal,
solo cambia dónde se pone el cero de la aguja. Si alguien prefiere la convención
RMS estricta, es una variable: `DML_VUREF=-21` (sin tocar código).

A igualdad de dial, con esta calibración el plugin **comprime ~5 dB menos** que
en la versión de ayer (el umbral absoluto subió 6 dB para que el techo del
limiter caiga en 0 VU, como en el gráfico de Urei) y los mandos llegan bastante
más lejos arriba de las 12 h. Para recuperar un ajuste viejo, sube INPUT ~1
división. Todo es regulable sin recompilar: `DML_THR`, `DML_INGAIN`,
`DML_OUTGAIN`, `DML_INFLOOR`, `DML_OUTSAT`, `DML_OUTSATN`, `DML_VUREF`.

## Verdad de campo

```bash
./build.sh            # -> 8x "RESULTADO: TODO OK" (bateria DSP + 6 probes
                      #    + mini-host CLAP)
./build.sh install    # -> ~/.clap/DML-1176.clap
```

Sondas de medición incluidas (tablas CSV a stdout, con invariantes):
`build/probe_meter` (balística, calibración, planicidad y zona muerta del
medidor), `build/probe_levels` (mapa de mandos de nivel, suelo del INPUT y
curva de transferencia contra las de Urei), `build/probe_response` (GR vs nivel × ratio), `build/probe_times`
(ataques y releases reales por dial), `build/probe_clicks` (peor salto en
cambios calientes), `build/probe_wav` (pistas de prueba a `build/wav_*.wav`).

Batería de escucha a ciegas para calibrar a oreja:

```bash
./tools/battery.sh                       # pista sintética interna
./tools/battery.sh mi-toma.wav           # con tu material (respeta su SR)
BLIND=1 ./tools/battery.sh mi-toma.wav   # baraja: puntúa sin ver la receta;
                                         # la clave, en INDEX.txt (no abrir
                                         # hasta terminar)
```
Integración objetiva con el [DML Chirimbolo](https://github.com/dlazarus/DML-Chirimbolo):

```bash
CHIRIMBOLO_MEASURE=thd ../DML-Chirimbolo/build/chirimbolo-cli build/DML-1176.clap --param 2=0
```

## Frontal (congelado en `mockup/index.html` v47)

- **INPUT** y **OUTPUT**: perillas grandes con la escala de puntos y cifras
  0…48/∞ del frontal con **taper logarítmico** como los potenciómetros
  originales («AUDIO TAPER»): 12 h («24») = **unity** [manual UA]. En el mínimo
  el **OUTPUT** corta del todo (−∞), pero el **INPUT no silencia**: queda a
  **−48 dB**, porque la entrada del aparato es un atenuador **pasivo** puente-T
  de 600 Ω que se cortocircuita, no se abre (dato de experiencia: «baja unos 45
  a 50 dB»; `DML_INFLOOR`). Recorridos calibrados a spec: INPUT hasta **+27,5 dB
  de drive** (5,5 dB por división sobre las 12 h) y OUTPUT hasta **+18 dB**
  (= **+22 dBm**, el tope de salida del aparato, que con nuestra referencia cae
  en 0 dBFS). **Interacción estándar**
  (decisión 14-dic): girar a la
  derecha / rueda arriba = más; el puntero sigue al ratón. (La serigrafía
  conserva la escala del aparato, que crece al revés: a las 12 h —unity—
  coinciden; fuera de ahí los números son decorativos. Los valores del dial
  no son dB).
- **ATTACK** y **RELEASE**: perillas pequeñas con sus cifras 1–7, sin OFF
  (decisión 14-dic: el attack del aparato no lleva OFF; para «sin
  compresión» se sacan los cuatro botones RATIO).
- **RATIO**: cuatro botones basculantes 4 / 8 / 12 / 20. Clic normal = **solo
  ese** (clic en el único pulsado los suelta todos → sin limitación);
  **Ctrl-clic / Alt-clic es aditivo**, y **dos o más botones pulsados = el mítico
  *«all buttons in»***: se marcan los cuatro y se aplica su modo (ratio ~16,5,
  ataque con lag, ×3 de distorsión y aguja de GR descansando en máximo). Desde
  ahí, pulsar un botón vuelve al modo normal con ese solo. No hay combinaciones
  intermedias (decisión del usuario; `DML_SNAPALL=0` las recupera como «max-ratio»).
- **Medidor** ámbar con aguja: doble escala VU/GR, arco rojo, conmutador
  **METER** (GR / +8 / +4 / OFF). En `GR` la aguja **arranca en 0 VU y cae**
  al comprimir (como en el aparato); en `+8`/`+4` lee la salida y `+8` marca
  4 dB más abajo. `OFF` la aparca en el tope mecánico, bajo el −20. La fila de
  puntos 0…100 del cristal es el **% de desvío** del vúmetro, no una escala de
  dB. (Sin LED de bypass: decisión 14-dic.)
- Ventana horizontal (2U fiel, 5.4:1). Las serigrafías son reproducción de
  las originales: se mantienen como homenaje educativo, con el mismo criterio
  que en DML-1073 (ver "Licencia y marcas").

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
  arriba — el mismo criterio que en DML-1073. Si algún titular de marca lo
  solicita, se retira. Las fotos y documentos de referencia viven en
  `docs/ref/`, fuera del historial de git.
