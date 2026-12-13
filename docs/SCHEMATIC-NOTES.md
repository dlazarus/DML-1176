# SCHEMATIC-NOTES — lectura de esquemas (pendiente, fase 4/5)

Estado: ESQUELETO. La lectura a fondo se hace al empezar el DSP (paso 11 del
plan), con los esquemas ya descargados en `docs/ref/`:

- `gyraf_1176sch_F.gif` — UREI rev F completa (3440×1592). Base de los clones
  DIY (Gyraf/Mnats). La etapa GR no cambió apenas entre revisions [MASON §2].
- `1176lnr_axtsystems_sch.pdf` — 1 página, AXT 1176LN-reissue.
- Referencias en línea (por bajar si hacen falta): axtsystems
  proj_1176_calibration.php / proj_1176_ratios.php / proj_1176_fetmatching.php.

Qué hay que sacar del esquema (con número de componente + valor en la nota):

1. **Atenuador de entrada** (potenciómetro INPUT) y su rango de atenuación
   real → mapa índice 0…10 → dB para el modelo.
2. **T-pad / red del FET**: topología exacta de la etapa GR (serie/shunt con
   FET a masa), y cómo la CV entra (nodo de error/sumador).
3. **Detector**: acoplamiento desde la salida (feedback), rectificador, y las
   **constantes RC de attack y release** (qué condensadores conmuta cada
   potenciómetro; de ahí el mapa posición→µs/ms).
4. **Dependencia del ataque con la frecuencia**: buscar el acoplo del detector
   (RC de entrada del rectificador) que hace que el ataque real varíe con el
   contenido espectral — es la explicación del lore "attack varies with
   frequency". Confirmar o refutar aquí.
5. **All-buttons**: qué hace eléctricamente pulsar los 4 (paralelo de
   resistencias del lazo de ratio) — de ahí salen el ratio 12–20 híbrido, el
   lag de transitorios y la subida de THD.
6. **Medidor**: segundo FET + driver, y balística (C de la aguja); para la
   simulación VU/GR (60 ms VU estándar; GR 0–100 ↔ dB por confirmar).
7. Q-Bias trim: punto de operación del FET [MASON §9: ajuste con 0 dBu 1 kHz
   hasta 0 VU] — en el plugin es una constante interna.

Ruta de trabajo: ampliar el GIF por cuartos, anotar a mano los subcircuitos,
y transcribir a esta nota. NO portar valores al DSP sin anotarlo aquí con
referencia a la zona del esquema.
