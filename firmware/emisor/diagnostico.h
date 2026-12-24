// diagnostico.h — RTT, pérdida, RSSI y comandos por Serial (modo de prueba siempre disponible)
#pragma once
#include "transmision.h"

void diagEnviado();               // llamar tras cada envío
void diagEco(const Eco &e);       // llamar por cada eco recibido
void diagTick(bool mandoOk);      // imprime estadísticas cada STATS_MS
// Comandos (escribir en el monitor serie y Enter):
//   t0..t4  tasa PHY (0=1M 1=LR500K 2=LR250K 3=11M 4=24M)
//   x0 x1 x2 coexistencia (0=WIFI 1=BT 2=BALANCE)
//   e0 e1   eco/RTT apagado/encendido
//   b0 b1   escaneo BT de mandos nuevos apagado/encendido
//   ?       ver configuración de radio
void diagComandos(uint8_t &flagsEco);
