# Cambios — DML 1176

Versionado 0.x: la **1.0** llegará cuando el ajuste de gusto con uso real en
mezclas esté cerrado. Cada entrada resume lo que **se oye** y lo que **se ve**;
las fuentes y las mediciones están en `docs/RESEARCH.md`, `docs/VU-BALLISTICS.md`
y `docs/PLAN.md`.

## v0.2.2 — 15-dic-2026

Ajuste del medidor all-in, detectado por el usuario en REAPER y corregido tras
**investigar con fuentes y vídeos de la unidad real** (`docs/RESEARCH.md`
§5-quater). El lazo de compresión y el sonido no se han tocado: solo la lectura
del medidor en all-in. Visto en REAPER por el usuario: OK.


### All buttons in: el medidor se desvía a la DERECHA (en reposo se clava por encima del 0 VU)

**Qué se ve**, replicando lo que enseña el aparato en los vídeos del usuario
(meter en GR, unidad en reposo, los 4 botones de ratio dentro):

- **En reposo** (sin procesar audio) la aguja **se clava a la derecha**: sube
  por encima del 0 VU hasta el final de la banda roja (máximo del recorrido,
  «swing wildly and often **rest at maximum**»).
- **Con audio** el medidor sigue funcionando, pero lee **~8 dB más a la
  derecha** de la reducción real — como un voltaje extra en el galvanómetro
  (el all-in «cambia los bias de todo el circuito» [manual UAD]).
- Sin los 4 botones dentro, la aguja se comporta como siempre (reposo en 0 VU;
  el GR cae 1 dB por dB hacia la izquierda, como en v0.2.0/v0.2.1).

**Investigación** (nueva sección `docs/RESEARCH.md` §5-quater; también
README y `docs/VU-BALLISTICS.md` ítem 5 corregidos): la frase
«resting at maximum» es máximo de **desvío/corriente** = la derecha (en GR la
corriente es máxima con 0 dB de reducción [UREI §4.6]), no «máximo de GR»
abajo. Dos interpretaciones previas quedan corregidas: el sesgo +8 de v0.2.0
(aguja por el medio) y un intento del 15-dic por la mañana (clavada a la
izquierda). El hook `DML_ALLINMTR` ahora significa «dB de desplazamiento a la
derecha» (default 8; `=0` apaga el efecto).

**Medido** (`dsp_test` 20 reescrito): GR real 9,0 → lectura 1,0 (8 dB a la
derecha); reposo all-in → −8 (clampa en el +3 del cristal = clavada); fuera
del all-in → 0. `./build.sh` → 8× `RESULTADO: TODO OK`; Chirimbolo
`RESULTADO: OK`.

## v0.2.1 — 15-dic-2026

Ajuste fino pedido por el usuario tras detectar el fallo **analizando el plugin
con DML-Chirimbolo**. El lazo de compresión no se ha tocado: en las cifras
enteras del dial el comportamiento es **idéntico a v0.2.0** (mismas tau
ancla). Oído en REAPER por el usuario: OK.

### ATTACK y RELEASE ahora son continuos (fallo detectado analizando con DML-Chirimbolo)

**Qué se oye**: girando ATTACK o RELEASE **entre dos cifras** (p. ej. entre 3 y
4) la respuesta ya cambia de forma continua, como el potenciómetro del aparato
real. Antes la perilla giraba suave pero el sonido saltaba de 7 en 7 (el DSP
redondeaba a dial entero y usaba una tabla de 7 puntos sin interpolar); en las
cifras enteras no cambia **nada**: mismas tau calibradas y mismos anclajes de
spec (at7≈20 µs, at1≈800 µs, re7=50 ms, re1≈1,1 s).

**Qué se ve**: el texto del parámetro muestra la cifra del aparato cuando cae en
ella («4») y un decimal entre cifras («3.5»).

**Medido** (`dsp_test` 8b/9b, muestra a muestra): ataque 3,0→3,5→4,0 =
51→38→22 µs; release 4,0→4,5→5,0 = 226→177→138 ms (interpolación log entre las
anclas `DML_ATKTAB`/`DML_RELTAB`). `probe_times` barre los medios: el burst de
release baja monótono sin plateaus. `./build.sh` → 8× `RESULTADO: TODO OK`;
Chirimbolo `RESULTADO: OK`.

**Implementación**: `dialTauLog()` en `src/dsp.h` (interpolación logarítmica
entre anclas vecinas; en cifra entera devuelve exactamente el ancla). commit
`6ae04cb`.

## v0.2.0 — 16-dic-2026

Medidor, niveles y botones de ratio. **El lazo de compresión no se ha tocado**:
las tablas de ataque/release y los ratios por botón siguen ancladas a las mismas
mediciones, con los mismos anclajes de tiempo (arranque 43 ms / caída 526 ms).
Cambian el medidor, la rama de niveles y la interacción de los roquers.

### Vúmetro: ajustado a norma y fiel al aparato

En 0.1.0 el medidor estaba mal (balística de primera generación, factor de forma
de −0,92 dB y **GR invertida**, subiendo con la compresión). Ahora:

- **Balística de ballistómetro de 300 ms** (norma **IEC 60268-17**, también
  IEEE 152-1991 y ASA C16.5): subida al 99 % en **308 ms** (norma: 300),
  **overshoot 1,11 %** (norma: 1–1,5 %), integración de la lectura **182 ms**
  (norma: 175 ±5 %). Con el previous estaba en 195 ms y 3,55 %.
- **La GR ha invertido el sentido**: ahora **baja desde 0 VU**, 1 dB de
  reducción = 1 división de VU, como el medidor único del aparato
  [manual UREI 4.6]. Con el previous subía, que era el fallo que se notaba.
- **Zona muerta del rectificador** replicada: cerca de −20 dB de 0 VU la aguja
  cae 1,9 dB de más [manual UREI 4.6].
- **Calibración**: `0 VU` = +4 dBm en modo `+4` y +8 dBm en modo `+8`
  [manual UREI 3.3.1], planitud **0,06 dB** de 35 Hz a 10 kHz.
- **El cero se alinea con el tono de prueba**: una senoidal a **−18 dBFS**
  (nivel tal como lo da la DAW) pone la aguja en `0 VU`. La aguja y el parámetro
  `VU` (dBu) leen +3,01 dB sobre el RMS verdadero; para medir niveles de verdad
  sigue estando el RMS interno. Reversible con `DML_VUREF=-21`.
- Lecturas de la placa: el techo del limiter (ancla física +3,7 dBu, la de las
  curvas Urei de 1972 y 1989) se lee ≈ **+2,7 VU**, y con tu tono de referencia
  el parámetro `VU` marca **+4,0 dBu**.
- El parámetro `GR` (automatizable) sigue siendo **reducción de ganancia real**
  en dB: la inversión es solo de la aguja.

### Mandos de nivel y anclas absolutas

- **INPUT** recorre **+27,5 dB** sobre la posición «24» (unity) hasta el tope:
  5,5 dB por division, derivado de la ganancia interna de 45 dB ±1 y de que la
  salida saca +22 dBm con ≤0,5 % THD [manual UREI, Specifications].
- **OUTPUT** recorre **+18 dB** (3,6 dB por division), de +4 dBm en «24» a
  **+22 dBm** en el tope; el tope corresponde a **0 dBFS** (+22 dBu).
- **Suelo del INPUT**: al mínimo **no enmudece**, corta ~48 dB (experiencia del
  usuario: «baja unos 45 a 50 dB»), como el atenuador pasivo del aparato. El
  OUTPUT sí llega a −∞.
- **Techo del limiter** anclado a la curva Urei: empieza a comprimir desde el
  **0,983 de la perilla de INPUT** (−0,3 VU de lectura) y a partir de ahí el
  techo se mantiene plano.
- Consecuencia audible respecto a 0.1.0: **a igual posición de mandos se
  comprime unos 5 dB menos**, porque el mapa de mandos ahora sigue al aparato.
  Para recuperar un ajuste viejo, sube el INPUT ~1 división.
- Reversible sin recompilar: `DML_INGAIN`, `DML_OUTGAIN`, `DML_INFLOOR`,
  `DML_THR`, `DML_OUTSAT` / `DML_OUTSATN`.

### Botones de ratio: dos o más = `all buttons in`

- Clic normal = **solo ese** ratio (clic en el único pulsado los suelta todos →
  sin limitación). **Ctrl-clic / Alt-clic es aditivo**, y **dos o más botones
  pulsados —sean los que sean— activan el `all buttons in`** marcando los cuatro.
  Desde ahí, pulsar un botón vuelve al modo normal con ese solo.
- Medido: `4+20` y `8+12` dan **exactamente** lo mismo que los cuatro
  (GR 5,65 dB · THD 20,4 % a 100 Hz), y «20 solo» conserva su modo
  (8,80 dB · 2,7 %). La regla vale también si es el host o la automatización
  quien deja dos botones pulsados. `DML_SNAPALL=0` recupera el mapa anterior.

### Pruebas

- Batería sin modelo: **8× `RESULTADO: TODO OK`** (`dsp_test` + sondas de
  respuesta, tiempos, clicks, WAV, **medidor** y **niveles** + mini-host CLAP).
  Añadidos los checks de balística/calibración/zona muerta del medidor, los de
  mandos/anclas/curva Urei y el de combinaciones de ratio.
- **Chirimbolo** (medidor de plugins): `RESULTADO: OK`, con techo a 0 dBFS y
  sin clicks ni DC.
- Smoke del `flush()` con el transporte parado: **PASADO en REAPER 7.84**
  (`test/test-reaper-dml1176.rpp` + `test/smoke_flush.lua`).

## v0.1.0 — 14-dic-2026 (preview)

Primera publicación. Calibración temporal cerrada: ataque 5–816 µs por dial con
dependencia de frecuencia, release 51 ms → 1,10 s con doble constante (×4 tras
señal sostenida, *transition time* 120 ms). Ratios 4 / 8 / 12 / 20 y
`all buttons in`. Pendientes entonces —cerrados en la 0.2.0—: el vúmetro, la
calibración absoluta de niveles y el mapa de mandos.
