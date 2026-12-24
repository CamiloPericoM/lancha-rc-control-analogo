// control.ino — ESP32 "CONTROL-RADIO": UART del CONTROL-MANDO -> ESP-NOW unicast a la LANCHA.
// Core: arduino-esp32 4.0.0. FQBN esp32:esp32:esp32. Sin Bluetooth -> WIFI_PS_NONE y radio 100 % para WiFi.
//
// Cableado: GPIO16 (RX2) <- GPIO17 del MANDO, GND común.
// Seguridad: si no llegan tramas del MANDO en PUENTE_TIMEOUT_MS, se envía "mando caído"
// (acelerador 0, sin F_MANDO_OK) y la LANCHA desarma de inmediato.
// LED D2: fijo = mando conectado | parpadeo lento = MANDO vivo sin mando | parpadeo rápido = sin UART.
//
// Comandos por Serial (115200): t0..t4 tasa PHY | e0/e1 eco (RTT) | s escanear y cambiar al canal más libre
//                              | c1/c6/c11 canal a mano | ? configuración
#include <Arduino.h>
#include <algorithm>
#include "protocolo.h"
#include "puente.h"
#include "radio.h"

#define PERIODO_US          20000   // 50 Hz fijo
#define MIN_ENTRE_ENVIOS_US  4000   // envío inmediato si cambia algo (máx. 250 Hz)
#define ECO_DEFECTO             0   // 0 en competencia; e1 para medir RTT
#define PIN_LED                 2

static PaqControl paq = {};
static uint32_t tEnvio = 0, tTrama = 0, tramas = 0, tramasMalas = 0;
static uint8_t ultAcel = 0, ultFlags = 0;
static int8_t ultTimon = 0;
static TaskHandle_t hLoop;

// ---------- UART del MANDO ----------
static void leerUart() {
  static uint8_t b[sizeof(TramaMando)];
  static uint8_t n = 0;
  while (Serial2.available()) {
    uint8_t c = Serial2.read();
    if (n == 0 && c != PUENTE_S1) continue;
    if (n == 1 && c != PUENTE_S2) { n = (c == PUENTE_S1); continue; }
    b[n++] = c;
    if (n < sizeof(TramaMando)) continue;
    n = 0;
    TramaMando *t = (TramaMando *)b;
    if (t->crc != crc8(b, sizeof(TramaMando) - 1)) { tramasMalas++; continue; }
    tramas++;
    tTrama = millis();
    paq.acel = t->acel;
    paq.timon = t->timon;
    paq.flags = (paq.flags & F_ECO) | (t->flags & F_BOTONES);
  }
  if (millis() - tTrama > PUENTE_TIMEOUT_MS) {   // MANDO caído o cable suelto
    paq.acel = 0;
    paq.timon = 0;
    paq.flags &= F_ECO;
  }
}

// ---------- Estadísticas (cada 2 s) ----------
#define MAXM 300
static uint32_t rtt[MAXM];
static uint16_t nRtt = 0;
static uint32_t enviados = 0;
static int32_t rssiEcoSuma = 0, rssiLanchaSuma = 0;
static PaqEco ultEco = {};

static void stats() {
  static uint32_t t = 0;
  if (millis() - t < 2000) return;
  t = millis();
  uint32_t ok, fallo, salt;
  radioContadores(ok, fallo, salt);
  uint32_t suma = 0, p95 = 0, mx = 0, mn = 0;
  if (nRtt) {
    std::sort(rtt, rtt + nRtt);
    for (uint16_t i = 0; i < nRtt; i++) suma += rtt[i];
    mn = rtt[0]; mx = rtt[nRtt - 1]; p95 = rtt[(nRtt * 95) / 100];
  }
  Serial.printf("STATS canal=%u tasa=%s mando=%d uart=%lu/2s malas=%lu env=%lu ack=%lu sinack=%lu saltados=%lu eco=%u "
                "rtt_ms prom=%.2f min=%.2f max=%.2f p95=%.2f rssi_eco=%.1f rssi_lancha=%.1f | lancha: %s%s VDS=%.2fV ID=%.2fA\n",
                radioCanalActual(), NOMBRE_TASA[radioTasaActual()], (paq.flags & F_MANDO_OK) ? 1 : 0, (unsigned long)tramas,
                (unsigned long)tramasMalas, (unsigned long)enviados, (unsigned long)ok, (unsigned long)fallo,
                (unsigned long)salt, nRtt, nRtt ? suma / 1000.0f / nRtt : 0, mn / 1000.0f, mx / 1000.0f,
                p95 / 1000.0f, nRtt ? (float)rssiEcoSuma / nRtt : 0, nRtt ? (float)rssiLanchaSuma / nRtt : 0,
                (ultEco.estado & E_ARMADO) ? "ARMADO" : "desarmado", (ultEco.estado & E_FAILSAFE) ? " SIN_SENAL" : "", ultEco.vds_cv / 100.0f, ultEco.id_ca / 100.0f);
  nRtt = 0; enviados = 0; rssiEcoSuma = rssiLanchaSuma = 0; tramas = 0; tramasMalas = 0;
}

static void comandos() {
  static char buf[12];
  static uint8_t n = 0;
  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\n' && c != '\r') { if (n < sizeof(buf) - 1) buf[n++] = c; continue; }
    if (!n) continue;
    buf[n] = 0; n = 0;
    int v = atoi(buf + 1);
    if (buf[0] == 't') Serial.printf("CMD tasa %s -> %s\n", v < TASA_N ? NOMBRE_TASA[v] : "?", esp_err_to_name(radioTasa((TasaPhy)v)));
    else if (buf[0] == 'e') { if (v) paq.flags |= F_ECO; else paq.flags &= ~F_ECO; Serial.printf("CMD eco %d\n", v); }
    else if (buf[0] == 's') { uint8_t ch = radioEscanear(); Serial.printf("CMD canal -> %u: %s\n", ch, esp_err_to_name(radioCanal(ch))); }
    else if (buf[0] == 'c') Serial.printf("CMD canal %d -> %s\n", v, esp_err_to_name(radioCanal(v)));
    else if (buf[0] == '?') radioImprimir();
  }
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  Serial.begin(115200);
  hLoop = xTaskGetCurrentTaskHandle();
  Serial2.begin(PUENTE_BAUD, SERIAL_8N1, PUENTE_RX_RADIO, -1);   // solo RX
  Serial2.setRxFIFOFull(sizeof(TramaMando));                     // avisar con cada trama completa
  Serial2.onReceive([]() { xTaskNotifyGive(hLoop); });           // despierta el loop al instante
  delay(200);
  Serial.println("\nCONTROL-RADIO: UART (GPIO16) -> ESP-NOW unicast, PS_NONE");
  if (!radioIniciar()) { Serial.println("ERROR: ESP-NOW"); while (true) delay(1000); }
  paq.flags = ECO_DEFECTO ? F_ECO : 0;
  radioImprimir();
}

void loop() {
  ulTaskNotifyTake(pdTRUE, 1);   // espera una trama UART o 1 ms
  leerUart();

  uint32_t ahora = micros();
  bool cambio = paq.acel != ultAcel || paq.timon != ultTimon || (paq.flags & ~F_ECO) != (ultFlags & ~F_ECO);
  if ((cambio && ahora - tEnvio >= MIN_ENTRE_ENVIOS_US) || ahora - tEnvio >= PERIODO_US) {
    if (radioEnviar(paq)) {
      tEnvio = ahora;
      ultAcel = paq.acel; ultTimon = paq.timon; ultFlags = paq.flags;
      enviados++;
    }
  }

  Eco e;
  while (radioEco(e)) {
    if (!valido(e.p, TIPO_ECO)) continue;
    if (nRtt < MAXM) rtt[nRtt++] = e.t_rx_us - e.p.t_us;
    rssiEcoSuma += e.rssi;
    rssiLanchaSuma += e.p.rssi;
    ultEco = e.p;
  }

  bool uartOk = millis() - tTrama <= PUENTE_TIMEOUT_MS;
  digitalWrite(PIN_LED, !uartOk ? (millis() / 100) % 2 : (paq.flags & F_MANDO_OK) ? HIGH : (millis() / 400) % 2);
  stats();
  comandos();
}
