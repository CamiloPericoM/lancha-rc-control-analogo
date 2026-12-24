// lectura.cpp — MÓDULO 1 (lectura del mando)
#include <Arduino.h>
#include <Bluepad32.h>
#include <uni.h>  // uni_bt_le_set_enabled()
#include "config.h"
#include "lectura.h"

static ControllerPtr ctl = nullptr;

static void alConectar(ControllerPtr c) {
  if (ctl == nullptr) {
    ctl = c;
    ControllerProperties p = c->getProperties();
    Serial.printf("Mando conectado: %s VID=0x%04x PID=0x%04x\n", c->getModelName().c_str(),
                  p.vendor_id, p.product_id);
    if (CORTAR_ESCANEO_BT) lecturaEscaneo(false);  // libera la radio para ESP-NOW
  }
}
static void alDesconectar(ControllerPtr c) {
  if (ctl == c) {
    ctl = nullptr;
    Serial.println("Mando DESCONECTADO");
    lecturaEscaneo(true);   // volver a aceptar el mando
  }
}

void lecturaEscaneo(bool activo) {
  BP32.enableNewBluetoothConnections(activo);
  Serial.println(activo ? "Escaneo BT de mandos nuevos: ON" : "Escaneo BT de mandos nuevos: OFF");
}

void lecturaIniciar() {
  BP32.setup(&alConectar, &alDesconectar);
  // Solo Bluetooth clásico: el X05 en modo NS también anuncia por BLE con otra dirección;
  // ese emparejamiento BLE falla y terminaba desconectando el mando.
  uni_bt_le_set_enabled(false);
  BP32.enableVirtualDevice(false);
  // Se conservan las claves de emparejamiento: tras reiniciar, el mando se reconecta solo.
}

bool lecturaActualizar(EntradaCruda &e) {
  bool hayDatos = BP32.update();
  // La conexión se revisa SIEMPRE: al desconectarse ya no llegan datos.
  if (!ctl || !ctl->isConnected() || !ctl->isGamepad()) {
    bool cambio = e.conectado;
    e = EntradaCruda{};  // todo a cero / neutro
    return cambio;
  }
  if (!hayDatos && e.conectado) return false;

  uint16_t b = ctl->buttons();
  e.conectado = true;
  e.a  = b & BUTTON_A;
  e.b  = b & BUTTON_B;
  e.menu = ctl->miscButtons() & MISC_BUTTON_START;
  uint8_t d = ctl->dpad();
  e.izq = d & DPAD_LEFT;
  e.der = d & DPAD_RIGHT;
  e.ly = -ctl->axisY();   // Bluepad32: arriba es negativo
  e.rx = ctl->axisRX();
  return true;
}
