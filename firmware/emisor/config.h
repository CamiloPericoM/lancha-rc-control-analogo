// config.h — ajustes del CONTROL (emisor). Compilar con el core esp32-bluepad32.
#pragma once
#include <esp_coexist.h>

#define PERIODO_US           20000  // envío fijo a 50 Hz
#define MIN_ENTRE_ENVIOS_US   4000  // envío inmediato si cambia una entrada, pero no más de 250 Hz
#define ZONA_MUERTA             10  // en escala 0..127: por debajo, el eje vale 0
#define COEX_DEFECTO   ESP_COEX_PREFER_BALANCE  // medido: menor pérdida con el mando conectado (0,3 %)
#define ECO_DEFECTO              0  // 0 en competencia: el eco ocupa aire y con señal débil empeora (prueba de distancia). e1 = pruebas
#define STATS_MS              2000  // cada cuánto se imprimen las estadísticas
#define PIN_LED_MANDO            2  // D2 (LED azul integrado): parpadea = sin mando, fijo = mando conectado
#define CORTAR_ESCANEO_BT        1  // 1 = con el mando conectado, Bluepad32 deja de buscar mandos nuevos
                                    //     (el escaneo BT ocupa la radio y tiraba el 50 % de ESP-NOW)
