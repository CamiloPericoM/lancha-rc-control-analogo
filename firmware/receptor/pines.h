// pines.h — LANCHA (ESP32 DevKit V1, 30 pines): pines y constantes de seguridad
#pragma once

#define PIN_DAC_ACEL   25   // DAC1 -> filtro R8 1k/C7 100nF/R9 100k -> LM393 (+). (-) = rampa 555 de 1,67 a 3,33 V
#define PIN_TIMON_DAC  26   // DAC2 -> R 2,2k -> pin 5 (CONT) del 555 monoestable del timón (100 nF a GND)
#define PIN_HEARTBEAT  27   // pulso BAJO por paquete válido y ARMADO (reposo ALTO, pull-up 10k) -> 555 pulso faltante (~0,5 s)
// GPIO18 queda LIBRE: el servo ya no se controla con PWM del ESP32.
#define PIN_VDS        34   // ADC1: VDS del MOSFET, divisor (10k+20k)/10k
#define PIN_ID         35   // ADC1: corriente, shunt 0.01 ohm x21 = 0.21 V/A
#define PIN_SDA        21   // OLED SSD1306
#define PIN_SCL        22
#define PIN_LED         2   // LED integrado: fijo=armado, parpadeo rápido=enlace OK desarmado, apagado=failsafe

#define FAILSAFE_MS    300  // sin paquete válido en este tiempo -> acelerador 0, sin heartbeat, servo centro
#define HB_PULSO_US   1000  // ancho del pulso bajo del heartbeat (lo termina un timer: nunca queda en LOW)

// ---- Acelerador -> DAC ----
// pct 0 -> DAC 0 (0 V, bajo la rampa: motor 0 %). pct 1..100 -> DAC_MIN..DAC_MAX.
// DAC 130 = 1,68 V (justo sobre el mínimo de la rampa, 1,67 V). DAC 253 = 3,27 V (~96 %, máximo del DAC).
#define DAC_MIN        130  // calibrar: el menor valor en que el comparador empieza a dar pulsos
#define DAC_MAX        253
#define EDAD_MAX_US  80000  // paquete con más de 80 ms de retraso extra = viejo -> se ignora

// ---- Timón: DAC2 -> CONT del 555 (más voltaje = pulso más largo; relación NO lineal) ----
// Valores de FÁBRICA (provisionales). Los reales se calibran con el mando (mantener + 2 s, desarmado)
// o por el monitor serie, y quedan guardados en la memoria (NVS): sobreviven al apagado.
#define SERVO_DAC_IZQ     120
#define SERVO_DAC_CENTRO  175
#define SERVO_DAC_DER     235
// No hace falta "invertir": se guarda el valor donde el servo queda FÍSICAMENTE a la izquierda y a la
// derecha. Si el servo está montado al revés, IZQ será mayor que DER y funciona igual.
#define CAL_ENTRAR_MS    2000  // mantener + este tiempo (desarmado) para entrar a calibración
#define CAL_VEL_MAX        60  // pasos de DAC por segundo con el joystick derecho a fondo
#define CAL_SEP_MIN        10  // separación mínima entre IZQ y DER (si no, CAL ERROR)
#define CAL_TIMEOUT_MS  60000  // sin tocar nada 60 s en calibración -> se cancela

#define VDS_FACTOR     4.0f             // divisor: arriba 10k+20k (30k), abajo 10k -> (30k+10k)/10k = 4
#define I_FACTOR       (1.0f / 0.21f)   // shunt 0,01 ohm x 21 = 0,21 V/A -> I = V_adc / 0,21
#define ADC_MUESTRAS   16

#define OLED_DIR       0x3C
#define OLED_ALTO      64   // 64 para 0.96" 128x64; 32 para 128x32
