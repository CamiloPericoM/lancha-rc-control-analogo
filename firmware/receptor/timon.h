// timon.h — timón por DAC2 (GPIO26 -> CONT del 555 monoestable), calibración y memoria (NVS)
#pragma once
#include <stdint.h>

struct CalTimon { uint8_t izq, centro, der; };

// --- Arranque ---
void timonArranqueSeguro();   // dacWrite(26, SERVO_DAC_CENTRO). Va al principio de setup().
void timonCargar();           // lee la calibración guardada y centra con ella (después del arranque seguro)

// --- Uso normal (lo llama SOLO la tarea de control) ---
void timonDesdeMando(int8_t t);   // -127..127 -> DAC por tramos IZQ..CENTRO..DER (limitado)
void timonCentro();
void timonServicioControl();      // aplica el valor del modo Serial si está activo (cada vuelta)

// --- Calibración con el mando ---
// Llamar con cada paquete válido con el mando conectado. Devuelve true mientras esté calibrando:
// en ese caso el control debe dejar el motor a 0, sin heartbeat y desarmado.
bool calProcesar(uint8_t flags, int8_t timon, bool armado, uint32_t ahora);
void calCancelar(const char *motivo);   // p. ej. al perder el enlace

// --- Calibración por el monitor serie (respaldo) ---
// s<valor> fija el DAC del timón y fuerza el motor a 0 | si / sc / sd guardan el valor como IZQ / CENTRO / DER
// s? muestra | sr vuelve a fábrica | sx sale
void timonComandoSerial(const char *linea);   // tarea de telemetría
bool timonModoSerial();
void timonServicioTelemetria();               // tarea de telemetría: guarda en NVS si hay cambios

// --- Para la pantalla y el Serial ---
uint8_t timonDacActual();
CalTimon timonCal();
uint8_t calPaso();             // 0 = no calibrando; 1 CENTRO, 2 IZQUIERDA, 3 DERECHA
const char *calMensaje();      // mensaje temporal ("CAL OK", "CAL ERROR"...) o nullptr
