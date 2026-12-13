#pragma once
// Transcripcion de los tokens CSS del mockup CONGELADO v12 (mockup/index.html
// :root) a colores Cairo (r,g,b en 0..1). Cambiar aqui = cambiar el frontal;
// el mockup sigue siendo la fuente visual, esto es su espejo. Metodo:
// docs/GUI-METHOD.md.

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
// roquers
#define C_ROCK_HI    0x5d5e64
#define C_ROCK_FACE  0x34353b
#define C_ROCK_LO    0x14151a
#define C_ROCK_DOWN  0x101114
// medidor
#define C_FRAME      0x0b0c0e
#define C_GLASS_HI   0xeabf68
#define C_GLASS_MID  0xdda84e
#define C_GLASS_LO   0xc08c38
#define C_INK        0x5a1f10
#define C_RED        0xb3281c
// LED de proceso
#define C_LED_ON     0xff2417
#define C_LED_OFF    0x26272b
