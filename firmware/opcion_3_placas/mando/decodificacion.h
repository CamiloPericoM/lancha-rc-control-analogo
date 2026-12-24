// decodificacion.h — MÓDULO 2: EntradaCruda -> campos del PaqControl
#pragma once
#include "lectura.h"
#include "protocolo.h"

// Rellena acel, timon y flags (F_MANDO_OK, F_ARMAR, F_DESARMAR). No toca seq/t_us/tasa/crc.
void decodificar(const EntradaCruda &e, PaqControl &p);
