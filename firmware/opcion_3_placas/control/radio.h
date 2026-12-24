// radio.h — ESP-NOW de la CONTROL-RADIO (core arduino-esp32 4.0.0 / ESP-IDF 5.x, sin Bluetooth)
#pragma once
#include "protocolo.h"

struct Eco { PaqEco p; uint32_t t_rx_us; int8_t rssi; };

bool radioIniciar();
bool radioEnviar(PaqControl &p);   // un solo paquete en vuelo; false si el anterior sigue reintentando
bool radioEco(Eco &e);             // saca un eco de la cola (no bloquea)
void radioContadores(uint32_t &ok, uint32_t &fallo, uint32_t &saltados);
int  radioTasa(TasaPhy t);
TasaPhy radioTasaActual();
void radioImprimir();
uint8_t radioEscanear();          // devuelve el canal más libre de CANALES (bloquea ~1,7 s)
int  radioCanal(uint8_t c);
uint8_t radioCanalActual();
