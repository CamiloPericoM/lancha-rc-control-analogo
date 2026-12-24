// receptor.ino — ESP32 "LANCHA": ESP-NOW -> acelerador (DAC1), timón (DAC2 -> 555), heartbeat, telemetría (OLED)
// Core: arduino-esp32 4.0.0 (ESP-IDF 5.x). FQBN esp32:esp32:esp32
//
// Al arrancar (antes que todo lo demás): DAC25=0 (motor), DAC26=centro (timón), GPIO27 ALTO (heartbeat).
// Para armar: acelerador en 0 + botón A del mando. B desarma. Al perder el enlace se desarma.
// Calibrar timón: desarmado, mantener + 2 s; joystick derecho / flechas; A guarda; B cancela.
// Calibrar por Serial (115200): s<valor>, si / sc / sd, s?, sr, sx.
#include <Arduino.h>
#include "pines.h"
#include "recepcion.h"
#include "control.h"
#include "telemetria.h"
#include "timon.h"

void setup() {
  controlPinesSeguros();          // 1) dacWrite(25,0); dacWrite(26,SERVO_DAC_CENTRO); GPIO27 OUTPUT HIGH
  Serial.begin(115200);
  Serial.println();
  Serial.println("LANCHA - ESP-NOW unicast, failsafe 300 ms, timon por DAC2, heartbeat GPIO27");
  timonCargar();                  // 2) calibración guardada del timón (NVS) -> centro real
  if (!recepcionIniciar()) Serial.println("ERROR: no arrancó ESP-NOW (queda en failsafe)");
  imprimirRadio();
  controlIniciarTarea();          // núcleo 1, prioridad 10
  telemetriaIniciarTarea();       // núcleo 0, prioridad 1
}

void loop() {
  vTaskDelete(nullptr);           // todo corre en tareas; el loop de Arduino no se usa
}
