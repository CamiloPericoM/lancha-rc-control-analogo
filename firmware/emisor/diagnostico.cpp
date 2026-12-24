// diagnostico.cpp — estadísticas de enlace del CONTROL
#include <Arduino.h>
#include <algorithm>
#include "config.h"
#include "diagnostico.h"
#include "lectura.h"

#define MAX_MUESTRAS 600
static uint32_t rtt[MAX_MUESTRAS];   // RTT en µs
static uint16_t nRtt = 0;
static uint32_t enviados = 0, ecos = 0;
static int32_t  rssiSuma = 0;
static PaqEco   ultimoEco = {};
static uint32_t ecosMalos = 0;
static uint32_t tStats = 0;

void diagEnviado() { enviados++; }

void diagEco(const Eco &e) {
  if (!valido(e.p, TIPO_ECO)) { ecosMalos++; return; }
  uint32_t d = e.t_rx_us - e.p.t_us;
  if (nRtt < MAX_MUESTRAS) rtt[nRtt++] = d;
  ecos++;
  rssiSuma += e.p.rssi;
  ultimoEco = e.p;
}

void diagTick(bool mandoOk) {
  uint32_t ahora = millis();
  if (ahora - tStats < STATS_MS) return;
  tStats = ahora;

  uint32_t suma = 0, mn = 0, mx = 0, p95 = 0;
  if (nRtt) {
    std::sort(rtt, rtt + nRtt);
    for (uint16_t i = 0; i < nRtt; i++) suma += rtt[i];
    mn = rtt[0]; mx = rtt[nRtt - 1];
    p95 = rtt[(nRtt * 95) / 100 >= nRtt ? nRtt - 1 : (nRtt * 95) / 100];
  }
  uint32_t ackOk, ackFallo, saltados;
  contadoresEnvio(ackOk, ackFallo, saltados);
  float perdida = enviados ? 100.0f * (float)(enviados - min(ecos, enviados)) / enviados : 0;
  // Línea fácil de parsear: STATS ...
  Serial.printf("STATS tasa=%s mando=%d env=%lu eco=%lu perdida=%.1f%% rtt_ms prom=%.2f min=%.2f max=%.2f p95=%.2f "
                "rssi=%.1f ack=%lu sinack=%lu saltados=%lu | lancha: %s%s VDS=%.2fV ID=%.2fA malos=%lu\n",
                NOMBRE_TASA[tasaActual()], mandoOk, (unsigned long)enviados, (unsigned long)ecos, perdida,
                nRtt ? suma / 1000.0f / nRtt : 0, mn / 1000.0f, mx / 1000.0f, p95 / 1000.0f,
                ecos ? (float)rssiSuma / ecos : 0, (unsigned long)ackOk, (unsigned long)ackFallo, (unsigned long)saltados,
                (ultimoEco.estado & E_ARMADO) ? "ARMADO" : "desarmado",
                (ultimoEco.estado & E_FAILSAFE) ? " FAILSAFE" : "",
                ultimoEco.vds_cv / 100.0f, ultimoEco.id_ca / 100.0f, (unsigned long)ecosMalos);
  nRtt = 0; enviados = 0; ecos = 0; rssiSuma = 0;
}

void diagComandos(uint8_t &flags) {
  static char buf[16];
  static uint8_t n = 0;
  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\n' && c != '\r') { if (n < sizeof(buf) - 1) buf[n++] = c; continue; }
    if (!n) continue;
    buf[n] = 0; n = 0;
    int v = atoi(buf + 1);
    switch (buf[0]) {
      case 't': Serial.printf("CMD tasa %s -> %s\n", v < TASA_N ? NOMBRE_TASA[v] : "?", esp_err_to_name(fijarTasa((TasaPhy)v))); break;
      case 'x': Serial.printf("CMD coex %d -> %s\n", v, esp_err_to_name(fijarCoex(v))); break;
      case 'e': if (v) flags |= F_ECO; else flags &= ~F_ECO; Serial.printf("CMD eco %d\n", v); break;
      case 'b': lecturaEscaneo(v); break;
      case '?': imprimirRadio(); break;
    }
  }
}
