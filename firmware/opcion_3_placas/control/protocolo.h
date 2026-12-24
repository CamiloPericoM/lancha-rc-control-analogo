// protocolo.h — COMÚN a CONTROL (emisor) y LANCHA (receptor). Debe ser idéntico en ambos.
#pragma once
#include <stdint.h>
#include <stddef.h>

// ---------------- Radio ----------------
#define CANAL_WIFI     6      // canal por defecto (si el escaneo falla, y el del CONTROL de 1 placa)
// La CONTROL-RADIO escanea al arrancar y elige el más libre de estos; la LANCHA los recorre hasta oírla.
static const uint8_t CANALES[] = {1, 6, 11};
#define N_CANALES (sizeof(CANALES) / sizeof(CANALES[0]))
#define TX_POTENCIA    84     // esp_wifi_set_max_tx_power: unidades de 0.25 dBm -> 84 = 21 dBm (máx.)

// MAC (STA) que cada placa adopta por software. Son direcciones de ejemplo (administradas localmente):
// no hay que cambiarlas al reemplazar una placa, pero deben ser iguales en todas las carpetas.
static const uint8_t MAC_CONTROL[6] = {0x02, 0x4C, 0x41, 0x4E, 0x43, 0x01};
static const uint8_t MAC_LANCHA[6]  = {0x02, 0x4C, 0x41, 0x4E, 0x43, 0x02};

// Tasa PHY de ESP-NOW (índice viaja en cada paquete, así la LANCHA contesta a la misma tasa)
enum TasaPhy : uint8_t {
  TASA_1M = 0,      // 802.11b 1 Mbps (valor por defecto de ESP-NOW)
  TASA_LR_500K,     // Long Range Espressif 500 kbps
  TASA_LR_250K,     // Long Range Espressif 250 kbps (máximo alcance)
  TASA_11M,         // 802.11b 11 Mbps (menos tiempo en el aire)
  TASA_24M,         // 802.11g 24 Mbps OFDM
  TASA_N
};
static const char *const NOMBRE_TASA[TASA_N] = {"1M", "LR500K", "LR250K", "11M", "24M"};
#define TASA_DEFECTO   TASA_1M   // se ajusta tras las mediciones

// ---------------- Paquetes ----------------
#define PROTO_MAGIC   0xB7
#define TIPO_CONTROL  0x01   // CONTROL -> LANCHA
#define TIPO_ECO      0x02   // LANCHA  -> CONTROL

// flags de PaqControl
#define F_MANDO_OK  0x01   // el mando Bluetooth está conectado al CONTROL
#define F_ARMAR     0x02   // botón de armado presionado (A)
#define F_DESARMAR  0x04   // botón de desarme presionado (B)
#define F_ECO       0x08   // pedir eco (medición de RTT + telemetría)
#define F_MENU      0x10   // botón + (START): mantener 2 s desarmado = entrar a calibración del timón
#define F_IZQ       0x20   // flecha izquierda (ajuste fino -1 en calibración)
#define F_DER       0x40   // flecha derecha   (ajuste fino +1 en calibración)
#define F_BOTONES   (F_MANDO_OK | F_ARMAR | F_DESARMAR | F_MENU | F_IZQ | F_DER)

struct __attribute__((packed)) PaqControl {
  uint8_t  magic;      // PROTO_MAGIC
  uint8_t  tipo;       // TIPO_CONTROL
  uint16_t seq;        // número de secuencia
  uint32_t t_us;       // micros() del CONTROL al enviar (para RTT)
  uint8_t  acel;       // acelerador 0..255 (-> DAC 0..3.3 V)
  int8_t   timon;      // timón -127..127 (-> servo 1..2 ms)
  uint8_t  flags;      // F_*
  uint8_t  tasa;       // TasaPhy usada por el CONTROL
  uint8_t  crc;        // CRC-8 de todos los bytes anteriores
};                      // 13 bytes

// flags de estado en PaqEco
#define E_ARMADO    0x01
#define E_FAILSAFE  0x02

struct __attribute__((packed)) PaqEco {
  uint8_t  magic;      // PROTO_MAGIC
  uint8_t  tipo;       // TIPO_ECO
  uint16_t seq;        // seq del paquete que se contesta
  uint32_t t_us;       // t_us devuelto tal cual
  int8_t   rssi;       // RSSI (dBm) con que la LANCHA recibió ese paquete
  uint8_t  estado;     // E_*
  uint16_t vds_cv;     // VDS en centivoltios
  uint16_t id_ca;      // ID en centiamperios
  uint8_t  crc;
};                      // 15 bytes

// CRC-8 (polinomio 0x07)
static inline uint8_t crc8(const uint8_t *d, size_t n) {
  uint8_t c = 0;
  while (n--) {
    c ^= *d++;
    for (int i = 0; i < 8; i++) c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0x07) : (uint8_t)(c << 1);
  }
  return c;
}
template <typename T> static inline void sellar(T &p) { p.crc = crc8((const uint8_t *)&p, sizeof(T) - 1); }
template <typename T> static inline bool valido(const T &p, uint8_t tipo) {
  return p.magic == PROTO_MAGIC && p.tipo == tipo && p.crc == crc8((const uint8_t *)&p, sizeof(T) - 1);
}
