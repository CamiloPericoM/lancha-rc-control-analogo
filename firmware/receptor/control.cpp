// control.cpp — lógica de seguridad (reglamento) y actuadores
//   * Paquete válido = MAC del CONTROL + magic + tipo + CRC correctos + mando conectado.
//   * Por cada paquete válido estando ARMADO: pulso BAJO de HB_PULSO_US (1 ms) en GPIO27, terminado
//     por un timer (esp_timer). Desarmado o sin señal no hay pulsos -> el 555 corta por hardware.
//   * Sin paquete válido en FAILSAFE_MS: DAC=0, sin heartbeat, timón al centro, DESARMADO.
//   * El timón responde aunque esté desarmado (en cuanto vuelve la señal).
//   * Calibración del timón (mando o Serial): motor forzado a 0, sin heartbeat, desarmado.
//   * Sin rearranque automático: solo se arma con acelerador en 0 + botón A. B desarma.
//   * Mando desconectado en el CONTROL (F_MANDO_OK=0): desarma ya, DAC=0, sin heartbeat.
#include <Arduino.h>
#include "pines.h"
#include "protocolo.h"
#include "recepcion.h"
#include "control.h"
#include "timon.h"
#include <esp_timer.h>
#include <driver/gpio.h>

EstadoLancha est = {};
static uint32_t tValido = 0;   // millis() del último paquete válido (0 = nunca)
static bool hayValido = false;
static uint16_t seqAnt = 0;
static bool primero = true;

// ---- Timón: DAC2 (GPIO26) -> CONT del 555. Ver timon.cpp (mapa por tramos y calibración) ----
// Ya no hay PWM/LEDC ni GPIO18: dacWrite tarda microsegundos, se aplica directo aquí.

// ---- Acelerador: pct 0..100 -> DAC (solo se escribe si cambia) ----
static int16_t dacActual = -1;
static void dacEscribir(uint8_t v) {
  if (v != dacActual) { dacWrite(PIN_DAC_ACEL, v); dacActual = v; }
  est.dac = v;
}
static void acelerador(uint8_t acel255) {
  uint8_t pct = (uint8_t)(((uint16_t)acel255 * 100 + 127) / 255);   // 0..255 -> 0..100
  est.acel = acel255;
  est.pct = pct;
  dacEscribir(pct == 0 ? 0 : (uint8_t)map(pct, 1, 100, DAC_MIN, DAC_MAX));
}

// ---- Heartbeat: pulso LOW de 1 ms sin bloquear ----
// Se baja el pin y un esp_timer de un disparo lo sube 1 ms después. Si llega otro paquete mientras
// el pulso sigue activo, no se alarga (el pin nunca queda fijo en LOW).
static esp_timer_handle_t hbTimer = nullptr;
static void hbFin(void *) { gpio_set_level((gpio_num_t)PIN_HEARTBEAT, 1); }
static void heartbeat() {
  if (!hbTimer || esp_timer_is_active(hbTimer)) return;
  gpio_set_level((gpio_num_t)PIN_HEARTBEAT, 0);
  if (esp_timer_start_once(hbTimer, HB_PULSO_US) != ESP_OK) gpio_set_level((gpio_num_t)PIN_HEARTBEAT, 1);
  est.pulsos++;
}
static void hbVigilante() {   // red de seguridad: si el pin está LOW sin pulso en curso, subirlo
  if (gpio_get_level((gpio_num_t)PIN_HEARTBEAT) == 0 && (!hbTimer || !esp_timer_is_active(hbTimer)))
    gpio_set_level((gpio_num_t)PIN_HEARTBEAT, 1);
}

static bool aPrevio = true;        // último estado del botón A (true = exige soltarlo antes de armar)

static void aplicarSeguro() {      // estado seguro: motor parado y desarmado
  est.armado = false;
  aPrevio = true;
  est.timon = 0;
  acelerador(0);
  timonCentro();
}

void controlPinesSeguros() {
  // Lo PRIMERO de todo, antes que WiFi/ESP-NOW u OLED:
  dacWrite(PIN_DAC_ACEL, 0);          // motor apagado
  dacActual = 0;
  timonArranqueSeguro();              // dacWrite(26, SERVO_DAC_CENTRO): timón al centro
  pinMode(PIN_HEARTBEAT, OUTPUT);
  digitalWrite(PIN_HEARTBEAT, HIGH);  // GPIO27 en reposo ALTO (además hay pull-up de 10k)
  esp_timer_create_args_t a = {};
  a.callback = hbFin;
  a.name = "hb";
  esp_timer_create(&a, &hbTimer);
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);
  aplicarSeguro();
  est.failsafe = true;
}

// ---- Latencia de IDA: (llegada LANCHA - envío CONTROL) menos el mínimo de la ventana ----
// Los relojes no están sincronizados, pero el desfase es constante: lo que queda es el retraso
// adicional de cada paquete respecto al más rápido (cola, coexistencia BT, reintentos).
#define IDA_MAX 160
static int32_t ida[IDA_MAX];
static uint16_t nIda = 0;
static uint32_t tIda = 0;
static void idaMuestra(uint32_t llegada, uint32_t envio) {
  if (nIda < IDA_MAX) ida[nIda++] = (int32_t)(llegada - envio);
  uint32_t ahora = millis();
  if (ahora - tIda < 2000 || nIda < 5) return;
  tIda = ahora;
  int32_t mn = ida[0];
  for (uint16_t i = 1; i < nIda; i++) if (ida[i] < mn) mn = ida[i];
  for (uint16_t i = 0; i < nIda; i++) ida[i] -= mn;
  for (uint16_t i = 1; i < nIda; i++) {          // inserción: 100 elementos, una vez cada 2 s
    int32_t v = ida[i]; int16_t j = i - 1;
    while (j >= 0 && ida[j] > v) { ida[j + 1] = ida[j]; j--; }
    ida[j + 1] = v;
  }
  est.idaP95Us = ida[(nIda * 95) / 100];
  est.idaMaxUs = ida[nIda - 1];
  est.idaN = nIda;
  nIda = 0;
}

// ---- Filtro de paquetes VIEJOS ----
// Con señal débil, los reintentos MAC acumulan cola y llegaban comandos de hasta 1-2 s de antigüedad
// (prueba de distancia). "Edad" = (llegada - envío) - referencia, donde la referencia es el mínimo
// de las dos últimas ventanas de 2 s (sigue la deriva entre cristales). Un paquete con edad mayor
// que EDAD_MAX_US no mueve nada ni genera heartbeat: si solo llegan viejos, salta el failsafe.
static bool refValida = false;
static int32_t refAct = 0, refPrev = 0;
static uint32_t tRef = 0;
static bool esViejo(uint32_t llegada, uint32_t envio) {
  int32_t owd = (int32_t)(llegada - envio);
  uint32_t ahora = millis();
  if (!refValida) { refAct = refPrev = owd; refValida = true; tRef = ahora; return false; }
  if (ahora - tRef >= 2000) { refPrev = refAct; refAct = owd; tRef = ahora; }
  if (owd < refAct) refAct = owd;
  int32_t ref = refAct < refPrev ? refAct : refPrev;
  return (owd - ref) > EDAD_MAX_US;
}

// ---- Búsqueda de canal ----
// La CONTROL-RADIO elige el canal más libre al arrancar. Si la LANCHA no oye NINGÚN paquete del
// CONTROL durante BUSQUEDA_MS, recorre CANALES (PERMANENCIA_MS en cada uno) hasta oírlo.
// Siempre ocurre ya en FAILSAFE (300 ms), así que no afecta a la seguridad.
#define BUSQUEDA_MS    1000
#define PERMANENCIA_MS  300
static uint32_t tOido = 0, tSalto = 0;
static uint8_t idxCanal = 1;   // CANALES[1] = 6 = CANAL_WIFI
static void buscarCanal(uint32_t ahora) {
  if (ahora - tOido < BUSQUEDA_MS || ahora - tSalto < PERMANENCIA_MS) return;
  idxCanal = (idxCanal + 1) % N_CANALES;
  fijarCanal(CANALES[idxCanal]);
  tSalto = ahora;
  est.saltosCanal++;
}

static void procesar(const Rx &r) {
  if (!valido(r.p, TIPO_CONTROL)) { est.malos++; return; }
  const PaqControl &p = r.p;
  tOido = r.t_ms;   // el CONTROL está en este canal (aunque el mando esté caído)
  est.tOidoMs = r.t_ms;
  est.mandoOk = p.flags & F_MANDO_OK;

  // Duplicados / atrasados: un reintento MAC puede entregar el mismo paquete dos veces.
  // (Antes daban "65535 perdidos".) Se descartan sin tocar actuadores ni heartbeat.
  uint16_t salto = (uint16_t)(p.seq - seqAnt);
  // Si llegan 10 "atrasados" seguidos no son duplicados: el CONTROL se reinició -> resincronizar.
  static uint8_t atrasadosSeguidos = 0;
  if (!primero && (salto == 0 || salto > 0x8000)) {
    est.duplicados++;
    if (++atrasadosSeguidos < 10) return;
    primero = true;
  }
  atrasadosSeguidos = 0;
  est.rx++;
  if (!primero) est.perdidos += salto - 1;
  primero = false;
  seqAnt = p.seq;
  idaMuestra(r.t_us, p.t_us);
  if (esViejo(r.t_us, p.t_us)) { est.viejos++; return; }
  est.rssiSuma += r.rssi;
  est.rssiN++;
  if (p.tasa != tasaActual()) fijarTasa((TasaPhy)p.tasa);   // contestar a la misma tasa

  if (p.flags & F_MANDO_OK) {
    tValido = r.t_ms;
    est.tValidoMs = r.t_ms;
    hayValido = true;
    est.failsafe = false;

    est.timon = p.timon;
    // Calibración del timón (Serial o mando): motor cortado, desarmado, sin heartbeat.
    // calProcesar mueve el DAC del timón mientras dura; al salir hay que soltar A para armar.
    if (timonModoSerial() || calProcesar(p.flags, p.timon, est.armado, r.t_ms)) {
      est.armado = false;
      aPrevio = true;
      acelerador(0);
    } else {
      // Armado por FLANCO de A (suelto -> pulsado) con acelerador en 0. Tras failsafe, mando
      // desconectado o calibración, aPrevio queda en "pulsado": hay que soltar A y volver a pulsarlo.
      bool aAhora = p.flags & F_ARMAR;
      if (p.flags & F_DESARMAR) est.armado = false;
      else if (!est.armado && aAhora && !aPrevio && p.acel == 0) est.armado = true;
      aPrevio = aAhora;

      // Solo ARMADO: acelerador al DAC y pulso de heartbeat. Desarmado: DAC 0 y sin pulsos.
      acelerador(est.armado ? p.acel : 0);
      if (est.armado) heartbeat();
      timonDesdeMando(p.timon);   // el timón responde también desarmado
    }
  } else {
    est.sinMando++;
    calCancelar("SIN MANDO");
    aplicarSeguro();   // mando caído: desarmar ya, timón al centro (y no hay heartbeat)
  }

  if (p.flags & F_ECO) {
    PaqEco e = {};
    e.seq = p.seq;
    e.t_us = p.t_us;
    e.rssi = r.rssi;
    e.estado = (est.armado ? E_ARMADO : 0) | (est.failsafe ? E_FAILSAFE : 0);
    e.vds_cv = est.vds_cv;
    e.id_ca = est.id_ca;
    enviarEco(e);
  }
}

static void tareaControl(void *) {
  for (;;) {
    Rx r;
    if (recibir(r, 5)) {               // se despierta en cuanto llega un paquete
      uint32_t t0 = micros();
      procesar(r);
      uint32_t dt = micros() - t0;
      if (dt > est.procMaxUs) est.procMaxUs = dt;
    }

    uint32_t ahora = millis();
    if (!hayValido || (int32_t)(ahora - tValido) > FAILSAFE_MS) {
      calCancelar("SIN SENAL");
      if (!est.failsafe || est.armado || est.acel) aplicarSeguro();
      est.failsafe = true;
      primero = true;     // tras perder el enlace se acepta la nueva secuencia (p. ej. CONTROL reiniciado)
      refValida = false;  // y una nueva referencia de tiempo
      buscarCanal(ahora);
    }
    hbVigilante();
    if (timonModoSerial()) {          // calibración por Serial: motor siempre cortado
      if (est.armado || est.dac) { est.armado = false; aPrevio = true; acelerador(0); }
      timonServicioControl();         // valor del DAC del timón pedido por s<valor>
    }
    // LED: fijo = armado, parpadeo rápido = enlace OK desarmado, apagado = failsafe
    digitalWrite(PIN_LED, est.failsafe ? LOW : est.armado ? HIGH : (ahora / 125) % 2);
  }
}

void controlIniciarTarea() {
  xTaskCreatePinnedToCore(tareaControl, "control", 4096, nullptr, 10, nullptr, 1);
}
