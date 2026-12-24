// telemetria.cpp — nunca bloquea al control: corre en el núcleo 0 con prioridad 1.
//   ADC: 11 dB, 16 muestras promediadas con analogReadMilliVolts (ADC1, compatible con WiFi).
//   OLED: I2C a 400 kHz, refresco a 5 Hz. Si no hay OLED, sigue sin ella.
//   Serial: línea RXSTATS cada 2 s.
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "pines.h"
#include "protocolo.h"
#include "recepcion.h"
#include "control.h"
#include "telemetria.h"
#include "timon.h"

static Adafruit_SSD1306 oled(128, OLED_ALTO, &Wire, -1, 400000UL, 400000UL);
static bool oledOk = false;

// Comandos por el monitor serie (115200, terminar con Enter). Solo calibración del timón: ver timon.h
static void leerComandos() {
  static char buf[16];
  static uint8_t n = 0;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == 13 || c == 10) {   // Enter (CR o LF)
      if (n) { buf[n] = 0; timonComandoSerial(buf); n = 0; }
    } else if (n < sizeof(buf) - 1) {
      buf[n++] = c;
    }
  }
}

static void pantallaCalibracion() {
  static const char *NOMBRE[] = {"", "CENTRO", "IZQUIERDA", "DERECHA"};
  bool serie = timonModoSerial();
  char cab[12];
  if (serie) snprintf(cab, sizeof(cab), "CAL SERIE"); else snprintf(cab, sizeof(cab), "CAL %u/3", calPaso());
  oled.clearDisplay();
  oled.fillRect(0, 0, 128, 16, SSD1306_WHITE);
  oled.setTextColor(SSD1306_BLACK);
  oled.setTextSize(2);
  oled.setCursor((128 - 12 * (int)strlen(cab)) / 2, 0); oled.print(cab);
  oled.setTextColor(SSD1306_WHITE);
  const char *nom = serie ? "TIMON" : NOMBRE[calPaso()];
  oled.setCursor((128 - 12 * (int)strlen(nom)) / 2, 19); oled.print(nom);
  oled.setCursor(16, 37); oled.printf("DAC %3u", timonDacActual());
  oled.setTextSize(1);
  oled.setCursor(0, 56);
  if (serie) { CalTimon c = timonCal(); oled.printf("I%3u C%3u D%3u  MOTOR 0", c.izq, c.centro, c.der); }
  else oled.print("A=guardar  B=cancelar");
  oled.display();
}


static uint32_t promedioMv(uint8_t pin) {
  uint32_t s = 0;
  for (int i = 0; i < ADC_MUESTRAS; i++) s += analogReadMilliVolts(pin);
  return s / ADC_MUESTRAS;
}

static void tareaTelemetria(void *) {
  analogSetAttenuation(ADC_11db);   // rango ~0..3,1 V en GPIO34/35
  Wire.begin(PIN_SDA, PIN_SCL, 400000UL);
  oledOk = oled.begin(SSD1306_SWITCHCAPVCC, OLED_DIR);
  Serial.printf("OLED %s\n", oledOk ? "OK" : "NO encontrada (se sigue sin pantalla)");
  if (oledOk) { oled.setTextColor(SSD1306_WHITE); oled.clearDisplay(); oled.display(); }

  uint32_t tStats = millis(), rx0 = 0, perd0 = 0;
  unsigned perdUlt = 0, rxSegUlt = 0;   // última ventana de 2 s, para la OLED
  int rssiUlt = 0;
  TickType_t tick = xTaskGetTickCount();
  for (;;) {
    vTaskDelayUntil(&tick, pdMS_TO_TICKS(200));   // 5 Hz
    leerComandos();
    timonServicioTelemetria();                    // guarda la calibración en NVS si cambió

    float vds = promedioMv(PIN_VDS) / 1000.0f * VDS_FACTOR;
    float id = promedioMv(PIN_ID) / 1000.0f * I_FACTOR;
    if (id < 0) id = 0;
    est.vds_cv = (uint16_t)(vds * 100);
    est.id_ca = (uint16_t)(id * 100);

    const char *estado = est.failsafe ? "SIN SENAL" : est.armado ? "ARMADO" : "DESARMADO";
    const char *aviso = calMensaje();             // "CAL OK", "CAL ERROR"... durante 2,5 s
    if (aviso) estado = aviso;
    if (oledOk && (calPaso() || timonModoSerial())) {
      pantallaCalibracion();
    } else if (oledOk) {
      // Pantalla 128x64:
      //  [ ESTADO grande ]  ARMADO = video invertido; FAILSAFE parpadea
      //  ACEL xx%  TIMON +xx
      //  CTRL OK [barras] | CTRL SIN MANDO | CTRL PERDIDO x.xs | BUSCANDO CANAL n
      //  RSSI -xx  PERD xx%
      //  V xx.xxV  I xx.xxA
      //  Cnn 1M  50 paq/s
      bool invertir = est.armado || (est.failsafe && (millis() / 400) % 2);
      oled.clearDisplay();
      if (invertir) oled.fillRect(0, 0, 128, 16, SSD1306_WHITE);
      oled.setTextColor(invertir ? SSD1306_BLACK : SSD1306_WHITE);
      oled.setTextSize(2);
      oled.setCursor((128 - 12 * (int)strlen(estado)) / 2, 0);
      oled.print(estado);
      oled.setTextColor(SSD1306_WHITE);
      oled.setTextSize(1);
      oled.setCursor(0, 19); oled.printf("ACEL %3u%% DAC%3u S%3u", est.pct, est.dac, timonDacActual());
      if (OLED_ALTO >= 64) {
        // ---- Conexión con el CONTROL ----
        uint32_t ahoraO = millis();
        uint32_t sinOir = est.tOidoMs ? ahoraO - est.tOidoMs : 0xFFFFFFFF;
        int rssi = est.rssiN ? (int)(est.rssiSuma / (int32_t)est.rssiN) : rssiUlt;
        oled.setCursor(0, 29);
        if (sinOir == 0xFFFFFFFF || sinOir > 1000) {
          oled.printf("BUSCANDO CANAL %u", canalActual());
        } else if (sinOir > 300) {
          oled.printf("CTRL PERDIDO %.1fs", sinOir / 1000.0f);
        } else if (!est.mandoOk) {
          oled.print("CTRL SIN MANDO");
        } else {
          oled.print("CTRL OK");
          // barras de señal (4 = excelente)
          int barras = rssi > -60 ? 4 : rssi > -70 ? 3 : rssi > -80 ? 2 : rssi > -90 ? 1 : 0;
          for (int b = 0; b < 4; b++) {
            int h = 2 + b * 2, x = 104 + b * 6;
            if (b < barras) oled.fillRect(x, 36 - h, 4, h, SSD1306_WHITE);
            else oled.drawRect(x, 36 - h, 4, h, SSD1306_WHITE);
          }
        }
        oled.setCursor(0, 39); oled.printf("RSSI %4d  PERD %3u%%", rssi, perdUlt);
        oled.setCursor(0, 49); oled.printf("V %5.2fV  I %5.2fA", vds, id);
        oled.setCursor(0, 57); oled.printf("C%-2u %-6s %3u paq/s", canalActual(), NOMBRE_TASA[tasaActual()], rxSegUlt);
      }
      oled.display();
    }

    uint32_t ahora = millis();
    if (ahora - tStats >= 2000) {
      uint32_t rx = est.rx, perd = est.perdidos;
      uint32_t drx = rx - rx0, dperd = perd - perd0;
      int32_t n = est.rssiN, s = est.rssiSuma;
      est.rssiN = 0; est.rssiSuma = 0;
      Serial.print("DIAG cb="); Serial.print((unsigned long)est.cb);
      Serial.print(" colaLlena="); Serial.print((unsigned long)est.colaLlena);
      Serial.print(" duplicados="); Serial.print((unsigned long)est.duplicados);
      Serial.print(" viejos="); Serial.print((unsigned long)est.viejos);
      Serial.print(" procMax_us="); Serial.print((unsigned long)est.procMaxUs);
      Serial.print(" ida_extra_p95_ms="); Serial.print(est.idaP95Us / 1000.0f, 2);
      Serial.print(" ida_extra_max_ms="); Serial.print(est.idaMaxUs / 1000.0f, 2);
      Serial.print(" ida_n="); Serial.println((unsigned long)est.idaN);
      est.procMaxUs = 0;
      Serial.print("CANAL "); Serial.print(canalActual()); Serial.print(" saltos="); Serial.println((unsigned long)est.saltosCanal);
      Serial.printf("RXSTATS rx=%lu/2s perdidos=%lu (%.1f%%) rssi=%.1f tasa=%s malos=%lu sinMando=%lu | %s acel=%u pct=%u dac=%u pulsos=%lu timon=%d servo=%u cal=%u VDS=%.2fV ID=%.2fA\n",
                    (unsigned long)drx, (unsigned long)dperd, drx + dperd ? 100.0f * dperd / (drx + dperd) : 0,
                    n ? (float)s / n : 0, NOMBRE_TASA[tasaActual()], (unsigned long)est.malos,
                    (unsigned long)est.sinMando, estado, est.acel, est.pct, est.dac, (unsigned long)est.pulsos, est.timon, timonDacActual(), calPaso(), vds, id);
      perdUlt = drx + dperd ? 100 * dperd / (drx + dperd) : 0;
      rxSegUlt = drx / 2;
      if (n) rssiUlt = s / n;
      rx0 = rx; perd0 = perd; tStats = ahora;
    }
  }
}

void telemetriaIniciarTarea() {
  xTaskCreatePinnedToCore(tareaTelemetria, "telemetria", 6144, nullptr, 1, nullptr, 0);
}
