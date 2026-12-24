// timon.cpp — timón por DAC2 + calibración (mando y Serial) + memoria NVS
//
// CALIBRACIÓN CON EL MANDO (sin PC):
//   1. Lancha DESARMADA y mando conectado: mantener + (START) 2 s -> "CAL 1/3 CENTRO".
//      Desde ahí el motor queda CORTADO (DAC del acelerador 0, sin heartbeat) hasta salir.
//   2. Joystick derecho: mueve el valor poco a poco (soltar = se queda). Flechas <- ->: +-1.
//   3. A guarda el punto: 1/3 CENTRO -> 2/3 IZQUIERDA -> 3/3 DERECHA -> se valida y se guarda en NVS.
//   4. B cancela en cualquier momento (se conservan los valores anteriores).
//   Validación: |IZQ - DER| >= CAL_SEP_MIN y CENTRO estrictamente entre ambos; si no, "CAL ERROR".
//
// Hilos: todas las escrituras del DAC2 las hace la tarea de control (núcleo 1). La tarea de
// telemetría (núcleo 0) solo deja pedidos (modo Serial) y escribe la NVS, que es lenta.
#include <Arduino.h>
#include <Preferences.h>
#include "pines.h"
#include "protocolo.h"
#include "timon.h"

static volatile uint8_t calIzq = SERVO_DAC_IZQ, calCen = SERVO_DAC_CENTRO, calDer = SERVO_DAC_DER;
static volatile bool guardarPendiente = false;
static int16_t dacTimon = -1;           // último valor escrito en el DAC2
static volatile uint8_t dacTimonVis = SERVO_DAC_CENTRO;

static void escribir(uint8_t v) {
  if (v != dacTimon) { dacWrite(PIN_TIMON_DAC, v); dacTimon = v; }
  dacTimonVis = v;
}

void timonArranqueSeguro() { dacTimon = -1; escribir(SERVO_DAC_CENTRO); }

void timonCargar() {
  Preferences p;
  if (p.begin("timon", true)) {   // solo lectura
    calIzq = p.getUChar("izq", SERVO_DAC_IZQ);
    calCen = p.getUChar("cen", SERVO_DAC_CENTRO);
    calDer = p.getUChar("der", SERVO_DAC_DER);
    p.end();
  }
  escribir(calCen);
  Serial.printf("TIMON cal: IZQ=%u CENTRO=%u DER=%u\n", calIzq, calCen, calDer);
}

void timonCentro() { escribir(calCen); }

void timonDesdeMando(int8_t t) {
  int32_t i = calIzq, c = calCen, d = calDer;
  int32_t t100 = (int32_t)t * 100 / 127;   // -100..100
  int32_t v = t100 >= 0 ? c + (d - c) * t100 / 100 : c + (c - i) * t100 / 100;
  int32_t lo = i < d ? i : d, hi = i < d ? d : i;
  if (v < lo) v = lo;
  if (v > hi) v = hi;
  escribir((uint8_t)v);
}

uint8_t timonDacActual() { return dacTimonVis; }
CalTimon timonCal() { return CalTimon{calIzq, calCen, calDer}; }

// ---------------- Mensajes temporales ----------------
static const char *msg = nullptr;
static uint32_t msgHasta = 0;
static void mensaje(const char *m) { msg = m; msgHasta = millis() + 2500; }
const char *calMensaje() { return (msg && (int32_t)(millis() - msgHasta) < 0) ? msg : nullptr; }

// ---------------- Calibración con el mando ----------------
static volatile uint8_t paso = 0;   // 0 = no, 1 CENTRO, 2 IZQ, 3 DER
static float valF = SERVO_DAC_CENTRO;
static uint8_t nCen, nIzq;
static uint8_t flagsPrev = 0;
static uint32_t tMenu = 0, tUlt = 0, tActividad = 0;

uint8_t calPaso() { return paso; }

void calCancelar(const char *motivo) {
  if (!paso) return;
  paso = 0;
  mensaje(motivo);
  escribir(calCen);
  Serial.printf("CAL cancelada (%s)\n", motivo);
}

static bool flanco(uint8_t flags, uint8_t bit) { return (flags & bit) && !(flagsPrev & bit); }

bool calProcesar(uint8_t flags, int8_t timon, bool armado, uint32_t ahora) {
  if (paso == 0) {
    // Entrar: + mantenido CAL_ENTRAR_MS con la lancha DESARMADA
    if (!armado && (flags & F_MENU)) {
      if (!tMenu) tMenu = ahora ? ahora : 1;
      else if (ahora - tMenu >= CAL_ENTRAR_MS) {
        paso = 1;
        valF = calCen;
        tUlt = tActividad = ahora;
        tMenu = 0;
        flagsPrev = flags;   // que el + o una A ya pulsados no cuenten como flanco
        mensaje("CALIBRACION");
        Serial.println("CAL 1/3 CENTRO (A guarda, B cancela)");
        escribir((uint8_t)valF);
        return true;
      }
    } else {
      tMenu = 0;
    }
    flagsPrev = flags;
    return false;
  }

  // ---- Calibrando ----
  uint32_t dt = ahora - tUlt;
  if (dt > 100) dt = 100;
  tUlt = ahora;
  if (timon > 10 || timon < -10) {   // joystick derecho: velocidad proporcional
    valF += (float)timon / 127.0f * CAL_VEL_MAX * dt / 1000.0f;
    tActividad = ahora;
  }
  if (flanco(flags, F_IZQ)) { valF = (float)((int)(valF + 0.5f) - 1); tActividad = ahora; }
  if (flanco(flags, F_DER)) { valF = (float)((int)(valF + 0.5f) + 1); tActividad = ahora; }
  if (valF < 0) valF = 0;
  if (valF > 255) valF = 255;
  uint8_t v = (uint8_t)(valF + 0.5f);

  if (flanco(flags, F_DESARMAR)) { flagsPrev = flags; calCancelar("CAL CANCELADA"); return false; }
  if (ahora - tActividad > CAL_TIMEOUT_MS) { flagsPrev = flags; calCancelar("CAL TIEMPO"); return false; }

  if (flanco(flags, F_ARMAR)) {
    tActividad = ahora;
    if (paso == 1) { nCen = v; paso = 2; Serial.printf("CAL CENTRO=%u -> 2/3 IZQUIERDA\n", v); }
    else if (paso == 2) { nIzq = v; paso = 3; valF = nCen; v = nCen; Serial.printf("CAL IZQ=%u -> 3/3 DERECHA\n", nIzq); }
    else {
      uint8_t nDer = v;
      int lo = nIzq < nDer ? nIzq : nDer, hi = nIzq < nDer ? nDer : nIzq;
      paso = 0;
      if (hi - lo >= CAL_SEP_MIN && nCen > lo && nCen < hi) {
        calIzq = nIzq; calCen = nCen; calDer = nDer;
        guardarPendiente = true;
        mensaje("CAL OK");
        Serial.printf("CAL OK: IZQ=%u CENTRO=%u DER=%u (guardado)\n", nIzq, nCen, nDer);
      } else {
        mensaje("CAL ERROR");
        Serial.printf("CAL ERROR: IZQ=%u CENTRO=%u DER=%u (centro fuera o rango < %d). Sin cambios.\n",
                      nIzq, nCen, nDer, CAL_SEP_MIN);
      }
      escribir(calCen);
      flagsPrev = flags;
      return false;
    }
  }
  escribir(v);
  flagsPrev = flags;
  return true;
}

// ---------------- Modo Serial ----------------
static volatile bool modoSerial = false;
static volatile uint8_t valSerial = SERVO_DAC_CENTRO;

bool timonModoSerial() { return modoSerial; }

void timonServicioControl() {
  if (modoSerial) escribir(valSerial);
}

void timonComandoSerial(const char *l) {
  if (l[0] != 's') return;
  const char *a = l + 1;
  if (*a >= '0' && *a <= '9') {
    int v = atoi(a);
    if (v < 0) v = 0;
    if (v > 255) v = 255;
    valSerial = v;
    modoSerial = true;
    Serial.printf("CAL SERIE: timon DAC=%u (motor forzado a 0). si/sc/sd guardan, sx sale\n", v);
  } else if (!strcmp(a, "x")) {
    modoSerial = false;
    Serial.println("CAL SERIE: fin");
  } else if (!strcmp(a, "i") || !strcmp(a, "c") || !strcmp(a, "d")) {
    if (!modoSerial) { Serial.println("Primero s<valor>"); return; }
    if (*a == 'i') calIzq = valSerial; else if (*a == 'c') calCen = valSerial; else calDer = valSerial;
    guardarPendiente = true;
    Serial.printf("CAL SERIE: %s=%u guardado\n", *a == 'i' ? "IZQ" : *a == 'c' ? "CENTRO" : "DER", valSerial);
  } else if (!strcmp(a, "r")) {
    calIzq = SERVO_DAC_IZQ; calCen = SERVO_DAC_CENTRO; calDer = SERVO_DAC_DER;
    guardarPendiente = true;
    Serial.println("CAL: valores de fabrica");
  } else if (!strcmp(a, "?")) {
    Serial.printf("CAL: IZQ=%u CENTRO=%u DER=%u | DAC timon=%u | modo serie=%d\n",
                  calIzq, calCen, calDer, dacTimonVis, (int)modoSerial);
  }
}

void timonServicioTelemetria() {
  if (!guardarPendiente) return;
  guardarPendiente = false;
  Preferences p;
  if (p.begin("timon", false)) {
    p.putUChar("izq", calIzq);
    p.putUChar("cen", calCen);
    p.putUChar("der", calDer);
    p.end();
  }
}
