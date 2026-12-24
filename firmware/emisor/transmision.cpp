// transmision.cpp — MÓDULO 3 (transmisión). API de ESP-IDF 4.4 (core esp32-bluepad32 = arduino-esp32 2.0.17).
#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>
#include <esp_coexist.h>
#include "config.h"
#include "transmision.h"

static QueueHandle_t colaEcos;
static uint16_t seq = 0;
static TasaPhy tasa = TASA_DEFECTO;
static int coex = COEX_DEFECTO;
static esp_err_t errPs = ESP_OK, errProto = ESP_OK, errPot = ESP_OK, errCoex = ESP_OK, errTasa = ESP_OK;

static const wifi_phy_rate_t PHY[TASA_N] = {
  WIFI_PHY_RATE_1M_L, WIFI_PHY_RATE_LORA_500K, WIFI_PHY_RATE_LORA_250K,
  WIFI_PHY_RATE_11M_S, WIFI_PHY_RATE_24M,
};

static volatile uint32_t envOk = 0, envFallo = 0, envSaltados = 0;
// Un solo paquete "en vuelo": con señal débil los reintentos MAC acumulaban cola y llegaban
// comandos de 1-2 s de antigüedad. Si el anterior no terminó, no se encola otro: se reintenta en
// la siguiente vuelta del loop (1 ms) con el dato más nuevo.
static volatile bool enVuelo = false;
static volatile uint32_t tVuelo = 0;
#define VUELO_MAX_US 60000   // por si se pierde el callback: liberar tras 60 ms
// Resultado del envío unicast (ACK de la LANCHA tras los reintentos MAC). Solo cuenta.
static void alEnviar(const uint8_t *mac, esp_now_send_status_t st) {
  if (st == ESP_NOW_SEND_SUCCESS) envOk++; else envFallo++;
  enVuelo = false;
}
void contadoresEnvio(uint32_t &ok, uint32_t &fallo, uint32_t &saltados) {
  ok = envOk; fallo = envFallo; saltados = envSaltados; envOk = envFallo = envSaltados = 0;
}

// Callback en la tarea WiFi: SOLO copia y encola. Nada de Serial ni delay.
static void alRecibir(const uint8_t *mac, const uint8_t *datos, int len) {
  if (len != sizeof(PaqEco) || memcmp(mac, MAC_LANCHA, 6) != 0) return;
  Eco e;
  e.t_rx_us = micros();
  memcpy(&e.p, datos, sizeof(PaqEco));
  xQueueSend(colaEcos, &e, 0);
}

bool transmisionIniciar() {
  colaEcos = xQueueCreate(16, sizeof(Eco));

  WiFi.mode(WIFI_STA);            // STA sin conectarse a ningún router, sin escaneos
  WiFi.disconnect();
  // MAC fija del CONTROL: la LANCHA solo acepta paquetes de MAC_CONTROL. Si esta placa tiene otra MAC
  // de fábrica, adopta MAC_CONTROL por software (cualquier placa puede ser el CONTROL de repuesto).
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
  // b/g/n + Long Range: así puede recibir/enviar tanto tramas normales como LR.
  errProto = esp_wifi_set_protocol(WIFI_IF_STA, WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G |
                                                 WIFI_PROTOCOL_11N | WIFI_PROTOCOL_LR);
  esp_wifi_set_channel(CANAL_WIFI, WIFI_SECOND_CHAN_NONE);
  // Con Bluetooth activo, ESP-IDF EXIGE modem sleep: WIFI_PS_NONE provoca abort() y reinicio en bucle
  // ("Should enable WiFi modem sleep when both WiFi and Bluetooth are enabled"). Se usa el mínimo.
  // (En la LANCHA, sin BT, sí se usa WIFI_PS_NONE.)
  errPs = esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
  errPot = esp_wifi_set_max_tx_power(TX_POTENCIA);
  errCoex = esp_coex_preference_set((esp_coex_prefer_t)coex);

  if (esp_now_init() != ESP_OK) return false;
  esp_now_register_recv_cb(alRecibir);
  esp_now_register_send_cb(alEnviar);

  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, MAC_LANCHA, 6);  // UNICAST: con ACK y reintentos a nivel MAC
  peer.channel = CANAL_WIFI;
  peer.ifidx = WIFI_IF_STA;
  peer.encrypt = false;
  if (esp_now_add_peer(&peer) != ESP_OK) return false;
  fijarTasa(tasa);
  return true;
}

int fijarTasa(TasaPhy t) {
  if (t >= TASA_N) return ESP_ERR_INVALID_ARG;
  errTasa = esp_wifi_config_espnow_rate(WIFI_IF_STA, PHY[t]);
  if (errTasa == ESP_OK) tasa = t;
  return errTasa;
}

int fijarCoex(int pref) {
  errCoex = esp_coex_preference_set((esp_coex_prefer_t)pref);
  if (errCoex == ESP_OK) coex = pref;
  return errCoex;
}

TasaPhy tasaActual() { return tasa; }

bool transmitir(PaqControl &p) {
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

bool recibirEco(Eco &e) { return xQueueReceive(colaEcos, &e, 0) == pdTRUE; }

void imprimirRadio() {
  int8_t pot = 0;
  esp_wifi_get_max_tx_power(&pot);
  uint8_t prim; wifi_second_chan_t sec;
  esp_wifi_get_channel(&prim, &sec);
  static const char *coexN[] = {"WIFI", "BT", "BALANCE"};
  Serial.printf("RADIO canal=%u tasa=%s potencia=%.2f dBm coex=%s | PS_MIN_MODEM:%s LR:%s pot:%s coex:%s tasa:%s\n",
                prim, NOMBRE_TASA[tasa], pot * 0.25f, coex < 3 ? coexN[coex] : "?",
                esp_err_to_name(errPs), esp_err_to_name(errProto), esp_err_to_name(errPot),
                esp_err_to_name(errCoex), esp_err_to_name(errTasa));
}
