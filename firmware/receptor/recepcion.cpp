// recepcion.cpp — radio de la LANCHA
#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>
#include "recepcion.h"
#include "control.h"

static QueueHandle_t cola;
static TasaPhy tasa = TASA_DEFECTO;
static esp_err_t errPs, errProto, errPot, errTasa;
static volatile uint8_t canal = CANAL_WIFI;
int fijarCanal(uint8_t c) {
  esp_err_t e = esp_wifi_set_channel(c, WIFI_SECOND_CHAN_NONE);
  if (e == ESP_OK) canal = c;
  return e;
}
uint8_t canalActual() { return canal; }

// Callback (tarea WiFi): SOLO filtra por MAC/tamaño, copia, guarda millis() y RSSI, y encola.
static void alRecibir(const esp_now_recv_info_t *info, const uint8_t *datos, int len) {
  if (len != sizeof(PaqControl) || memcmp(info->src_addr, MAC_CONTROL, 6) != 0) return;
  Rx r;
  r.t_ms = millis();
  r.t_us = micros();
  r.rssi = info->rx_ctrl ? info->rx_ctrl->rssi : 0;
  memcpy(&r.p, datos, sizeof(PaqControl));
  est.cb++;
  if (xQueueSend(cola, &r, 0) != pdTRUE) est.colaLlena++;
}

bool recepcionIniciar() {
  cola = xQueueCreate(8, sizeof(Rx));
  WiFi.mode(WIFI_STA);   // STA, sin router, sin escaneos
  WiFi.disconnect();
  // MAC fija de la LANCHA: el CONTROL envía unicast a MAC_LANCHA. Si esta placa tiene otra MAC de
  // fábrica, adopta MAC_LANCHA por software. Así cualquier placa puede ser la LANCHA (repuesto)
  // sin regrabar el CONTROL. Solo se puede cambiar con la interfaz detenida.
  uint8_t propia[6];
  esp_wifi_get_mac(WIFI_IF_STA, propia);
  if (memcmp(propia, MAC_LANCHA, 6) != 0) {
    esp_wifi_stop();
    esp_err_t e = esp_wifi_set_mac(WIFI_IF_STA, MAC_LANCHA);
    esp_wifi_start();
    uint8_t ahora[6];
    esp_wifi_get_mac(WIFI_IF_STA, ahora);
    Serial.printf("MAC de fabrica %02X:%02X:%02X:%02X:%02X:%02X -> %s (%s)\n", propia[0], propia[1], propia[2],
                  propia[3], propia[4], propia[5],
                  memcmp(ahora, MAC_LANCHA, 6) == 0 ? "MAC_LANCHA adoptada" : "ERROR: no se pudo cambiar la MAC",
                  esp_err_to_name(e));
  }
  errProto = esp_wifi_set_protocol(WIFI_IF_STA, WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G |
                                                 WIFI_PROTOCOL_11N | WIFI_PROTOCOL_LR);
  fijarCanal(CANAL_WIFI);   // punto de partida; si no oye al CONTROL, control.cpp recorre CANALES
  errPs = esp_wifi_set_ps(WIFI_PS_NONE);          // sin ahorro de energía: radio siempre escuchando
  errPot = esp_wifi_set_max_tx_power(TX_POTENCIA);

  if (esp_now_init() != ESP_OK) return false;
  esp_now_register_recv_cb(alRecibir);
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, MAC_CONTROL, 6);       // unicast al CONTROL (para el eco)
  peer.channel = 0;   // 0 = canal actual: permite saltar de canal sin rehacer el peer
  peer.ifidx = WIFI_IF_STA;
  if (esp_now_add_peer(&peer) != ESP_OK) return false;
  fijarTasa(tasa);
  return true;
}

int fijarTasa(TasaPhy t) {
  static const wifi_phy_rate_t PHY[TASA_N] = {
    WIFI_PHY_RATE_1M_L, WIFI_PHY_RATE_LORA_500K, WIFI_PHY_RATE_LORA_250K, WIFI_PHY_RATE_11M_S, WIFI_PHY_RATE_24M};
  static const wifi_phy_mode_t MODO[TASA_N] = {
    WIFI_PHY_MODE_11B, WIFI_PHY_MODE_LR, WIFI_PHY_MODE_LR, WIFI_PHY_MODE_11B, WIFI_PHY_MODE_11G};
  if (t >= TASA_N) return ESP_ERR_INVALID_ARG;
  esp_now_rate_config_t cfg = {};
  cfg.phymode = MODO[t];
  cfg.rate = PHY[t];
  errTasa = esp_now_set_peer_rate_config(MAC_CONTROL, &cfg);
  if (errTasa == ESP_OK) tasa = t;
  return errTasa;
}

TasaPhy tasaActual() { return tasa; }

bool recibir(Rx &r, uint32_t esperaMs) { return xQueueReceive(cola, &r, pdMS_TO_TICKS(esperaMs)) == pdTRUE; }

bool enviarEco(PaqEco &e) {
  e.magic = PROTO_MAGIC;
  e.tipo = TIPO_ECO;
  sellar(e);
  return esp_now_send(MAC_CONTROL, (const uint8_t *)&e, sizeof(e)) == ESP_OK;
}

void imprimirRadio() {
  int8_t pot = 0;
  esp_wifi_get_max_tx_power(&pot);
  uint8_t prim; wifi_second_chan_t sec;
  esp_wifi_get_channel(&prim, &sec);
  Serial.printf("RADIO canal=%u tasa=%s potencia=%.2f dBm | PS_NONE:%s LR:%s pot:%s tasa:%s | MAC %s\n",
                prim, NOMBRE_TASA[tasa], pot * 0.25f, esp_err_to_name(errPs), esp_err_to_name(errProto),
                esp_err_to_name(errPot), esp_err_to_name(errTasa), WiFi.macAddress().c_str());
}
