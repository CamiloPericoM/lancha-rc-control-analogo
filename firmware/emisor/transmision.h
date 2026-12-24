// transmision.h — MÓDULO 3: ESP-NOW unicast a la LANCHA + recepción de ecos (RTT/telemetría)
#pragma once
#include "protocolo.h"

struct Eco {             // eco recibido, con la hora de llegada
  PaqEco   p;
  uint32_t t_rx_us;
};

bool transmisionIniciar();
bool transmitir(PaqControl &p);       // pone seq, t_us, tasa, crc y envía; false si el anterior sigue en vuelo
bool recibirEco(Eco &e);              // saca un eco de la cola (no bloquea)
void contadoresEnvio(uint32_t &ok, uint32_t &fallo, uint32_t &saltados);  // ACK sí/no y turnos saltados (los pone a 0)

// Ajustes en caliente (para las pruebas). Devuelven el código esp_err_t.
int  fijarTasa(TasaPhy t);
int  fijarCoex(int preferencia);      // ESP_COEX_PREFER_WIFI / _BT / _BALANCE
TasaPhy tasaActual();
void imprimirRadio();                 // estado de la configuración de radio
