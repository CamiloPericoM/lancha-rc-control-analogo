# Bitácora

Cómo se desarrolló la lancha, qué falló y por qué cambió. Las fechas salen de los archivos y registros del proyecto. Lo que no quedó documentado aparece como **sin registro**.

## 1. Punto de partida
**Desde el 6 de diciembre de 2026**

- **Regla principal:** el control del motor debía ser análogo.
- **Decisión:** la ESP32 entrega una referencia con su DAC. El PWM lo generan un 555 y un comparador.
- **Casco:** se partió de un modelo libre y se modificó. Se llevó a 380 mm de largo.

## 2. Enlace inalámbrico
**6 de diciembre de 2026**

| Problema | Causa | Solución |
|---|---|---|
| El mando conectaba, pero todo llegaba en cero | El modo Bluetooth del mando imita a uno de Xbox | Usar el modo NS |
| Se perdía el 50 % de los paquetes | Mover el servo bloqueaba la lancha 41 ms por paquete | Pasar el servo a una tarea aparte |
| La lancha conservaba la última orden | No se revisaba si el mando seguía conectado | Revisarlo siempre y mandar cero |
| Quedaba armada al reconectar | Bastaba con tener el botón presionado | Exigir soltarlo y volver a pulsarlo |
| Órdenes atrasadas 1 o 2 s, lejos | Se acumulaban los reintentos | Enviar de a un paquete y descartar los viejos |

Bluetooth y wifi comparten la antena de la ESP32. Por eso también se hizo una versión del control con dos placas, que bajó el retraso.

## 3. Circuito en protoboard
**8 y 9 de diciembre de 2026**

El motor no giraba. Se siguió la señal con multímetro, punto por punto.

- **Alimentación:** el pin 8 del LM393 estaba conectado a tierra.
- **Montaje:** había tres LM393 porque el esquemático lo dibuja en tres bloques. Es un solo chip.
- **Decisión:** desarmar y reconstruir por bloques, probando cada uno. Así funcionaron el motor y el corte de seguridad.
- **Timón:** se cambió el PWM de la ESP32 por un circuito con dos 555.
- **Problema:** con todo conectado, el servo no respondía. La causa apareció el 14 de diciembre.

<img src="imagenes/proceso/protoboard.jpg" width="420" alt="Circuito completo en protoboard">

## 4. Placas hechas en casa
**10 y 11 de diciembre de 2026**

- **Potencia:** pasó de 9 puentes a 1 moviendo piezas y rutas.
- **Control:** en una sola placa necesitaba entre 18 y 45 puentes. Se dividió en A y B, con 5 y 10.
- Se fabricaron en casa con tóner y cloruro férrico, y se soldaron a mano.

## 5. Diseño mecánico
**10 y 11 de diciembre de 2026**

- El casco se partió para que cupiera en la impresora.
- Se agregó una segunda tapa, en la proa, para llegar mejor a la electrónica.
- El timón se diseñó con engranajes movidos directamente por el servo, en lugar de un alambre.
- El eje pasó a alambre de 2,5 mm.
- La hélice cambió de dos palas casi planas a tres palas con paso constante.
- Las bases de las placas quedaron integradas al casco.
- La impresión se estimó en 1 día y 6 horas.

<img src="imagenes/proceso/helice.png" width="480" alt="Comparación entre la hélice anterior y la nueva">

## 6. Arreglo del timón y primera fecha del concurso
**14 de diciembre de 2026**

- **Problema:** el servo se quedaba fijo. El DAC no lograba bajar el voltaje del pin CONT del 555: marcaba 2,61 V cuando debía dar cero.
- **Solución:** una resistencia de 2,2 kΩ entre GPIO26 y tierra. El servo respondió y se calibró de nuevo.
- **En el agua:** la lancha flotó y avanzó, pero no rindió como se esperaba. Entró agua por las tapas, el timón respondía lento y se soltó el soporte del motor.

<img src="imagenes/popa.jpg" width="420" alt="Popa con el servo y los engranajes del timón">

## 7. Rediseño
**15 y 16 de diciembre de 2026**

| Parte | Cambio |
|---|---|
| Tapas | Canal de 5 × 3 mm para un empaque más grueso |
| Soporte del motor | Una sola pieza con cama de apoyo |
| Timón | Pala más grande y agujero en D con tornillo |
| Hélices | Tres versiones, de 35, 38 y 40 mm |
| Acople | De TPU a bola hexagonal, y luego a estrella |

La bola hexagonal se barría en la prueba. La estrella de seis puntas agarra mejor.

<img src="imagenes/proceso/acople_estrella.png" width="480" alt="Corte del acople en estrella">

**Sin registro:** cuál de las tres hélices y qué versión del acople se usaron en la segunda fecha.

## 8. Falla del motor y segunda fecha
**17 de diciembre de 2026**

- **Problema:** después de volver a soldar los cables, el motor arrancaba directo, sin orden del mando.
- **Revisión:** el MOSFET, la zona de la placa y el cable entre placas estaban bien.
- **Solución:** se cambiaron dos módulos y el MOSFET, y se rehicieron las soldaduras.
- **Causa:** no se identificó, porque se cambiaron varias cosas a la vez.
- **Resultado:** la lancha funcionó y pudo competir, con una ESP32 en el control y otra a bordo.
- **Comunicación:** en unos 25 m de piscina (distancia aproximada) no se perdió la conexión ni se sintió retraso. No se midieron paquetes.
- **Sin registro:** por qué en la prueba de distancia en casa el enlace había perdido más paquetes.
- **Configuración:** casco reescalado, dos tapas, soportes internos, timón con engranajes, pala grande y hélice propia.

## Lo aprendido

- Probar por bloques encuentra fallas que el circuito completo esconde.
- Medir antes de cambiar piezas: si no, el arreglo funciona, pero no se sabe por qué.
- Un sello que parece bueno en la mesa puede fallar en el agua.
- El corte de seguridad debe funcionar aunque se suelte un cable.
