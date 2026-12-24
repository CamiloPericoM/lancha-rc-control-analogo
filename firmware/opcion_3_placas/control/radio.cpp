// radio.cpp — ESP-NOW unicast a la LANCHA, PS_NONE, LR habilitado, potencia máxima.
#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>
#include "radio.h"

static QueueHandle_t colaEcos;
static uint16_t seq = 0;
static TasaPhy tasa = TASA_DEFECTO;
static esp_err_t errPs, errProto, errPot, errTasa;
static volatile uint32_t envOk = 0, envFallo = 0, envSaltados = 0;
static volatile bool enVuelo = false;
static volatile uint32_t tVuelo = 0;
#define VUELO_MAX_US 60000

// Callbacks en la tarea WiFi: solo cuentan / copian.
static void alEnviar(const esp_now_send_info_t *, esp_now_send_status_t st) {
  if (st == ESP_NOW_SEND_SUCCESS) envOk++; else envFallo++;
  enVuelo = false;
}
static void alRecibir(const esp_now_recv_info_t *info, const uint8_t *d, int len) {
  if (len != sizeof(PaqEco) || memcmp(info->src_addr, MAC_LANCHA, 6) != 0) return;
  Eco e;
  e.t_rx_us = micros();
  e.rssi = info->rx_ctrl ? info->rx_ctrl->rssi : 0;
  memcpy(&e.p, d, sizeof(PaqEco));
  xQueueSend(colaEcos, &e, 0);
}

static uint8_t canal = CANAL_WIFI;

// Escaneo: puntúa los canales 1/6/11 sumando la potencia de cada red (mW, desde su RSSI) ponderada
// por el solape espectral (canales a menos de 5 de distancia se pisan). Elige el de menor puntaje.
// Bloquea ~1,7 s: solo al arrancar o con el comando 's'.
uint8_t radioEscanear() {
  int n = WiFi.scanNetworks(false, true, false, 120);
  double punt[N_CANALES] = {0};
  Serial.printf("ESCANEO: %d redes\n", n < 0 ? 0 : n);
  for (int i = 0; i < n; i++) {
    int ch = WiFi.channel(i), rssi = WiFi.RSSI(i);
    double mw = pow(10.0, rssi / 10.0);
    for (unsigned c = 0; c < N_CANALES; c++) {
      int d = abs(ch - CANALES[c]);
      if (d < 5) punt[c] += mw * (1.0 - d / 5.0);
    }
    Serial.printf("  ch%2d %4d dBm\n", ch, rssi);
  }
  WiFi.scanDelete();
  unsigned mejor = 0;
  for (unsigned c = 0; c < N_CANALES; c++) {
    Serial.printf("  canal %2u: interferencia %.1f dBm-equiv\n", CANALES[c], punt[c] > 0 ? 10 * log10(punt[c]) : -100.0);
    if (punt[c] < punt[mejor]) mejor = c;
  }
  if (n <= 0) return CANAL_WIFI;
  return CANALES[mejor];
}

int radioCanal(uint8_t c) {
  esp_err_t e = esp_wifi_set_channel(c, WIFI_SECOND_CHAN_NONE);
  if (e == ESP_OK) canal = c;
  return e;
}
uint8_t radioCanalActual() { return canal; }

bool radioIniciar() {
  colaEcos = xQueueCreate(16, sizeof(Eco));
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  // MAC fija: la LANCHA solo acepta paquetes de MAC_CONTROL. Si esta placa tiene otra MAC de fábrica,
  // adopta MAC_CONTROL por software (igual que emisor/), así no hay que regrabar la LANCHA.
  {
    uint8_t propia[6], ahora[6];
    esp_wifi_get_mac(WIFI_IF_STA, propia);
    if (memcmp(propia, MAC_CONTROL, 6) != 0) {
      esp_wifi_stop();
      esp_err_t e = esp_wifi_set_mac(WIFI_IF_STA, MAC_CONTROL);
      esp_wifi_start();
      esp_wifi_get_mac(WIFI_IF_STA, ahora);
      Serial.printf("MAC de fabrica %02X:%02X:%02X:%02X:%02X:%02X -> %s (%s)\n", propia[0], propia[1], propia[2],
                    propia[3], propia[4], propia[5],
                    memcmp(ahora, MAC_CONTROL, 6) == 0 ? "MAC_CONTROL adoptada" : "ERROR: no se pudo cambiar la MAC",
                    esp_err_to_name(e));
    }
  }
  errProto = esp_wifi_set_protocol(WIFI_IF_STA, WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G |
                                                 WIFI_PROTOCOL_11N | WIFI_PROTOCOL_LR);
  errPs = esp_wifi_set_ps(WIFI_PS_NONE);          // ahora sí: no hay Bluetooth en esta placa
  radioCanal(radioEscanear());                    // canal más libre (la LANCHA lo encuentra sola)
  errPot = esp_wifi_set_max_tx_power(TX_POTENCIA);
  if (esp_now_init() != ESP_OK) return false;
  esp_now_register_send_cb(alEnviar);
  esp_now_register_recv_cb(alRecibir);
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, MAC_LANCHA, 6);
  peer.channel = 0;   // 0 = canal actual: permite cambiar de canal sin rehacer el peer
  peer.ifidx = WIFI_IF_STA;
  if (esp_now_add_peer(&peer) != ESP_OK) return false;
  radioTasa(tasa);
  return true;
}

int radioTasa(TasaPhy t) {
  static const wifi_phy_rate_t PHY[TASA_N] = {
    WIFI_PHY_RATE_1M_L, WIFI_PHY_RATE_LORA_500K, WIFI_PHY_RATE_LORA_250K, WIFI_PHY_RATE_11M_S, WIFI_PHY_RATE_24M};
  static const wifi_phy_mode_t MODO[TASA_N] = {
    WIFI_PHY_MODE_11B, WIFI_PHY_MODE_LR, WIFI_PHY_MODE_LR, WIFI_PHY_MODE_11B, WIFI_PHY_MODE_11G};
  if (t >= TASA_N) return ESP_ERR_INVALID_ARG;
  esp_now_rate_config_t cfg = {};
  cfg.phymode = MODO[t];
  cfg.rate = PHY[t];
  errTasa = esp_now_set_peer_rate_config(MAC_LANCHA, &cfg);
  if (errTasa == ESP_OK) tasa = t;
  return errTasa;
}
TasaPhy radioTasaActual() { return tasa; }

bool radioEnviar(PaqControl &p) {
  if (enVuelo && micros() - tVuelo < VUELO_MAX_US) { envSaltados++; return false; }
  p.magic = PROTO_MAGIC;
  p.tipo = TIPO_CONTROL;
  p.seq = seq++;
  p.tasa = tasa;
  p.t_us = micros();
  sellar(p);
  enVuelo = true;
  tVuelo = micros();
  if (esp_now_send(MAC_LANCHA, (const uint8_t *)&p, sizeof(p)) != ESP_OK) { enVuelo = false; return false; }
  return true;
}

bool radioEco(Eco &e) { return xQueueReceive(colaEcos, &e, 0) == pdTRUE; }

void radioContadores(uint32_t &ok, uint32_t &fallo, uint32_t &saltados) {
  ok = envOk; fallo = envFallo; saltados = envSaltados; envOk = envFallo = envSaltados = 0;
}

void radioImprimir() {
  int8_t pot = 0;
  esp_wifi_get_max_tx_power(&pot);
  uint8_t prim; wifi_second_chan_t sec;
  esp_wifi_get_channel(&prim, &sec);
  Serial.printf("RADIO canal=%u (elegido %u) tasa=%s potencia=%.2f dBm | PS_NONE:%s LR:%s pot:%s tasa:%s | MAC %s\n",
                prim, canal, NOMBRE_TASA[tasa], pot * 0.25f, esp_err_to_name(errPs), esp_err_to_name(errProto),
                esp_err_to_name(errPot), esp_err_to_name(errTasa), WiFi.macAddress().c_str());
}
