// puente.h — enlace UART entre CONTROL-MANDO (Bluetooth) y CONTROL-RADIO (ESP-NOW). Idéntico en ambos.
//
// Cableado (solo 2 cables + alimentación común):
//   MANDO GPIO17 (TX2)  ->  RADIO GPIO16 (RX2)
//   MANDO GND           ->  RADIO GND
//
// Así cada radio del ESP32 hace UNA sola cosa: la del MANDO solo Bluetooth, la de la RADIO solo
// WiFi/ESP-NOW. Se elimina la coexistencia BT/WiFi (5-25 ms de espera) y la RADIO puede usar
// WIFI_PS_NONE.
#pragma once
#include <stdint.h>
#include "protocolo.h"

#define PUENTE_BAUD        921600
#define PUENTE_TX_MANDO    17    // MANDO transmite por aquí
#define PUENTE_RX_RADIO    16    // RADIO recibe por aquí
#define PUENTE_PERIODO_MS  10    // MANDO: trama cada 10 ms aunque no cambie nada (latido)
#define PUENTE_TIMEOUT_MS  100   // RADIO: sin tramas en este tiempo -> mando caído (acelerador 0, desarmar)

#define PUENTE_S1 0xA5
#define PUENTE_S2 0x5A

struct __attribute__((packed)) TramaMando {
  uint8_t s1, s2;   // PUENTE_S1, PUENTE_S2
  uint8_t acel;     // 0..255
  int8_t  timon;    // -127..127
  uint8_t flags;    // F_MANDO_OK | F_ARMAR | F_DESARMAR (de protocolo.h)
  uint8_t seq;
  uint8_t crc;      // crc8 de los bytes anteriores
};                  // 7 bytes = 76 µs a 921600 baud
