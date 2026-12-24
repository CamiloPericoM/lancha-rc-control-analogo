// lectura.h — MÓDULO 1: mando EasySMX X05 (modo NS = Switch Pro) por Bluetooth clásico (Bluepad32)
#pragma once
#include <stdint.h>

struct EntradaCruda {
  bool    conectado;  // mando conectado
  bool    a, b;       // botón A (armar) y B (desarmar), por POSICIÓN estilo Xbox: A abajo, B derecha
  bool    menu;       // + (START)
  bool    izq, der;   // flechas izquierda / derecha
  int16_t ly;         // joystick izquierdo Y, -512..511, arriba = positivo
  int16_t rx;         // joystick derecho X, -512..511, derecha = positivo
};

void lecturaIniciar();
// true si cambió algo (datos nuevos o conexión/desconexión)
bool lecturaActualizar(EntradaCruda &e);
void lecturaEscaneo(bool activo);   // buscar mandos nuevos (Bluetooth inquiry) sí/no
