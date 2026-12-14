#pragma once
// Transcripcion de los tokens CSS del mockup CONGELADO v47 (mockup/index.html
// :root + estilos) a colores Cairo (r,g,b en 0..1). Cambiar aqui = cambiar el
// frontal; el mockup sigue siendo la fuente visual, esto es su espejo.
// Metodo: docs/GUI-METHOD.md. Verificado token a token contra :root el 18-dic.
// Nota: la serigrafia, el medidor estatico y los tornillos van HORNEADOS en
// la placa (plate.png); estos colores rigen SOLO lo dinamico vectorial.

#define HEX(h)  (((h)>>16&255)/255.0),(((h)>>8&255)/255.0),(((h)&255)/255.0)

// panel
#define C_PANEL      0x141416
#define C_PANEL_EDGE 0x040406
// serigrafia
#define C_SCR        0xd9d7cf
#define C_SCR_DIM    0x8f8d86
// mecanica de mandos
#define C_CAP_HI     0xd8d9de
#define C_CAP_MID    0x9b9da3
#define C_CAP_LO     0x4c4e54
#define C_SKIRT_HI   0x2b2c31
#define C_SKIRT_LO   0x0d0e11
#define C_POINTER    0xf2f0e8
#define C_TICK       0xc9c7bf
#define C_SCREW      0x33343a
#define C_SCREW_SLOT 0x101116
#define C_DOT_RING   0x141416   // aro del circulito ATTACK/RELEASE: NEGRO
                                // como el aparato original (decision 14-dic;
                                // antes 0xe8e6de claro). SOLO el aro: el
                                // interior mantiene el color de la copa.
// roquers
#define C_ROCK_HI    0x5d5e64
#define C_ROCK_FACE  0x34353b
#define C_ROCK_LO    0x14151a
#define C_ROCK_DOWN  0x101114
#define C_ROCK_DOWN2 0x2b2c31   // gradiente del rocker pulsado (55%)
#define C_ROCK_SLOT_HI 0x232428
#define C_ROCK_SLOT_LO 0x07080a
// medidor
#define C_FRAME      0x0b0c0e
#define C_GLASS_HI   0xeabf68
#define C_GLASS_MID  0xdda84e
#define C_GLASS_LO   0xc08c38
#define C_INK        0x5a1f10
#define C_RED        0xb3281c
#define C_NEEDLE     0x1d1208
// banda negra del mecanismo (la cara ambar ocupa FACE_FRAC=56.5% arriba)
#define C_MASK_TOP   0x14100c
#define C_MASK_MID   0x100c09
#define C_MASK_BOT   0x0a0806
#define C_HUB_HI     0x5a4a35   // tornillo protector (89,84) — horneado, por si acaso
#define C_HUB_LO     0x1a120a
// degradado de la cara: elipse 50%/30%: hi 0% -> mid 55% -> lo 100%
// (si la GUI pinta la cara vectorial en vez de la placa: mismos stops)
// LED de proceso
