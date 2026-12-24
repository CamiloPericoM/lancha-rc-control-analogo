# Informe del enlace — lancha RC (6 dic 2026)

> Pruebas del 6 de diciembre de 2026, con las placas en la mesa. Después cambiaron algunos pines: el pulso de seguridad pasó de GPIO26 a **GPIO27** y dura 1 ms, y el timón pasó a **GPIO26** con dos 555. Los pines finales están en la [guía de construcción](Construccion.md).


## Arquitectura y versiones

| Placa | Rol | Core | Por qué |
|---|---|---|---|
| ESP32 DevKit V1 | **CONTROL** (`emisor/`) | `esp32-bluepad32:esp32` 4.1.0 = arduino-esp32 **2.0.17 / ESP-IDF 4.4** | Bluepad32 solo se distribuye así; necesario para el mando por Bluetooth clásico. |
| ESP32 DevKit V1 | **LANCHA** (`receptor/`) | `esp32:esp32` **4.0.0** (ESP-IDF 5.x) | El más nuevo instalado: RSSI por paquete (`esp_now_recv_info`) y tasa por peer (`esp_now_set_peer_rate_config`). |

Los dos son compatibles en el aire (ESP-NOW v1, payload < 250 B).

Mando EasySMX X05 con interruptor en **NS** (Switch Pro, BR/EDR). Joystick izq. arriba = acelerador, joystick der. X = timón, **A = armar** (solo con acelerador en 0), **B = desarmar**.

## Configuración elegida

| Ajuste | Valor | Nota |
|---|---|---|
| Canal | 6 fijo en ambos | `CANAL_WIFI` en `protocolo.h` (idéntico en las dos carpetas) |
| Modo WiFi | STA, sin router, sin escaneos | |
| Protocolo | b/g/n + **LR** activado en ambos | permite pasar a LR en caliente |
| Tasa PHY | **1 Mbps** | LR añade latencia sin ganancia útil en 25 m (ver tabla) |
| Potencia | `esp_wifi_set_max_tx_power(84)` → el driver lo limita a **18 dBm** (máx. regulatorio del país por defecto) | |
| Ahorro de energía | LANCHA: `WIFI_PS_NONE` · CONTROL: `WIFI_PS_MIN_MODEM` | ver "Puntos que no aplican" |
| Coexistencia (CONTROL) | `ESP_COEX_PREFER_BALANCE` | menor pérdida medida con el mando |
| ESP-NOW | **unicast** con MAC fija (ACK + reintentos MAC) | |
| Envío | 50 Hz fijo + inmediato si cambia una entrada (máx. 250 Hz) | |
| Paquete | 13 B packed: seq, t_us, acel, timón, flags, tasa, CRC-8 | |
| Failsafe | 300 ms → DAC 0, sin heartbeat, servo centro, desarmado | sin rearranque automático |
| Heartbeat | pulso BAJO de 100 µs por paquete válido (GPIO26, reposo ALTO) | |

## Resultados medidos (placas a ~30 cm, 6 s por configuración ≈ 300 paquetes)

"Ida extra" = retraso de cada paquete CONTROL→LANCHA respecto al más rápido de la ventana (no necesita relojes sincronizados). Es la latencia que mueve la lancha. El RTT incluye además la vuelta (eco), que llega tarde al CONTROL por el modem sleep obligatorio.

### Sin mando conectado

| Tasa | Coex | Pérdida i+v | RTT prom | RTT p95 | RTT máx | RSSI |
|---|---|---|---|---|---|---|
| 1M | WIFI | 0 % | 2,97 ms | 7,6 ms | 15,7 ms | −56 dBm |
| 1M | BALANCE | 0 % | 2,62 ms | 5,3 ms | 10,3 ms | −59 dBm |
| 1M | BT | 0 % | 2,47 ms | 4,4 ms | 10,5 ms | −57 dBm |
| LR 500K | WIFI | 0 % | 5,34 ms | 12,4 ms | 23,0 ms | −57 dBm |
| LR 250K | WIFI | 0 % | 7,92 ms | 18,0 ms | 35,0 ms | −57 dBm |
| 11M | WIFI | **38 %** | 9,16 ms | 36,9 ms | 58,5 ms | −57 dBm |
| 24M | WIFI | 7 % | 2,64 ms | 8,6 ms | 17,2 ms | −60 dBm |

### Con el mando conectado (condición real)

| Tasa | Coex | Eco | Pérdida subida | Ida extra p95 | Ida extra máx | RTT prom | RTT p95 | RSSI |
|---|---|---|---|---|---|---|---|---|
| 1M | WIFI | sí | 0,6 % | 24,5 ms | 45,0 ms | 8,2 ms | 34,6 ms | −57 dBm |
| **1M** | **BALANCE** | sí | **0,3 %** | **23,7 ms** | **43,4 ms** | 7,7 ms | 34,5 ms | −57 dBm |
| 1M | BT | sí | 0,3 % | 30,2 ms | 50,0 ms | 6,7 ms | 33,0 ms | −57 dBm |
| LR 500K | BALANCE | sí | 0 % | 38,0 ms | 55,7 ms | 13,7 ms | 59,6 ms | −57 dBm |
| LR 500K | WIFI | sí | 0 % | 21,0 ms | 57,7 ms | 11,3 ms | 55,3 ms | −57 dBm |
| 1M | BALANCE | no | 1,0 % | 23,4 ms | 39,8 ms | — | — | −57 dBm |
| 1M | WIFI | no | 1,7 % | 22,7 ms | 40,6 ms | — | — | −57 dBm |

(Una repetición de "1M BALANCE eco" dio 10 % de pérdida: hay variación entre corridas; las cifras son orientativas.)

### Verificación final (firmware definitivo, mando conectado, escaneo BT apagado, 2 min)

| Medida | Valor |
|---|---|
| Pérdida subida / duplicados / cola llena | 0 / 0 / 0 |
| Procesamiento por paquete en la LANCHA | ~250 µs máx. |
| Ida extra p95 (ventanas de 2 s) | **4–15 ms** (picos de 28 ms al mover mucho los joysticks) |
| Ida extra máx. | 9–46 ms |
| Mando desconectado (escaneo BT encendido buscándolo) | ida extra ≈ 53–59 ms (lancha en FAILSAFE, sin riesgo) |

Prueba de seguridad: arranca DESARMADO ✅, A con acelerador 0 arma ✅, B desarma ✅, apagar el mando → FAILSAFE con DAC 0 ✅.
Tras reconectar el mando apareció ARMADO a los 2 s → se cambió el armado a **flanco de A** (soltar y volver a pulsar), así un A apretado al reconectar ya no arma.
Re-prueba con el firmware final: mando reconectado sin tocar A → **DESARMADO** ✅; A después → ARMADO ✅.

Reinicio del CONTROL (simulado por RTS): la LANCHA pasa a FAILSAFE y **retoma los paquetes al instante** (0 perdidos) ✅.
Se corrigió para ello un fallo del filtro de duplicados que ignoraba al CONTROL reiniciado durante minutos.
Tras reiniciar el CONTROL, el mando NO se reconecta solo: pulsar **HOME**. LED D2 del CONTROL: parpadea = sin mando, fijo = mando conectado.

## Conclusiones

1. **La radio no es el cuello de botella**: sin mando, 1 Mbps da ~1,3 ms de ida (RTT/2) y 0 % de pérdida.
2. **El Bluetooth del mando sí lo es**: en el CONTROL, BT y WiFi comparten la misma antena por turnos. Con el mando conectado, un paquete puede esperar hasta ~23 ms (p95) / ~45 ms (peor caso) su turno. Ningún ajuste de coexistencia lo elimina.
3. **Long Range** funciona (activado en ambos), pero sube la latencia; a 25 m no hace falta salvo que en la piscina el RSSI baje de ~−85 dBm. Se cambia en caliente con `t1` (LR500K) en el monitor del CONTROL; la LANCHA contesta sola a la misma tasa.
4. 11M y 24M pierden paquetes: descartados.
5. Margen de seguridad: con 50 Hz, el failsafe de 300 ms tolera ~14 paquetes seguidos perdidos; la pérdida medida (0,3–1,7 %, aislada) no lo dispara.

## Puntos de la lista que no aplican o se cambiaron

| Punto | Qué pasó | Alternativa aplicada |
|---|---|---|
| `esp_wifi_set_ps(WIFI_PS_NONE)` en el CONTROL | ESP-IDF **aborta y reinicia en bucle** con BT activo ("Should enable WiFi modem sleep when both WiFi and Bluetooth are enabled") | `WIFI_PS_MIN_MODEM` en el CONTROL; `WIFI_PS_NONE` en la LANCHA. |
| RSSI en el CONTROL | El callback de IDF 4.4 no trae `rx_ctrl` | Se mide en la LANCHA y viaja en el eco. |
| Tasa PHY fija | API distinta por core | CONTROL: `esp_wifi_config_espnow_rate()`; LANCHA: `esp_now_set_peer_rate_config()`. |
| Potencia 84 (21 dBm) | El driver la limita a 18 dBm | Es el máximo que permite la configuración regional por defecto. |
| Servo con `ledcWrite()` en la tarea de control | En el core 4.0 bloquea hasta fin de ciclo PWM: **41 ms por paquete** → 50 % descartado, RTT 350 ms | Servo en tarea propia que escribe solo si cambia; DAC solo si cambia. Ahora `procMax ≈ 80 µs`. |
| Escaneo BT de Bluepad32 | Se corta al conectar el mando (no fue la causa del 50 %, pero libera radio) | `CORTAR_ESCANEO_BT 1`. |

## Versión con 3 placas (CONTROL-MANDO + CONTROL-RADIO) — implementada

| Placa | Carpeta | Core | Función |
|---|---|---|---|
| CONTROL-MANDO | `opcion_3_placas/mando/` | esp32-bluepad32 4.1.0 | Solo Bluetooth: mando -> TramaMando por UART (GPIO17, 921600, 100 Hz + al cambiar) |
| CONTROL-RADIO | `opcion_3_placas/control/` | esp32 4.0.0 | Solo ESP-NOW, `WIFI_PS_NONE`. GPIO16 <- UART. Sin tramas 100 ms -> "mando caído" |
| LANCHA | `receptor/` | esp32 4.0.0 | sin cambios de protocolo; OLED con estado grande |

Cableado: MANDO GPIO17 -> RADIO GPIO16, GND-GND. `emisor/` (1 placa) queda como respaldo.

Medido (mando conectado, 2 min, placas a ~30 cm):

| | 1 placa (BT+WiFi) | 3 placas |
|---|---|---|
| UART MANDO->RADIO | — | 100 tramas/s, 0 errores |
| Ida extra p95 (ventanas de 2 s) | 5–25 ms (hasta 58 ms buscando mando) | **0,2–6 ms** (tramo estable 58–120 s) |
| Ida extra máx. | 20–46 ms | 2–18 ms |
| Pérdida | 0–2 % | 0 % (tramo estable) |

Entre 32 y 56 s hubo 8–22 % de pérdida e ida p95 ~20 ms: coincide con las dos placas del control muy juntas mientras el BT del MANDO estaba activo; el BT salta por toda la banda. Separar MANDO y RADIO 10–20 cm.
Primer arranque de una placa MANDO nueva: reiniciarla una vez (el ajuste "BLE apagado" de Bluepad32 se guarda y aplica desde el siguiente arranque; sin eso el mando se cae a los ~25 s).

## Canal automático (implementado)

- CONTROL-RADIO: al encender escanea (~1,7 s) y elige el más libre de 1/6/11 (suma de potencia de las redes ponderada por solape). Comandos: `s` reescanear y cambiar, `c1/c6/c11` manual. **No usar `s` en carrera**: pausa el envío ~2,3 s.
- LANCHA: si no oye NINGÚN paquete del CONTROL durante 1 s, recorre 1→6→11 (300 ms cada uno) hasta encontrarlo. Siempre ocurre ya en FAILSAFE.
- Probado: tras cambiar de canal en la RADIO, la LANCHA lo encuentra en ≤ 1,6 s y queda DESARMADA hasta pulsar A.
- Ejemplo real: al arrancar eligió 11 (había una red en el 4 a −73 dBm); minutos después apareció una red a −51 dBm en el 11 y el reescaneo eligió el 1.

## Para bajar más la latencia (opcional, ya aplicado arriba)

La única forma de quitar los ~23 ms del Bluetooth es **separar las radios**: una ESP32 solo para el mando (Bluepad32) que pasa los datos por UART (921600 baud, < 0,2 ms) a otra ESP32 que solo hace ESP-NOW con `WIFI_PS_NONE`. Requiere una tercera ESP32.

## Comandos del CONTROL (monitor serie 115200)

`t0`..`t4` tasa (1M, LR500K, LR250K, 11M, 24M) · `x0/x1/x2` coex (WIFI/BT/BALANCE) · `e0/e1` eco · `b0/b1` escaneo BT · `?` configuración.
