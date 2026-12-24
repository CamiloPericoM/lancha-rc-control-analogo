// emisor.ino — ESP32 "CONTROL": mando Bluetooth -> ESP-NOW unicast a la LANCHA
// Core: esp32-bluepad32 4.1.0 (arduino-esp32 2.0.17 / ESP-IDF 4.4). FQBN esp32-bluepad32:esp32:esp32
//
// Mando EasySMX X05 con interruptor en NS:
//   Joystick izq. arriba = acelerador | Joystick der. X = timón | A = armar (con acelerador en 0) | B = desarmar
//
// Envío: fijo a 50 Hz + inmediato si cambia una entrada (máx. 250 Hz).
// Si el mando se desconecta se siguen enviando paquetes con acelerador 0 y sin F_MANDO_OK:
// la LANCHA desarma de inmediato y corta el heartbeat.
#include <Arduino.h>
#include "config.h"
#include "lectura.h"
#include "decodificacion.h"
#include "transmision.h"
#include "diagnostico.h"

static EntradaCruda entrada = {};
static PaqControl paq = {};
static uint32_t tEnvio = 0;
static uint8_t ultAcel = 0, ultFlags = 0;
static int8_t ultTimon = 0;

void setup() {
  pinMode(PIN_LED_MANDO, OUTPUT);
  digitalWrite(PIN_LED_MANDO, LOW);
  Serial.begin(115200);
  delay(200);
  Serial.println("\nCONTROL (lancha) - ESP-NOW unicast + Bluepad32");
  lecturaIniciar();
  if (!transmisionIniciar()) {
    Serial.println("ERROR: no arrancó ESP-NOW");
    while (true) delay(1000);
  }
  paq.flags = ECO_DEFECTO ? F_ECO : 0;
  imprimirRadio();
}

void loop() {
  if (lecturaActualizar(entrada)) decodificar(entrada, paq);   // 1) lectura + 2) decodificación

  uint32_t ahora = micros();
  bool cambio = paq.acel != ultAcel || paq.timon != ultTimon ||
                (paq.flags & ~F_ECO) != (ultFlags & ~F_ECO);
  if ((cambio && ahora - tEnvio >= MIN_ENTRE_ENVIOS_US) || ahora - tEnvio >= PERIODO_US) {
    if (transmitir(paq)) {                                      // 3) transmisión
      tEnvio = ahora;
      ultAcel = paq.acel; ultTimon = paq.timon; ultFlags = paq.flags;
      diagEnviado();
    }  // si el anterior sigue en vuelo, se reintenta en la próxima vuelta con el dato más nuevo
  }

  Eco e;
  while (recibirEco(e)) diagEco(e);
  diagTick(entrada.conectado);
  // LED D2: fijo con el mando conectado; parpadeo (2 Hz) mientras no lo está
  digitalWrite(PIN_LED_MANDO, entrada.conectado ? HIGH : (millis() / 250) % 2);
  diagComandos(paq.flags);
  vTaskDelay(1);  // 1 ms: deja correr a las otras tareas sin perder reactividad
}
