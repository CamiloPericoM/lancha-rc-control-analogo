// control.h — seguridad + actuadores de la LANCHA (tarea de alta prioridad, núcleo 1)
#pragma once
#include <stdint.h>

struct EstadoLancha {          // lo escribe la tarea de control, lo lee la de telemetría
  volatile bool     armado;
  volatile bool     failsafe;
  volatile uint8_t  acel;      // acelerador recibido 0..255 (0 si no está armado)
  volatile uint8_t  pct;       // acelerador 0..100 %
  volatile uint8_t  dac;       // valor escrito en el DAC (0 o DAC_MIN..DAC_MAX)
  volatile uint32_t pulsos;    // pulsos de heartbeat generados
  volatile int8_t   timon;
  volatile uint32_t rx, perdidos, malos, sinMando;
  volatile int32_t  rssiSuma;
  volatile uint32_t rssiN;
  volatile uint16_t vds_cv, id_ca;  // los escribe telemetría, se mandan en el eco
  volatile uint32_t cb, colaLlena, duplicados, viejos;  // diagnóstico: callbacks de radio y descartes por cola llena
  volatile uint32_t procMaxUs;      // diagnóstico: peor tiempo de procesar() en µs
  volatile uint32_t idaP95Us, idaMaxUs, idaN;
  volatile uint32_t tValidoMs;
  volatile uint32_t saltosCanal;
  volatile uint32_t tOidoMs;        // último paquete del CONTROL (con o sin mando)
  volatile bool     mandoOk;        // F_MANDO_OK del último paquete      // millis() del último paquete válido (para la OLED)  // variación de la latencia de IDA (sobre el mínimo), ventana de 2 s
};
extern EstadoLancha est;

void controlPinesSeguros();   // PRIMERA línea de setup(): DAC25=0, DAC26=timón centro, GPIO27 ALTO
void controlIniciarTarea();
