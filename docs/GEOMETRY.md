# GEOMETRY — medidas de las fotos de referencia (13-dic, sesión 1)

Script de medición: `/tmp/measure1176.py`, `/tmp/measure2.py` (PIL+numpy;
reproducibles; mover a `tools/` si siguen usando). Imágenes en `docs/ref/`.

## Foto 1 — UA Classics 1176LN reissue (`…1176-MAIN.jpg`, 1200×1200)

- Panel negro: filas 514–711 × columnas 52–1141 → **1089×197 px, aspecto
  0.181** (5.53:1). Coincide con el reissue oficial **2U**: 483×89 mm
  (0.184). El 1176 original de 1967 era 1U.
- Coordenadas locales (frac x, frac y sobre el panel):
  - Agujeros de rack (óvalos): x 0.015 y 0.982; y 0.07 y 0.93.
  - Tornillos Phillips de placa: izquierda (0.053, 0.27) y (0.053, 0.84);
    derecha (0.952, 0.20) y (0.952, 0.88).
  - **INPUT** (centro copa): (0.134, 0.53); **OUTPUT**: (0.337, 0.53).
    Copa brillante Ø≈45 px (0.23·H); falda calada Ø≈0.50·H; manga de puntos
    Ø≈0.78·H; cifras Ø≈0.95·H. Separación de centros INPUT↔OUTPUT: 0.203·W.
  - Escala INPUT/OUTPUT: cifras 24 arriba, 18/12/6 a la derecha (abajo→
    5 h), ∞ y 0 abajo (∞ izq, 0 dcha), 48/36/30 a la izquierda. Secuencia
    MONÓTONA solo en sentido ANTIHORARIO: 0 (5 h) → 6 → 12 → 18 → 24 (12 h)
    → 30 → 36 → 48 → ∞ (7 h). Barrido ~300°, hueco abajo. Resuelto fase 2:
    la serigrafía manda (los números crecen antihorario); la prosa de los
    manuales UA dice "clockwise" — contradicción documentada en
    docs/RESEARCH.md §2.
  - **ATTACK** centro (0.498, 0.31); **RELEASE** (0.497, 0.755). Copa Ø≈32 px
    (0.16·H). Cifras 1/3/5/7 en 4 esquinas (1 a las 7h30, 3 a las 10h30, 5 a
    las 1h30, 7 a las 4h30) — **suben HORARIO** (opuesto a las grandes);
    trazos cada 45° entre −135° y +135°. «OFF» (0.485, 0.50) pegado bajo
    ATTACK: **el OFF es SOLO del ATTACK** (confirmado fase 2: MANUAL Step 6 y
    zoom foto; RELEASE no tiene OFF, rango 50 ms–1.1 s). Rótulos ATTACK (0.497, 0.10) y RELEASE (0.497, 0.93).
  - **RATIO**: rótulo (0.535, 0.17); cifras 20/12/8/4 a la izquierda de la
    columna de basculantes (x≈0.547; y 0.22/0.39/0.57/0.75); basculantes en
    columna x≈0.585, alto cada uno ≈0.15·H, ancho ≈0.037·W.
  - **MEDIDOR**: marco negro x 0.668–0.890, y 0.13–0.645 (Ø marco 242×103 px;
    2.35:1). Cristal ámbar dentro: x 0.678–0.872, y 0.202–0.586.
    - Escala superior (VU): «VU −20 −10 −7 −5 −3 | 0 | +1 +2 +3 VU» (rojo a
      la derecha).
    - Escala inferior (GR): «0.2 0.4 0.6 0.8 1.00» del centro a la derecha.
    - Rombo UA + «CLASSICS» ENCIMA del marco (x 0.766, y 0.075).
    - «1176LN LIMITING AMPLIFIER» (0.773, 0.695) y «UNIVERSAL AUDIO» grande
      (0.773, 0.80).
  - **METER** (conmutador): rótulo (0.915, 0.14); basculante vertical
    x≈0.927, y 0.20–0.78; cifras GR/+8/+4/OFF a la derecha (x≈0.958;
    y 0.20/0.40/0.60/0.77).

## Foto 2 — galería UAD (`1176_classic_limiter_collection_gallery_1.png`, 1248×980)

- Tres unidades; la INFERIOR (1176LN negro) rows 580–775 × cols 96–1151 →
  1055×195, **aspecto 0.185 = idéntico al hardware**. UA NO comprime el
  frontal en su plugin: mantiene 5.4:1.

## Consecuencia para la maqueta (DECISION FINAL, 16-dic)

- Ronda de feedback del usuario: primero se pidió 1U (1100x108) y luego se
  corrigio: **el aparato es 2U**. Panel de diseño definitivo
  **1080x200 = 5.4:1 exacto** (ventana 1:1 1080x200; placa 2x = 2160x400).
- Retoques de esa ronda congelados en la maqueta v12: knobs grandes con
  raya blanca SOLO en la falda negra; knobs pequenos con circulito en la
  copa; RATIO separado de ATTACK/RELEASE; serigrafia **DML-AUDIO** +
  **CLASSIC** (sin logo UA); tornillos NEGROS sobre las orejetas; orejetas
  con perforaciones HORIZONTALES; VUmetro de escala UNICA limpia
  (cifras -20/-10/0/+3, resto marcas, banda roja +1..+3, aguja corta que
  no tapa cifras; el GR se lee como desvio con reposo a la izquierda).
