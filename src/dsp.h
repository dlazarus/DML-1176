#pragma once
// ---------------------------------------------------------------------------
// DML-1176 — modelo DSP v1 (paso 11). Topologia y cifras de docs/RESEARCH.md:
//
//  * COMPRESOR FEEDBACK: el detector se toma DESPUES del elemento de ganancia
//    [ARP §2.1; MASON §3 "sensed after the gain reduction"]. Por eso la GR
//    objetivo se calcula sobre la ENVOLVENTE DE LA SALIDA (pre-makeup).
//  * En regimen permanente, g = k*(out_dB - thr) con detector sobre la salida
//    da pendiente 1/(1+k): con k = eff-1 y eff las ratios MEDIDAS de
//    [MASON §9] (4->5.1, 8->8.2, 12->11.5, 20->20.5) el lazo reproduce la
//    curva del manual UREI 1989 [RESEARCH §6] sin rodilla artificial: la
//    suavidad sale del propio lazo + el softplus de la comparadora.
//  * El umbral SUBE con el ratio [MANUAL (5)].
//  * ATTACK 20..800 us, lo mas rapido a tope horario (v=7) [MANUAL]. El OFF
//    historico (v<1 = sin compresion [MANUAL Step 8]) SE RETIRO 14-dic por
//    decision del usuario: 1..7; el "sin compresion" es sacar los 4 botones
//    (mask 0). Dependencia del ataque con la frecuencia:
//    lore sin cita dura [RESEARCH §5]; se modela con factor (f/F0)^-G sobre
//    la frecuencia estimada por cruces por cero, y se calibrara en el probe
//    probe_times (paso 14). Hooks DML_ATTF / DML_ATTF0.
//  * RELEASE 50 ms..1.1 s, sin OFF, lo mas rapido a tope horario [MANUAL (4);
//    FOTO]. Program-dependent en dos constantes: rapida tras transitorios,
//    lenta tras senal sostenida de alto nivel, con un "transition time" para
//    activar la lenta [PLUGIN "About Program-Dependent Release"].
//  * INPUT manda umbral+y excitacion a la vez; dial 5 ("24", 12 h) ~ unity
//    [MANUAL (1), Step 5]. OUTPUT solo make-up, no afecta a la compresion
//    [PLUGIN "Output"] -> el detector es PRE-makeup.
//  * All-buttons: ratio real entre 12:1 y 20:1 [PLUGIN "All Button Mode"];
//    v2 usa 16.5 + BIAS propios: ratio plateau 16.5, ataque x2.5 ("lag en el
//    ataque de los transitorios iniciales"), THD x3 ("la distorsion sube
//    radicalmente") y lectura GR +8 dB ("el medidor enloquece, a menudo
//    descansando en maximo") [PLUGIN "All Button Mode"; ARP §2.2].
//    Hooks DML_ALLINATK / DML_ALLINTHD / DML_ALLINTHR / DML_ALLINMTR.
//
// Paso 13 — transformador de entrada y balistica del medidor:
//  * TRAFO DE ENTRADA (primera etapa tras el pote INPUT [MASON §3]): el flujo
//    del nucleo es phi ∝ V/(2*pi*f) => a igual amplitud SATURA MAS al bajar la
//    frecuencia. Modelo: saturacion suave y = x/sqrt(1+(x*d/xs)^2) con drive
//    d ∝ (f0/f)^SATF (DML_SATF=0.5). Calibrada a ~0,5% THD a -10,5 dBFS y
//    1 kHz = spec "0,5% THD limitando" [MANUAL Specifications]; con INPUT
//    subido y con graves la THD crece ("INPUT sube la distorsion" [PLUGIN
//    "Input" Note]; 1,58% THD medida en settings agresivos [AES142 §1]). El
//    "grit" [ARP §2.2] emerge: el lazo atenúa intra-ciclo en graves + el trafo
//    ya distorsiona — dsp_test lo verifica a 60 Hz. HPF DML_HP ~25 Hz
//    (respuesta del trafo; spec 20 Hz-20 kHz ±1 dB [MANUAL]). OUTPUT (make-up)
//    satura suave el final: "Output subido tambien aumenta distorsion".
//  * BALISTICA (unica, VU y GR — docs/VU-BALLISTICS.md): el aparato lleva
//    "a standard VU meter" [MANUAL (6)], o sea UN solo galvanometro para los
//    dos modos. Norma IEC 60268-17 / IEEE 152 / ASA C16.5 [SVI-QA][FIDLER]:
//    99% en 300 ms +/-10%, MISMO tiempo en bajada, sobretiro 1.0-1.5%
//    (0.08-0.13 dB) y resonancia del movimiento 2.1 Hz +/-10%. Modelo:
//    resonador de 2º orden (f0 DML_VUF0=2.1 Hz, zeta DML_VUZ=0.82) -> medido
//    T99 305 ms, OS 1.3%, "integration time" ~175 ms (la tabla ITU-J15 da
//    ~165 ms al VU: validacion cruzada). Pre-smooth DML_VUPRE (0 = off).
//  * RECTIFICADOR con ZONA MUERTA: el VU real es media-respondedor, pero a
//    los rectificadores de oxido de cobre solo les cuenta la parte de la
//    senal por encima de ~0.4 V, siendo 1.736 V el pico de 0 VU [WIKI-VU].
//    Rodilla suave (soft-max) DML_VUTH/DML_VUTHK, en dB bajo el pico de 0 VU;
//    default -40/-40 -> ~1.9 dB de caida en -20 VU y clava hacia -35 dB (la
//    escala impresa acaba en -20; ver el bloque de calibracion del medidor).
//    Calibracion: normalizar contra el PICO de 0 VU (DML_VUREF=-18 dBFS RMS,
//    decision usuario 15-dic) ya incluye el factor de forma 2/pi (+0.92 dB) y
//    el sqrt2; DML_VUFORM es solo un trim fino. Ojo: el medidor lee BAJO en
//    niveles bajos a proposito (no es un bug, y NO
//    sirve para medir niveles: para eso esta Dsp::rmsDb(), que es RMS real).
//  * GR: la aguja es lineal en dB de GR (el trim de tracking calibra 1 dB GR
//    = 1 division VU [UREI 5.3.3][AXT][MASON]) y CAE desde 0 VU: "Zero gain
//    reduction is indicated by a quiescent current... the current in the VU
//    meter is reduced... the needle deflects downscale" [UREI 4.6]. Mismo
//    resonador que el VU (misma balistica arriba/abajo); grDb() sigue dando
//    la CV cruda para los probes y grMeterDb() la aguja (GR dB positivos).
// Todos los numeros calibrables tienen hook DML_* (getenv en init) para
// calibrar sin recompilar (patron 206xqp).
// ---------------------------------------------------------------------------
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "params.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace dml {

static inline double db2lin(double db) { return std::pow(10.0, db / 20.0); }
static inline double lin2db(double v) { return 20.0 * std::log10(v > 1e-9 ? v : 1e-9); }

// Paso 20 (post-v0.2.0): tau por dial CONTINUA, por interpolacion LOGARITMICA
// entre las 7 anclas calibradas de la tabla (orden dial 1..7). Fallo detection
// con DML-Chirimbolo: la GUI movia ATTACK/RELEASE continuo pero el DSP
// redondeaba a entero ((int)(p+0.5)) e indexaba la tabla de 7 puntos sin
// interpolar -> respuesta escalonada en 7 saltos. El aparato real es un
// potenciómetro continuo (las cifras 1..7 son solo la escala impresa).
// En dial entero devuelve EXACTAMENTE el ancla (probe_times y dsp_test 8b/9b
// no se mueven); entre anclas tau varia exponencialmente (dial 3.5 = media
// geometrica de 3 y 4). NaN cae a tab[0] (comportamiento direccion seguro).
static inline double dialTauLog(double v, const double *tab) {
  if (!(v > 1.0)) return tab[0];
  if (v >= 7.0)   return tab[6];
  int i = (int)v;                        // segmento [i, i+1], i = 1..6
  double f = v - (double)i;              // 0..1 dentro del segmento
  return std::exp((1.0 - f) * std::log(tab[i - 1]) + f * std::log(tab[i]));
}

// Taper "audio" (LOGARITMICO) de los potenciotmetros originales del 1176.
// Fuentes (14-dic, web):
//  * [2-1176 Manual, media.uaudio.com/assetlibrary/2] "the 1176 input section
//    is comprised of an adjustable PASSIVE ATTENUATOR followed by a
//    transformer" -> al minimo, atenuacion total (silencio).
//  * [STUDIOELECTRONICS PEC] pot de repuesto del 1176LN: "10K AUDIO TAPER"
//    -> el taper del componente es logaritmico de fabrica.
// Mapeo dial 0..10: 5 = unity (12 h, "24" [MANUAL Step5]); medio SUPERIOR
// igual que antes (lineal en dB, slope perDialUp por dial: la ganancia
// maxima calibrada NO cambia); medio INFERIOR ley de potencia
// lin = (v/5)^K, o sea dB = K*20*log10(v/5): la pendiente se concentra en un
// recorrido corto (K=3: dial 4=-5,8 dB, dial 2=-19 dB, dial 1=-42 dB).
//
// SUELO del INPUT (decision usuario 15-dic, REVIERTE el "-inf" asumido el
// 14-dic): el aparato al minimo NO silencia. El [2-1176 Manual] dice que la
// seccion de entrada es "an adjustable PASSIVE ATTENUATOR followed by a
// transformer"; un atenuador PASIVO (entrada "bridged T-control 600 Ω"
// [MANUAL Specifications]) no llega a corte abierto: al minimo el cursor queda
// contra el final de pista del pot (10K AUDIO TAPER [STUDIOELECTRONICS PEC]),
// cortocircuitado por la resistencia de pista y por las relaciones de los
// resistores del puente, y el trafo de entrada sigue excitado. La atenuacion
// queda ACOTADA: floorDb. DATO DE EXPERIENCIA DEL USUARIO (15-dic): al minimo
// el aparato baja "unos 45 a 50 dB" -> default -48 dB (DML_INFLOOR), que es
// ademas coherente con el circuito: 27,5 dB de atenuacion en "24" (derivacion
// de abajo) + ~20 dB mas del tramo bajo del pot 10K audio taper ~= 48 dB. Queda
// senal del orden del ruido de una toma real, NO cero (el propio plugin UAD
// documenta que en los extremos "pasa señal"). OUTPUT conserva el -inf: el
// usuario pidio cambiar SOLO el INPUT, y el pote de salida si deriva a masa.
// Efecto lateral bueno: sin singularidad en v=0 no hay salto de -inf al mover
// el dial del todo abajo (ver probe_clicks).
static inline double audioTaperDb(double v, double perDialUp, double K,
                                 double floorDb = -1000.0) {
  if (v <= 0.0) return floorDb;                    // minimo: suelo (o -inf)
  if (v >= 5.0) return (v - 5.0) * perDialUp;
  double db = K * 20.0 * std::log10(v / 5.0);
  return db < floorDb ? floorDb : db;              // suelo plano muy abajo
}

// softplus con ancho de rodilla W: ~0 y pendiente 0 bajo el umbral, ~x muy
// por encima; la transicion es la "rodilla progresiva y muy suave" de la
// Fig.1 de Urei 1989 (RESEARCH §6).
static inline double softplus(double x, double W) {
  double t = x / W;
  if (t > 20.0) return x;
  if (t < -20.0) return 0.0;
  return W * std::log1p(std::exp(t));
}

static inline double calEnv(const char *name, double def, double lo, double hi) {
  const char *v = std::getenv(name);
  if (!v || !*v) return def;
  double x = std::strtod(v, nullptr);
  return x < lo ? lo : (x > hi ? hi : x);
}

// ---- ratio efectivo segun los 4 basculantes -------------------------------
// eff medidos [MASON §9]: 4->5.1 8->8.2 12->11.5 20->20.5. Si hay varios
// basculantes (sin ser los 4) v1 usa el de MAYOR ratio: hipotesis — los
// botones en paralelo anaden trayectorias de realimentacion (suben el ratio);
// se confirmara con probe_response (paso 14). Hook DML_MULTIR=0 deja solo el
// max; =1 suma +1 eff por boton extra.
static inline double effRatio(int mask, double multir) {
  if (mask == 0) return 0.0;              // sin botones: sin limitacion
  if (mask == 60) return calEnv("DML_ALLIN_EFF", 16.5, 4.0, 40.0);
  double eff = 0.0; int n = 0;
  if (mask & 4)  { eff = 5.1;  ++n; }
  if (mask & 8)  { eff = 8.2;  ++n; }
  if (mask & 16) { eff = 11.5; ++n; }
  if (mask & 32) { eff = 20.5; ++n; }
  if (n > 1 && multir > 0.0) eff += multir * (n - 1);
  return eff;
}

class Dsp {
public:
  void init(double fs) {
    fs_ = fs;
    // --- hooks de calibracion (getenv una vez; ver RESEARCH §6 y §5) ------
    // Recorrido de los mandos de nivel SOBRE la posicion "24" (dial 5 = unity
    // [MANUAL Step 5]). DERIVACION (docs/PLAN.md, "Niveles finos"):
    //  * 0 VU = +4 dBm en modo +4 [MANUAL (7)] = DML_VUREF = -18 dBFS, o sea
    //    0 dBu = -22 dBFS.
    //  * El aparato saca +22 dBm con <=0,5% THD [MANUAL Specifications]: 18 dB
    //    por encima de su 0 VU. Eso es lo que tiene que dar OUTPUT desde "24"
    //    hasta el tope (dial 10 = "infinito" de la serigrafia): 18/5 = 3,6 dB
    //    por dial.
    //  * Ganancia interna 45 dB +/-1 [MANUAL Specifications]. Si en "24" la
    //    ganancia global es unity y el pote de salida atenua ~17,5 dB, el de
    //    entrada atenua 45-17,5 = 27,5 dB; en "infinito" no atenua nada, luego
    //    INPUT llega a +27,5 dB de DRIVE: 27,5/5 = 5,5 dB por dial.
    //  * CONTRASTE INDEPENDIENTE: las curvas de transferencia del manual Urei
    //    (docs/ref, eds. 1972 y 1989, ejes absolutos dBu in/out) tienen
    //    pendiente unitaria con +26 dB de ganancia y techo en +3,7 dBu = -0,3
    //    VU. 26 ~ 27,5 - 1,5: cuadra con lo de arriba a ~1 dB.
    inDbPerDial_  = calEnv("DML_INGAIN",  5.5, 0.0, 8.0);   // dB de DRIVE por dial
    outDbPerDial_ = calEnv("DML_OUTGAIN", 3.6, 0.0, 8.0);   // dB de salida por dial
    inK_          = calEnv("DML_INK",     3.0, 1.0, 12.0);  // exponente del taper
    inFloor_      = calEnv("DML_INFLOOR", -48.0, -96.0, -6.0); // suelo del INPUT (dB)
    outK_         = calEnv("DML_OUTK",    3.0, 1.0, 12.0);  // logario (mitad baja)
    // Umbral del lazo, en el DOMINIO DEL DETECTOR: envolvente (pico) de la
    // señal DESPUES de la GR y ANTES del pote de OUTPUT (o sea: con OUTPUT en
    // "24" es la amplitud de la propia salida). IMPORTANTE: el detector es de
    // PICOS (attack 20..800 us [MANUAL Specs]) mientras el medidor y las curvas
    // del manual Urei estan en RMS: para una senoidal hay 3,01 dB de por medio.
    // ANCLA ABSOLTA: las curvas de transferencia Urei (docs/ref, eds. 1972 y
    // 1989, ejes en dBu) ponen el TECHO de 12:1/20:1 en +3,7 dBu = 0,3 dB bajo
    // el 0 VU (+4 dBu = -18 dBFS RMS) y el doblante en +2,5 dBu = -1,5 VU.
    // 0 VU en amplitud = -15,0 dBFS; el lazo real (softplus W~3,4..4,6 dB y k
    // finita) se asienta ~1,5 dB por debajo de la prediccion algebraica, asi
    // que thr = -14 dBFS deja el TECHO MEDIDO en ~-0,3 VU y el doblante (GR 3
    // dB) en ~-2 VU -> curva Urei reproducida a ~1 dB (verificado con
    // probe_levels, 15-dic). Con el valor anterior (-20 dBFS) el techo caia en
    // -5,5 VU: 5 dB mas abajo que el aparato.
    // OJO: DML_THR es el unico sitio que fija el punto ABSOLUTO de trabajo del
    // lazo; todo lo demas (ratios, tiempos, pendientes) es relativo y no se
    // toca. Si se vuelve atras (DML_THR=-20) el sonido queda como el de la
    // bateria aprobada del 14-dic, pero el medidor lee 5 dB mas abajo.
    thr0_         = calEnv("DML_THR",   -14.0, -60.0, 0.0); // umbral @ratio4 (dBFS)
    thrPerOct_    = calEnv("DML_THROCT",  0.75, 0.0, 12.0); // umbral sube con ratio.
    // OJO (probe_response 18-dic): con 3 dB/oct la GR de r20 quedaba por
    // DEBAJO de r4 al mismo nivel, al reves que la Fig.1 de UREI 1989 (a
    // input -10: GR r4 ~11.6 dB, r20 ~12.3 dB [RESEARCH §6]). En el lazo
    // realimentado GR_deep = k/(1+k)*(X-thr): la diferencia entre ratios es
    // ~19% (0.8->0.95), asi que un umbral que sube 3 dB/oct INVIERTE el
    // orden. 0.75 dB/oct mantiene la direccional del MANUAL ("higher ratios
    // raise the threshold") sin invertir la GR. Calibrar en paso 14/15.
    kneeW_        = calEnv("DML_KNEE",    3.0,  0.5, 30.0); // ancho rodilla (dB) base
    atfExp_       = calEnv("DML_ATTF",    0.5,  0.0, 2.0);  // ataque ~ (f/F0)^-G
    atfF0_        = calEnv("DML_ATTF0",   1000.0, 100.0, 8000.0);
    relSlowX_     = calEnv("DML_RELSLOW", 4.0,  1.0, 16.0); // lenta = tauR x X
    relTransMs_   = calEnv("DML_RELTRANS", 120.0, 10.0, 2000.0); // transition time
    multirX_      = calEnv("DML_MULTIR",  0.0,  0.0, 4.0);
    atkMinUs_     = calEnv("DML_ATKMIN",  20.0, 5.0, 200.0);
    atkMaxUs_     = calEnv("DML_ATKMAX",  800.0, 200.0, 5000.0);
    // 15-dic (2): tau del DETECTOR por dial (orden 1..7): TABLA calibrada.
    // dial 1 = 3016 us para que el tau63 MEDIDO honesto (63.2%, tono DESDE EL
    // PICO a 100 Hz con ATTF=0, sonda calib.cpp) = spec 800 us [MANUAL]: la
    // division del lazo (~3.7 aqui) exige tauA mayor. Dials 2..7 = mapeo log
    // spec INTACTO: calibrarlos todos al spec honesto enlentecia el ataque
    // medio 2-4x, cambiaba el caracter aprobado a oreja (77806c2) y movia el
    // anclaje UREI de probe_response. Y el dial 7 honesto queda ~5 us (mas
    // rapido que spec): forzar 20 us exige enlentecer el detector ~175 us y
    // degrada la captura de transitorios (la queja del usuario 15-dic) -> se
    // deja libre, como el aparato: superrapido.
    // Hook DML_ATKTAB="t1,..,t7" (us); sin ella: si se mueven DML_ATKMIN/MAX
    // se regenera el fallback log; si no, se mantiene la tabla de defaults.
    {
      const char *tab = getenv("DML_ATKTAB");
      if (tab) {
        char *end = nullptr;
        for (int i = 0; i < 7; ++i) {
          double v = strtod(tab, &end);
          if (end == tab) break;
          if (v >= 5.0 && v <= 5000.0) atkTabUs_[i] = v;
          tab = (end && *end == ',') ? end + 1 : end;
        }
      } else if (getenv("DML_ATKMIN") || getenv("DML_ATKMAX")) {
        for (int i = 0; i < 7; ++i) {
          double fr = ((double)i) / 6.0;                  // dial 1=lento..7=rapido
          atkTabUs_[i] = atkMaxUs_ * std::pow(atkMinUs_ / atkMaxUs_, fr);
        }
      }
    }
    relMinMs_     = calEnv("DML_RELMIN",  50.0, 10.0, 200.0);
    relMaxMs_     = calEnv("DML_RELMAX",  1100.0, 500.0, 4000.0);
    // 16-dic: tabla tauR por dial (orden 1..7), ver proceso(). Hook
    // DML_RELTAB="t1,..,t7" (ms); sin ella: fallback log si se mueven
    // DML_RELMIN/MAX; si no, defaults calibrados.
    {
      const char *tab = getenv("DML_RELTAB");
      if (tab) {
        char *end = nullptr;
        for (int i = 0; i < 7; ++i) {
          double v = strtod(tab, &end);
          if (end == tab) break;
          if (v >= 5.0 && v <= 8000.0) relTabMs_[i] = v;
          tab = (end && *end == ',') ? end + 1 : end;
        }
      } else if (getenv("DML_RELMIN") || getenv("DML_RELMAX")) {
        for (int i = 0; i < 7; ++i) {
          double g = ((double)i) / 6.0;                   // dial 1=lento..7=rapido
          relTabMs_[i] = relMaxMs_ * std::pow(relMinMs_ / relMaxMs_, g);
        }
      }
    }
    // --- paso 13: trafo/THD y medidores ------------------------------------
    thdX_         = calEnv("DML_THD",       1.0,  0.0, 8.0);   // escala general THD
    satXs_        = calEnv("DML_SATXS",     3.0,  0.1, 60.0);  // trafo (xs=3 -> ~0.5% THD @-10.5dBFS/1k)
    satFExp_      = calEnv("DML_SATF",      0.5,  0.0, 2.0);   // drive ~ (f0/f)^exp (flujo ∝ 1/f)
    // Etapa de salida: techo FISICO anclado a la spec. El aparato da +22 dBm
    // con <=0,5% THD [MANUAL Specifications] y con la convencion del usuario
    // (0 VU = +4 dBu = -18 dBFS) +22 dBu = 0 dBFS: la salida del plugin NO debe
    // pasar de ahi. Rodilla DURA (N=8) para llegar casi lineal desde abajo (no
    // toca el ~0,5% THD del trafo ya calibrado) y recortar suave cerca del
    // techo. Antes: xs=6 con n=2 => techo en +35 dBFS (no correspondia a
    // ninguna spec y se comia el headroom del host).
    outSatXs_     = calEnv("DML_OUTSAT",    1.05, 0.2, 60.0);  // techo ~0 dBFS = +22 dBu
    outSatN_      = calEnv("DML_OUTSATN",   8.0,  2.0, 24.0);  // pendiente de la rodilla
    hpHz_         = calEnv("DML_HP",       25.0,  0.0, 200.0); // HPF del trafo (20 Hz ±1 dB [MANUAL])
    allinAtkX_    = calEnv("DML_ALLINATK",  2.5,  1.0, 8.0);   // lag de transitorios all-in
    allinThdX_    = calEnv("DML_ALLINTHD",  3.0,  1.0, 20.0);  // "distorsion radical" all-in
    allinThr_     = calEnv("DML_ALLINTHR",  0.0, -12.0, 12.0); // bias de umbral all-in (tuneable)
    // Paso 21 (15-dic, CORREGIDO con videos del usuario + fuentes): el all-in
    // desvia la aguja a la DERECHA (voltaje extra al galvanometro): en reposo
    // se CLAVA a la derecha y con audio lee varios dB mas a la derecha
    // ("the gain reduction meter will swing wildly and often rest at maximum"
    // [ACCESS]; UAD: GR + multi-botones = "behave strangely... normal"; ver
    // RESEARCH 5-ter). OJO con la direccion: en GR, corriente maxima = 0 GR =
    // aguja en 0 VU (derecha) [UREI 4.6]; "maximum" = maximo DESVIO = derecha,
    // NO "maximo de GR" abajo. El +8 de v0.2.0 y el 20 de hoy (mismo dia)
    // estaban AL REVES (desviaban a la izquierda). DML_ALLINMTR = dB de
    // desplazamiento a la derecha (se RESTA a la GR leida).
    allinMeter_   = calEnv("DML_ALLINMTR",  8.0,  0.0, 24.0);  // desvio a la derecha (dB)
    // Medidor: balistica de norma + rectificador con zona muerta
    // (docs/VU-BALLISTICS.md; probes: test/probe_meter.cpp)
    vuPreMs_      = calEnv("DML_VUPRE",     0.0,  0.0, 300.0); // pre-smooth (0 = solo aguja)
    vuF0Hz_       = calEnv("DML_VUF0",      2.1,  0.5, 20.0);  // resonancia del movimiento (norma 2.1 Hz)
    vuZeta_       = calEnv("DML_VUZ",    0.82,  0.30,  1.5);   // amortiguamiento (OS 1.11%) [SVI-QA]
    // Nivel del TONO DE PRUEBA que lee 0 VU en modo +4, en dBFS de AMPLITUD
    // (pico), o sea tal y como lo da el generador de tono de la DAW y como lo
    // lee un medidor de pico. CONVENCION DEL PROYECTO (decision usuario 16-dic,
    // revierte la RMS estricta del 15-dic): para una senoidal de prueba se toma
    // el MISMO numero como pico que como RMS, de forma que un tono "a -18 dBFS"
    // clava la aguja en 0 VU. Consecuencia asumida: sobre material real la aguja
    // lee ~3,01 dB por ENCIMA del RMS verdadero (un instrumento de RMS puro, y
    // el del aparato, leeria 3 dB mas abajo con el mismo tono).
    vuRefDbfs_    = calEnv("DML_VUREF", -18.0, -60.0,   0.0);  // tono que lee 0 VU (dBFS pico)
    // Zona muerta del rectificador, en dB BAJO el pico que corresponde a 0 VU.
    // Los documentos dan el rodillon del oxido de cobre en ~0.2 V y "cuenta lo
    // que esta por encima de ~0.4 V" [WIKI-VU], es decir -19..-13 dB; aplicado
    // como rodilla DURA clava la aguja por debajo de -15 VU, incompatible con
    // la propia escala impresa (-20..+3) y con leer -20 VU con 20 dB de GR
    // [UREI 5.3.3]. En el 1176 el medidor lo mueve un AMPLIFICADOR (IC1), asi
    // que el rodillon queda donde el diseno lo pone: default rodilla SUAVE
    // (-40/-40) -> caida ~1.9 dB en -20 VU, ~3.7 en -25, clava hacia -35.
    // DML_VUTH=-34 DML_VUTHK=-40 = version dura (caida ~3.5 dB en -20 VU).
    vuThDb_       = calEnv("DML_VUTH",  -40.0, -80.0,   0.0);
    vuThkDb_      = calEnv("DML_VUTHK", -40.0, -80.0,   0.0);
    vuFormDb_     = calEnv("DML_VUFORM",   0.0,  -3.0,   3.0);  // trim fino de calibracion (ver abajo)
    cvslew_       = calEnv("DML_CVSLEW",    0.6,  0.01, 200.0); // slew del bus CV (dB/muestra)
    dSusOn_       = db2lin(calEnv("DML_SUSIN", -14.0, -50.0, 0.0)); // entrada "alta" p/ release lenta
    kDr_          = 1.0 - std::exp(-1.0 / (calEnv("DML_SUSDR", 20.0, 2.0, 500.0) * 1e-3 * fs));
    // constantes derivadas
    const double dtC = 1.0 / fs;
    hpA_    = hpHz_ > 0 ? 1.0 / (1.0 + 2.0 * M_PI * hpHz_ * dtC) : 1.0;
    kVuPre_ = vuPreMs_ > 0 ? 1.0 - std::exp(-1.0 / (vuPreMs_ * 1e-3 * fs)) : 0.0;
    vuW_    = 2.0 * M_PI * vuF0Hz_;
    vuDamp_ = 2.0 * vuZeta_ * vuW_;                       // termino de amortiguamiento
    kRms_   = 1.0 - std::exp(-1.0 / (100.0 * 1e-3 * fs)); // RMS diagnostico (tau 100 ms)
    // Unidades normalizadas del medidor: 1.0 = la senoidal que lee 0 VU.
    // Sin el sqrt2 de antes: DML_VUREF es ya la AMPLITUD del tono de prueba
    // (convencion pico == RMS del usuario, 16-dic). Con sqrt2 el 0 caia 3 dB
    // mas arriba (en RMS -18 = pico -15), que es lo que se cambió.
    vuRefPk_ = db2lin(vuRefDbfs_);                        // amplitud del tono de 0 VU
    vuTh_    = db2lin(vuThDb_);                           // umbral, en esas unidades
    vuThk_   = db2lin(vuThkDb_);                          // rodilla, en esas unidades
    // Ganancia de calibracion: deja 0 VU EXACTO con una senoidal de 1 kHz a la
    // referencia. Normalizar contra el PICO de 0 VU ya se lleva el factor de
    // forma del VU (media|RMS de senoidal = 2/pi = -0.92 dB [SVI-QA]), asi que
    // DML_VUFORM queda solo como trim fino (default 0 dB).
    // (Sin esto leiamos 0.92 dB alto: el factor de forma estaba doblemente.)
    vuGain_  = db2lin(vuFormDb_) / rectMeanSine(vuTh_, vuThk_);
    reset();
  }

  void reset() {
    dL_ = dR_ = 0.0; gL_ = gR_ = 0.0;
    fEst_ = atfF0_; lastSignPos_ = false; crossTauSet_ = false;
    timeSinceCross_ = 0.0;
    aboveMs_ = 0.0; dDrive_ = 0.0;
    ginSm_ = 0.0; goutSm_ = 0.0;
    vuSm_ = 0.0; vuPos_ = 0.0; vuVel_ = 0.0; grPos_ = 0.0; grVel_ = 0.0; gmax_ = 0.0;
    rmsSm_ = 0.0;
    guardSmp_ = 0; haveP_ = false;
    hpY1L_ = hpX1L_ = hpY1R_ = hpX1R_ = 0.0;
  }

  // saturadora suave: ganancia ~1 para |x| << xs; THD ~ (A*d/xs)^2 / 2 para
  // senoidal (por eso xs=3 y A=0.3 dan ~0.5% [MANUAL Specifications]).
  // n=2 es la forma de siempre; n>1 hace la RODILLA MAS DURA: el techo es el
  // mismo (xs/drive) pero se llega a el casi lineal, que es el comportamiento
  // de una etapa de linea real (0,5% THD hasta +22 dBm [MANUAL Specifications]).
  static inline double softSat(double x, double drive, double xs, double n = 2.0) {
    if (xs <= 0.0 || drive <= 0.0) return x;
    double q = x * drive / xs;
    if (n <= 2.0) return x / std::sqrt(1.0 + q * q);
    double a = std::fabs(q);
    if (a < 1e-6) return x;
    return x / std::pow(1.0 + std::pow(a, n), 1.0 / n);
  }

  // procesa un bloque. p = params P_N del plugin (dials).
  void process(const double *const *in, double *const *out,
               unsigned n, int nch, const double *p) {
    // guardia anti-click: cualquier param que cambie abre una ventana de
    // 2 ms donde el slew limita tambien la SUBIDA de la CV (ver abajo)
    {
      bool pchg = !haveP_;
      for (int i = 0; i < P_N; ++i) {
        if (dml_is_read(i)) continue;   // P_GR/P_VU bailan cada bloque: NO
                                        // abren guardia (son lecturas, no
                                        // controles; ver params.h)
        if (p[i] != lastP_[i]) { pchg = true; lastP_[i] = p[i]; }
      }
      if (!haveP_) { for (int i = 0; i < P_N; ++i) lastP_[i] = p[i]; haveP_ = true; }
      if (pchg) guardSmp_ = (int)(2.0e-3 * fs_);
    }
    // 16-dic (decision usuario): 2+ botones de ratio = ALL IN. dml_ratio_snap
    // convierte cualquier combinacion en la mascara de los 4, asi que el modelo
    // del all-buttons (eff 16,5, lag, THD x3, aguja sesgada, bias de umbral) es
    // el unico que existe para multi-boton, venga el estado de la GUI o de la
    // automatizacion del host. DML_SNAPALL=0 revive la hipotesis max-ratio.
    const int mask = dml_ratio_snap(dml_ratio_mask(p));
    const double eff = effRatio(mask, multirX_);
    // umbral: sube con el ratio [MANUAL (5)]: thr0 + THROCT*log2(eff/eff4)
    double thr = thr0_;
    if (eff > 0.0) thr += thrPerOct_ * std::log2(eff / 5.1);
    // all-buttons: "cambian los bias de todo el circuito" [PLUGIN]. El lag de
    // transitorios es MULTIPLICATIVO (verificado en dsp_test), no solo el
    // plateau de ratio 16.5 [ARP §2.2]. Con la regla de 16-dic, 2+ botones
    // llegan aqui como mask == 60.
    const bool allin = (mask == 60);
    thr += allin ? allinThr_ : 0.0;
    // ganancia por dial: 5 = "24" = 12 h = unity [MANUAL Step 5]; taper log
    // (pot "AUDIO TAPER" [STUDIOELECTRONICS]; atenuador pasivo [2-1176
    // Manual]): dial 0 = SILENCIO (-inf), mitad superior como siempre
    const double ginTgt  = audioTaperDb(p[P_INPUT],  inDbPerDial_,  inK_,  inFloor_);
    const double goutTgt = audioTaperDb(p[P_OUTPUT], outDbPerDial_, outK_);

    // --- tiempos por muestra (dependen solo del dial y de fs) --------------
    // Paso 20 (post-v0.2.0): dial CONTINUO 1..7 incluidas las posiciones
    // fraccionarias (antes: (int)(p+0.5) -> escalones de 7 en la respuesta;
    // ver dialTauLog arriba y el commit de este paso).
    const double atDial = dml_clamp(p[P_ATTACK], 1.0, 7.0);
    const double reDial = dml_clamp(p[P_RELEASE], 1.0, 7.0);
    // tau del detector: TABLA calibrada por dial (ver init). Release: TABLA
    // DML_RELTAB por dial (16-dic): la relacion entre la CONSTANTE tauR (RC
    // de descarga de la envolvente, dominio lineal) y el tau63 MEDIDO sobre la
    // GR no es proporcional (0.54x en dials rapidos, ~1.0x en lentos: la GR
    // cae lineal en dB y la rodilla/rodape recortan el recorrido), asi que el
    // log puro con extremos 50/1100 clavaba dial 1 (1171) pero dejaba dial 7
    // en 27 ms (spec 50). La tabla deja el t63 MEDIDO (rapida, GR asentada,
    // sonda relcalib.cpp) = spec [MANUAL 50..1100 ms] dial a dial.
    double atkMs;
    {
      atkMs = dialTauLog(atDial, atkTabUs_) * 1e-3;       // ms (continua)
      relTauMs_ = dialTauLog(reDial, relTabMs_);          // ms (continua)
    }
    if (allin) atkMs *= allinAtkX_;
    const double k = eff > 0.0 ? eff - 1.0 : 0.0;          // lazo: slope=1/(1+k)
    // rodilla: mas suave en ratios bajas (UREI Fig.1: "blanda->dura al subir
    // ratio" [ARP]); W = 3 + 8/eff => 4.6 dB en 4:1, 4.0 en 20:1
    const double W = kneeW_ + 8.0 / (eff > 1.0 ? eff : 1.0);

    // suavizado de ganancias (muevos de dial sin clics)
    const double gK = 1.0 - std::exp(-1.0 / (0.010 * fs_));

    const double dtMs = 1000.0 / fs_;
    const double dtS = 1.0 / fs_;

    for (unsigned i = 0; i < n; ++i) {
      double l = in[0][i], r = (nch > 1) ? in[1][i] : l;

      ginSm_  += gK * (ginTgt  - ginSm_);
      goutSm_ += gK * (goutTgt - goutSm_);

      const double gIn = db2lin(ginSm_);
      const double gOut = db2lin(goutSm_);

      // --- transformador de entrada (paso 13) -------------------------------
      // HPF (el trafo no pasa DC; ~20 Hz ±1 dB [MANUAL]) + saturacion con
      // drive ∝ (f0/f)^SATF: los graves saturan el nucleo antes [MASON §3;
      // grit ARP §2.2]. all-in xALLINTHD [PLUGIN "All Button Mode"].
      double xl = l * gIn, xr = r * gIn;
      if (hpA_ < 1.0) {
        double hl = hpA_ * (hpY1L_ + xl - hpX1L_);
        hpX1L_ = xl; hpY1L_ = hl; xl = hl;
        double hr = hpA_ * (hpY1R_ + xr - hpX1R_);
        hpX1R_ = xr; hpY1R_ = hr; xr = hr;
      }
      double sDrive = thdX_;
      if (satFExp_ > 0.0 && fEst_ > 20.0) {
        double fx = std::pow(atfF0_ / fEst_, satFExp_);
        if (fx < 0.4) fx = 0.4; if (fx > 8.0) fx = 8.0;
        sDrive *= fx;
      }
      if (allin) sDrive *= allinThdX_;
      xl = softSat(xl, sDrive, satXs_);
      xr = softSat(xr, sDrive, satXs_);

      // --- dos unidades estereo INDEPENDIENTES (dos FET en el aparato real;
      //     el lazo de cada canal se toma de su propia salida) --------------
      double outl = xl * db2lin(-gL_), outr = xr * db2lin(-gR_);

      // estimador de frecuencia (sobre la suma, pre-makeup): cruces por cero
      double m = 0.5 * (outl + outr);
      if ((m > 0.0) != (lastSignPos_)) {
        lastSignPos_ = (m > 0.0);
        if (crossTauSet_ && timeSinceCross_ > 1e-4) {
          // timeSinceCross_ esta en ms -> f[Hz] = 500/t[ms] (antes habia un bug:
          // 0.5/t daba kHz y el guard 40..8000 no pasaba NUNCA: fEst_ quedaba
          // en 1000 y la dependencia de frecuencia estaba apagada; hallazgo del
          // paso 13 al medir THD 60 Hz)
          double f = 500.0 / timeSinceCross_;
          if (f > 40.0 && f < 8000.0) {
            // el update cae UNA vez por cruce: la constante de 50 ms se aplica
            // por intervalo (antes era por muestra -> tau real ~18 s y el
            // estimador no convergia; hallazgo del paso 13)
            double ck = 1.0 - std::exp(-timeSinceCross_ / 50.0);
            fEst_ += ck * (f - fEst_);
          }
        }
        timeSinceCross_ = 0.0; crossTauSet_ = true;
      }
      timeSinceCross_ += dtMs;

      // ataque efectivo con dependencia de frecuencia (hook DML_ATTF)
      double atkEffMs = atkMs;
      if (atfExp_ > 0.0) {
        double fx = std::pow(fEst_ / atfF0_, -atfExp_);
        if (fx < 0.2) fx = 0.2; if (fx > 8.0) fx = 8.0;
        atkEffMs = atkMs * fx;
      }
      const double kAtk = 1.0 - std::exp(-1.0 / (atkEffMs * 1e-3 * fs_));

      // release: doble constante program-dependent [PLUGIN]
      double relMs = relTauMs_;
      if (aboveMs_ > relTransMs_) relMs *= relSlowX_;
      const double kRel = 1.0 - std::exp(-1.0 / (relMs * 1e-3 * fs_));

      // --- detector sobre la SALIDA (feedback) por canal --------------------
      // envolvente asimetrica sobre |out|; si sube, carga con tauA; si baja,
      // descarga con tauR. (La carga es la que cierra el lazo.)
      double al = std::fabs(outl), ar = std::fabs(outr);
      dL_ += (al > dL_ ? kAtk : kRel) * (al - dL_);
      dR_ += (ar > dR_ ? kAtk : kRel) * (ar - dR_);

      // --- lazo algebraico: g = k * softplus(d_dB - thr) --------------------
      // se descuenta el valor del softplus 2W bajo el umbral (0.127W): la
      // cola exponencial lejana no debe comprimir (a ~14 dB bajo el umbral
      // el aparato no hace practicamente nada; el host_test lo verifica)
      double floorW = 0.127 * W;
      double gtl = k * (softplus(lin2db(dL_) - thr, W) - floorW);
      double gtr = k * (softplus(lin2db(dR_) - thr, W) - floorW);
      if (mask == 0) gtl = gtr = 0.0;   // sin botones dentro: sin GR (color)
      if (gtl < 0.0) gtl = 0.0; if (gtl > 40.0) gtl = 40.0;
      if (gtr < 0.0) gtr = 0.0; if (gtr > 40.0) gtr = 40.0;
      // INERCIA DE LA CV (paso 14; REDISENADO 15-dic). El lazo de arriba es
      // algebraico; el cap de slew existia para que girar INPUT/RATIO/ATTACK
      // en caliente no diera salto de ganancia (probe_clicks: INPUT 10->0
      // saltaba 0.66 vs natural 0.07). PERO capar TAMBIEN el ataque era un
      // error: trace 15-dic mostro que la demanda del lazo supera
      // cvslew (0.6 dB/muestra) durante TODA la rampa de un ataque legitimo
      // con GR alta -> la CV subia en rampa lineal identica para todos los
      // dials (tau63 ~330 us fijos; dial 7 spec 20 us ~16x mas lento) y se
      // colaban transitorios en compresion agresiva [QUEJA USUARIO 15-dic].
      // Ahora: el cap de subida solo actua en una VENTANA DE GUARDIA de 2 ms
      // tras un cambio de param (los pasos de dial siguen recortados); en
      // regimen libre el ataque lo marca el lazo (detector tau/(1+k)). El cap
      // de BAJADA (release/suelta) queda siempre: 26.5 dB/ms es >> cualquier
      // release del spec (50 ms => ~0.25 dB/ms) y solo pantalla clicks.
      // DML_CVSLEW dB/muestra; >=100 lo apaga del todo.
      double dl = gtl - gL_, dr = gtr - gR_;
      if (guardSmp_ > 0) {
        if (dl > cvslew_) dl = cvslew_;
        if (dr > cvslew_) dr = cvslew_;
      }
      if (dl < -cvslew_) dl = -cvslew_;
      if (dr < -cvslew_) dr = -cvslew_;
      gL_ += dl; gR_ += dr;   // caida EXACTA en el target (GR 0)
      if (guardSmp_ > 0) --guardSmp_;

      // transicion sustain: cronometro de "SENAL DE ENTRADA sostenida por
      // encima del umbral" (para la release lenta) [PLUGIN: la lenta se
      // activa tras "senal sostenida de alto RMS"; rapida tras transitorios].
      // Medido sobre la envolvente de ENTRADA (post-trafo/pre-GR): al cortar
      // la senal cae a cero AL INSTANTE (la release se queda rapida aunque la
      // GR aun esté alta). Variantes probadas y descartadas (probe_times
      // 18-dic): GR>0.5 (la propia release cronometraba: burst d1 no soltaba;
      // dsp_test check 10 al reves), envolvente del lazo>umbral (acumulaba
      // ~0.5 ms/s: la envolvente apenas sube en regimen), y "rising" (igual
      // inutil). El nivel de entrada con el que se sostenia comprimido es el
      // criterio literal del manual. Hook DML_SUSIN (dBFS de la ENTRADA).
      double gmax = gL_ > gR_ ? gL_ : gR_;
      // OJO: usar el valor INSTANTANEO de la entrada reseteaba el cronometro
      // dos veces por periodo (los cruces por cero; medido: ~2 ms/s de
      // acumulacion). Se sigue la ENVOLVENTE del drive: ataca al instante,
      // decae con ~20 ms (DML_SUSDR). Con la senal cortada, la envolvente
      // cae bajo el umbral en ~20-30 ms y la release se queda rapida.
      double driveNow = std::fabs(xl) > std::fabs(xr) ? std::fabs(xl) : std::fabs(xr);
      dDrive_ += (driveNow > dDrive_ ? 1.0 : kDr_) * (driveNow - dDrive_);
      // Congelar durante la release: la velocidad de release la decide CUANTO
      // LLEVA la senal comprimida al cortar (cita: lenta tras "senal
      // sostenida", rapida tras transitorios). Si el cronometro se resetease
      // al faltar la senal, toda release seria rapida (verificado: la
      // sostenida caia identica al burst). Se rearma solo cuando la GR ha
      // caido a 0 y no hay senal (el aparato "se olvida" tras soltar).
      // 16-dic: CONGELAR al faltar la senal. Antes el cronometro seguia
      // sumando con la envolvente residual (dDrive_ decae en ~20 ms): todo
      // sonido de >~90-120 ms cruzaba el umbral DML_RELTRANS DURANTE la
      // release y se pasaba a la lenta x4 -> la constante RAPIDA no se usaba
      // casi nunca en material real (sonda rel63b: t63 "rapido" medido ~4x el
      // mapa). El criterio del manual es cuanto LLEVA comprimida AL CORTAR:
      // gate en la senal INSTANTANEA (driveNow), no en la envolvente.
      // Presencia de senal = ENTRADA BRUTA (l/r), no xl: el transformador
      // (HPF 25 Hz, tau ~6 ms) retiene ~12 ms de decaimiento tras el corte y
      // seguia contando (110 ms de tono -> cronometro 122 -> se pasaba de
      // DML_RELTRANS justo al cortar; medido 16-dic). El NIVEL lo sigue
      // decidendo la envolvente post-trafo (dDrive_ vs DML_SUSIN), que es el
      // criterio del manual; la PRESENCIA es que haya senal en la entrada.
      if (dDrive_ > dSusOn_ && (std::fabs(l) > 1e-4 || std::fabs(r) > 1e-4))
        aboveMs_ += dtMs;
      if (gmax < 0.05 && dDrive_ <= dSusOn_) aboveMs_ = 0.0;
      gmax_ = gmax;

      // --- salida final (make-up tras el detector, como el OUTPUT real) ----
      // + saturacion suave: OUTPUT subido aumenta la distorsion [PLUGIN Note]
      double yl = softSat(xl * db2lin(-gL_) * gOut, sDrive, outSatXs_, outSatN_);
      double yr = softSat(xr * db2lin(-gR_) * gOut, sDrive, outSatXs_, outSatN_);
      const double ol = yl, orr = yr;   // sin bypass en el plugin (lo gestiona el host)
      out[0][i] = ol; out[1][i] = orr;

      // --- medidores: UN galvanometro, balistica de norma -------------------
      // VU (+8/+4): el movimiento se alimenta de la media rectificada de la
      // SALIDA, con la zona muerta del oxido de cobre [WIKI-VU] y la ganancia
      // de factor de forma (0 VU = senoidal a DML_VUREF). Dominio LINEAL.
      double rect = vuGain_ * 0.5 * (vuRect(ol) + vuRect(orr));
      if (kVuPre_ > 0.0) vuSm_ += kVuPre_ * (rect - vuSm_); else vuSm_ = rect;
      vuVel_ += dtS * (vuW_ * vuW_ * (vuSm_ - vuPos_) - vuDamp_ * vuVel_);
      vuPos_ += dtS * vuVel_;
      if (vuPos_ < 0.0) { vuPos_ = 0.0; if (vuVel_ < 0.0) vuVel_ = 0.0; }  // tope mecanico
      // GR: la aguja es lineal en dB (tracking 1:1 [UREI 5.3.3]) y DEFLUYE
      // hacia abajo desde 0 VU [UREI 4.6]; aqui se guarda el GR en dB
      // POSITIVOS (la GUI le cambia el signo). Misma f0/zeta: mismo metal.
      // Paso 21: all-in = voltaje extra al galvanometro -> objetivo a la
      // DERECHA: se RESTAN dB a la GR leida (negativo = por encima del 0 VU,
      // needleAngle los pinta hacia la banda roja; el tope derecho es el +3).
      // En reposo (gmax=0) el objetivo -8 clampa en el tope derecho: clavada.
      double grTgt = gmax - (allin ? allinMeter_ : 0.0);
      if (grTgt < -24.0) grTgt = -24.0;   // recorrido mecanico a la derecha
      grVel_ += dtS * (vuW_ * vuW_ * (grTgt - grPos_) - vuDamp_ * grVel_);
      grPos_ += dtS * grVel_;
      // Paso 21: el extremo DERECHO del recorrido (GR negativa, all-in) se
      // acota a -24 en el dominio electrico; el clamp VISUAL lo hace
      // piecewise en needleAngle (+3 a la derecha, -20 a la izquierda).
      if (grPos_ < -24.0) { grPos_ = -24.0; if (grVel_ < 0.0) grVel_ = 0.0; }
      // RMS verdadero de la salida: SOLO diagnostico (probes/checks de nivel);
      // la aguja NO sirve para medir niveles (zona muerta + 300 ms).
      rmsSm_ += kRms_ * (0.5 * (ol * ol + orr * orr) - rmsSm_);
    }
  }

  // --- lecturas para el plugin/medidor -------------------------------------
  double grDb() const { return gmax_; }             // CV cruda 0..40 dB (probes)
  double grMeterDb() const { return grPos_; }       // aguja GR (GUI / P_GR), dB POSITIVOS
  double vuDb() const { return lin2db(vuPos_ > 0 ? vuPos_ : 1e-12); }  // dB relativos a 0 VU
  // P_VU: nivel de salida en dBu (0 VU en modo +4 = +4 dBm = DML_VUREF dBFS)
  double vuDbu() const { return vuDb() + 4.0; }
  // RMS verdadero (diagnostico de nivel en probes/tests; NO es la aguja)
  double rmsDb() const { return lin2db(std::sqrt(rmsSm_ > 1e-24 ? rmsSm_ : 1e-24)); }
  double envDb() const { return lin2db(dL_ > dR_ ? dL_ : dR_); }  // depuración
  double freqEst() const { return fEst_; }
  double slowRelActive() const { return aboveMs_ > relTransMs_ ? 1.0 : 0.0; }

  // acceso del plugin.cpp al estado para save/load (stream)
  // (el reloj de cruces por cero entra en el stream: desde el paso 13 mueve
  // fEst_ con tau de 50 ms por cruce, y sin el la continuidad post-load se
  // pierde en ~50 ms — dsp_test check 12 lo pillo con 6.75e-06 de diff)
  struct State { double dL, dR, gL, gR, fEst, aboveMs, ginSm, goutSm,
                       vuSm, vuPos, vuVel, grPos, hpY1L, hpX1L, hpY1R, hpX1R,
                       crossT, lastPos, crossSet, dDrive, grVel, rmsSm; };
  State save() const { return {dL_, dR_, gL_, gR_, fEst_, aboveMs_, ginSm_, goutSm_,
                               vuSm_, vuPos_, vuVel_, grPos_, hpY1L_, hpX1L_, hpY1R_, hpX1R_,
                               timeSinceCross_, lastSignPos_ ? 1.0 : 0.0, crossTauSet_ ? 1.0 : 0.0,
                               dDrive_, grVel_, rmsSm_}; }
  void load(const State &s) { dL_=s.dL; dR_=s.dR; gL_=s.gL; gR_=s.gR; fEst_=s.fEst;
    aboveMs_=s.aboveMs; ginSm_=s.ginSm; goutSm_=s.goutSm;
    vuSm_=s.vuSm; vuPos_=s.vuPos; vuVel_=s.vuVel; grPos_=s.grPos; grVel_=s.grVel; rmsSm_=s.rmsSm;
    hpY1L_=s.hpY1L; hpX1L_=s.hpX1L; hpY1R_=s.hpY1R; hpX1R_=s.hpX1R;
    timeSinceCross_=s.crossT; lastSignPos_=s.lastPos>0.5; crossTauSet_=s.crossSet>0.5;
    dDrive_=s.dDrive; }

  // --- rectificador del medidor (VU) ---------------------------------------
  // Rodilla suave del rectificador de oxido de cobre: soft-max(0, x). Por
  // encima del umbral conduce casi en lineal; por debajo, casi nada
  // [WIKI-VU: "la parte de la senal por encima de ~0.4 V", 0 VU = 1.736 V].
  static double vuKnee(double x, double k) {
    return 0.5 * (x + std::sqrt(x * x + k * k)) - 0.5 * k;
  }
  // Media de la curva de rectificacion sobre UN ciclo de senoidal con pico 1.0
  // (determinista): da la ganancia que pone 0 VU exacto a la referencia.
  static double rectMeanSine(double th, double k) {
    const int N = 4096;
    double acc = 0.0;
    for (int i = 0; i < N; ++i) acc += vuKnee(std::fabs(std::sin(2.0 * M_PI * i / N)) - th, k);
    return acc / N;
  }
  // rectificacion normalizada (1.0 = pico de 0 VU) con zona muerta
  double vuRect(double x) const {
    double v = std::fabs(x) / vuRefPk_;
    return vuKnee(v - vuTh_, vuThk_);
  }

private:
  double fs_ = 44100.0;
  // envolventes y ganancia por canal (lazo feedback)
  double dL_ = 0, dR_ = 0, gL_ = 0, gR_ = 0;
  // estimador de frecuencia
  double fEst_ = 1000.0; bool lastSignPos_ = false; bool crossTauSet_ = false;
  double timeSinceCross_ = 0.0;
  // sustain para release lenta
  double aboveMs_ = 0.0; double relTauMs_ = 141.0;
  // ramps
  double ginSm_ = 0.0, goutSm_ = 0.0;
  // medidores: un galvanometro (VU en lineal, GR en dB) + RMS diagnostico
  double vuSm_ = 0.0, vuPos_ = 0.0, vuVel_ = 0.0, grPos_ = 0.0, grVel_ = 0.0;
  double rmsSm_ = 0.0;
  // transformador de entrada: estado del HPF por canal
  double hpY1L_ = 0.0, hpX1L_ = 0.0, hpY1R_ = 0.0, hpX1R_ = 0.0;
  // calibrables via env (init)
  double inDbPerDial_ = 2.0, outDbPerDial_ = 2.0;
  double inK_ = 3.0, outK_ = 3.0;   // exponentes del taper log (mitad baja)
  double inFloor_ = -48.0;          // suelo del INPUT al minimo (DML_INFLOOR)
  double thr0_ = -20.0, thrPerOct_ = 3.0, kneeW_ = 3.0;
  double atfExp_ = 0.5, atfF0_ = 1000.0;
  double relSlowX_ = 4.0, relTransMs_ = 120.0, multirX_ = 0.0;
  double atkMinUs_ = 20.0, atkMaxUs_ = 800.0, relMinMs_ = 50.0, relMaxMs_ = 1100.0;
  // tau detector por dial 1..7 (DML_ATKTAB). Default: dial 1 calibrado a spec
  // honesta 800 us (medido 816); dials 2..7 = log spec como la version buena.
  double atkTabUs_[7] = {3016, 433, 234, 126, 68, 37, 20};
  // tauR (constante de descarga) por dial 1..7; defaults CALIBRADADOS 16-dic
  // (Newton 3 rondas, sonda relcalib.cpp: t63 MEDIDO rapida con GR asentada =
  // spec [MANUAL] +-4%: 1101/657/392/232/142/87/51 para 1100/657/393/234/140/
  // 84/50). DML_RELTAB="t1,..,t7" (ms) para recalibrar sin recompilar.
  double relTabMs_[7] = {1040, 658, 428, 272, 183, 128, 88};
  double thdX_ = 1.0, satXs_ = 3.0, satFExp_ = 0.5, outSatXs_ = 1.05, hpHz_ = 25.0;
  double outSatN_ = 8.0;   // pend. de la rodilla de la saturacion de salida (DML_OUTSATN)
  double allinAtkX_ = 2.5, allinThdX_ = 3.0, allinThr_ = 0.0, allinMeter_ = 8.0;
  double vuPreMs_ = 0.0, vuF0Hz_ = 2.1, vuZeta_ = 0.82;
  double vuRefDbfs_ = -18.0, vuThDb_ = -40.0, vuThkDb_ = -40.0, vuFormDb_ = 0.0;
  double cvslew_ = 0.6;   // slew del CV dB/muestra (DML_CVSLEW)
  int guardSmp_ = 0;      // muestras restantes de guardia tras cambio de param
  bool haveP_ = false;    // lastP_ inicializado
  double lastP_[P_N] = {0};
  double dSusOn_ = 0.2;   // umbral lineal de entrada p/ la sustain (DML_SUSIN)
  double kDr_ = 0.107;    // decaimiento 20 ms de la envolvente de drive
  double dDrive_ = 0.0;   // envolvente |entrada| (post-ganancia INPUT)
  // constantes derivadas de los hooks (init)
  double hpA_ = 0.99646, kVuPre_ = 0.0, vuW_ = 13.19, vuDamp_ = 21.6, kRms_ = 0.00226;
  double vuRefPk_ = 0.178, vuTh_ = 0.01, vuThk_ = 0.01, vuGain_ = 1.5708;
  double gmax_ = 0.0;
};

} // namespace dml
