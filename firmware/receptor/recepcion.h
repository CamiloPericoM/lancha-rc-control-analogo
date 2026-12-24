// recepcion.h — ESP-NOW de la LANCHA (core arduino-esp32 4.0.0 / ESP-IDF 5.x)
#pragma once
#include "protocolo.h"

struct Rx {
  PaqControl p;
  uint32_t   t_ms;   // millis() al recibir
  uint32_t   t_us;   // micros() al recibir (latencia de ida)
  int8_t     rssi;   // dBm
};

bool recepcionIniciar();
bool recibir(Rx &r, uint32_t esperaMs);   // bloquea hasta un paquete o hasta esperaMs
bool enviarEco(PaqEco &e);                // pone magic/tipo/crc y envía al CONTROL
int  fijarTasa(TasaPhy t);                // misma tasa PHY que use el CONTROL
TasaPhy tasaActual();
int  fijarCanal(uint8_t c);
uint8_t canalActual();
void imprimirRadio();
