// decodificacion.cpp — MÓDULO 2 (decodificación)
//   Acelerador: joystick izquierdo HACIA ARRIBA -> 0..255. Centro o abajo = 0 (sin reversa).
//   Timón:      joystick derecho X -> -127..127.
#include "config.h"
#include "decodificacion.h"

// -512..511 -> -127..127 con zona muerta reescalada (sin salto al salir de la zona muerta)
static int8_t eje(int16_t v) {
  int32_t s = (int32_t)v * 127 / 511;
  if (s > 127) s = 127;
  if (s < -127) s = -127;
  if (s > -ZONA_MUERTA && s < ZONA_MUERTA) return 0;
  int32_t a = (s > 0 ? s - ZONA_MUERTA : s + ZONA_MUERTA) * 127 / (127 - ZONA_MUERTA);
  return (int8_t)a;
}

void decodificar(const EntradaCruda &e, PaqControl &p) {
  if (!e.conectado) {  // mando caído: acelerador 0, sin armado (la LANCHA desarma)
    p.acel = 0;
    p.timon = 0;
    p.flags &= F_ECO;
    return;
  }
  int8_t y = eje(e.ly);
  p.acel  = y > 0 ? (uint8_t)(y * 255 / 127) : 0;
  p.timon = eje(e.rx);
  p.flags = (p.flags & F_ECO) | F_MANDO_OK | (e.a ? F_ARMAR : 0) | (e.b ? F_DESARMAR : 0) |
            (e.menu ? F_MENU : 0) | (e.izq ? F_IZQ : 0) | (e.der ? F_DER : 0);
}
