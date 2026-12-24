// mando.ino — ESP32 "CONTROL-MANDO": mando EasySMX X05 (modo NS) por Bluetooth -> UART a la RADIO.
// Core: esp32-bluepad32 4.1.0. FQBN esp32-bluepad32:esp32:esp32. NO usa WiFi: la radio es solo para BT.
//
// Mando: joystick izq. arriba = acelerador | joystick der. X = timón | A = armar | B = desarmar
// Envía una TramaMando en cuanto cambia una entrada y, como latido, cada PUENTE_PERIODO_MS.
#include <Arduino.h>
#include "config.h"
#include "lectura.h"
#include "decodificacion.h"
#include "puente.h"

static EntradaCruda entrada = {};
static PaqControl paq = {};      // se reutiliza decodificar() (acel, timon, flags)
static uint8_t seq = 0;
static uint32_t tTrama = 0;
static uint8_t ultAcel = 0, ultFlags = 0;
static int8_t ultTimon = 0;

static void enviarTrama() {
  TramaMando t;
  t.s1 = PUENTE_S1; t.s2 = PUENTE_S2;
  t.acel = paq.acel; t.timon = paq.timon; t.flags = paq.flags & F_BOTONES;
  t.seq = seq++;
  t.crc = crc8((const uint8_t *)&t, sizeof(t) - 1);
  Serial2.write((const uint8_t *)&t, sizeof(t));
}

void setup() {
  pinMode(PIN_LED_MANDO, OUTPUT);
  Serial.begin(115200);
  Serial2.begin(PUENTE_BAUD, SERIAL_8N1, -1, PUENTE_TX_MANDO);   // solo TX
  delay(200);
  Serial.println("\nCONTROL-MANDO: Bluetooth (Bluepad32) -> UART 921600 en GPIO17");
  lecturaIniciar();
}

void loop() {
  if (lecturaActualizar(entrada)) decodificar(entrada, paq);
  uint32_t ahora = millis();
  bool cambio = paq.acel != ultAcel || paq.timon != ultTimon || paq.flags != ultFlags;
  if (cambio || ahora - tTrama >= PUENTE_PERIODO_MS) {
    enviarTrama();
    tTrama = ahora;
    ultAcel = paq.acel; ultTimon = paq.timon; ultFlags = paq.flags;
  }
  digitalWrite(PIN_LED_MANDO, entrada.conectado ? HIGH : (ahora / 250) % 2);
  vTaskDelay(1);
}
