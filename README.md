# Lancha RC con control análogo

Catamarán a radiocontrol de 38 cm en el que la velocidad del motor y el timón se manejan con **circuitos análogos**. La ESP32 solo entrega voltajes de referencia; no genera el PWM.

| En la piscina | Terminada |
|:---:|:---:|
| <img src="imagenes/navegando.gif" width="420" alt="La lancha navegando en la piscina"> | <img src="imagenes/lancha.jpg" width="420" alt="Lancha terminada"> |

> [!WARNING]
> **Este proyecto puede estar incompleto.** Es un trabajo académico: revise a fondo los planos, el código, las conexiones y las piezas antes de usarlo o construirlo.

**Estado:** construida, probada en el agua y usada en un concurso de la universidad en diciembre de 2026.

## Cómo funciona

```mermaid
flowchart LR
    M[Mando<br>Bluetooth] --> C[ESP32<br>control]
    C -- ESP-NOW --> L[ESP32<br>lancha]
    L -- DAC --> K[Comparador LM393]
    R[Rampa con 555] --> K
    K --> D[Driver y MOSFET] --> MO[Motor]
    L -- DAC --> S[Dos 555] --> T[Servo del timón]
    L -- pulsos --> F[Corte de seguridad<br>con 555] --> K
```

- **Motor:** un 555 genera una rampa de unos 1,9 kHz. El LM393 la compara con el voltaje del DAC, y de ahí sale el PWM que mueve un IRFZ44N.
- **Timón:** un 555 marca unos 52 Hz y otro genera el pulso del servo. El DAC cambia su duración por el pin CONT.
- **Seguridad:** si pasan 300 ms sin señal, el programa apaga el motor. Si la ESP32 deja de mandar pulsos, un 555 también lo corta por hardware en unos 0,5 s. La lancha arranca desarmada.

## Características

| Dato | Valor |
|---|---|
| Medidas y peso | 38 × 19 × 10 cm, 1,0 kg |
| Batería | LiPo HV 2S, 7,6 V, 1,1 Ah |
| Mando | EasySMX X05 en modo NS |
| Impresión | PETG, unos 650 g con soportes |
| Placas | Tres, de una cara, hechas a mano con tóner y cloruro férrico |

## Resultados medidos

| Prueba | Resultado |
|---|---|
| Procesar un paquete en la lancha | De 41 ms a unos 0,08 ms, al sacar el servo de la tarea de control |
| Pérdida de paquetes en 2 min, placas a 30 cm | 0 % |
| Retraso extra del enlace (p95), una placa de control | 4 a 15 ms, con picos de 28 ms |
| Retraso extra del enlace (p95), dos placas de control | 0,2 a 6 ms en el tramo estable; antes hubo un tramo con 8 a 22 % de pérdida |
| Apagar el mando | Motor en cero; al reconectar sigue desarmada |

**En la piscina, la comunicación funcionó muy bien.** A lo largo de unos 25 m (distancia aproximada) no se perdió la conexión ni se sintió retraso al manejarla. Es la experiencia de manejo: ese día no se midieron paquetes ni tiempos.

Antes, en una prueba de distancia en casa, el enlace perdió la mitad de los paquetes con la señal entre −78 y −86 dBm. No se anotaron los metros y no se repitió después de corregir el programa. Las pruebas de mesa están en el [informe del enlace](docs/Informe_enlace.md).

## Electrónica

| Placas armadas | Conjunto antes de montar |
|:---:|:---:|
| <img src="imagenes/placas.jpg" height="380" alt="Placa de potencia y placas de control B y A"> | <img src="imagenes/electronica.jpg" height="380" alt="Placas, motor, servo y mando junto al casco"> |

| Placa | Contenido | Medidas |
|---|---|---|
| Potencia | MOSFET, driver, 7805, medición de corriente | 80 × 45 mm, 1 puente |
| Control A | Rampa, comparador, corte de seguridad, amplificador | 86 × 54 mm, 5 puentes |
| Control B | ESP32 y circuito del servo | 100 × 56 mm, 10 puentes |

> **Diferencias con la lancha real:**
> - Entre GPIO26 y GND se soldó una resistencia de **2,2 kΩ** que no está en los planos. Sin ella, el timón casi no se mueve.
> - No se montaron el interruptor ni el fusible del esquemático. **Si la construye, póngalos.**

El circuito completo está en el [esquemático](electronica/esquematico/Esquematico.pdf).

## Mecánica

<img src="imagenes/cad_interior.png" width="560" alt="Modelo 3D con la distribución interior">

**El casco está basado en un modelo libre y fue modificado por nosotros.** Los autores están en los [créditos](#créditos).

| Parte | Origen |
|---|---|
| Casco y tapa trasera | Modelo base, modificado: nueva escala, casco partido en dos y canal para empaque |
| Tapa delantera | Agregada por nosotros, para llegar mejor a la electrónica |
| Soportes de las placas | Diseño nuestro, integrados al casco |
| Timón | Diseño nuestro: el servo lo mueve con engranajes, en lugar de un alambre |
| Soporte del motor, acople y salida del eje | Diseño nuestro |
| Hélices | Diseño nuestro |
| Pala del timón | Agrandada por nosotros para tener más dirección. El modelo base publicado no la incluye |

**Así compitió el 17 de diciembre:** casco reescalado, dos tapas, soportes internos para la electrónica, timón con engranajes, pala grande y hélice propia. No quedó registrado cuál de las tres hélices ni qué versión del acople llevaba.

## Contenido

| Carpeta | Qué hay |
|---|---|
| [`firmware/receptor`](firmware/receptor) | Programa de la lancha |
| [`firmware/emisor`](firmware/emisor) | Programa del control, con una ESP32 |
| [`firmware/opcion_3_placas`](firmware/opcion_3_placas) | Control con dos ESP32, con menos retraso |
| [`electronica`](electronica) | Esquemático, las tres placas en KiCad, PDF para planchar a escala 1:1 y componentes |
| [`mecanica`](mecanica) | Ensamble en FreeCAD y STL |
| [`docs`](docs) | Cómo construirla e informe del enlace |
| [`BITACORA.md`](BITACORA.md) | Cómo se desarrolló y qué falló |

Para compilar, imprimir y calibrar, siga la [guía de construcción](docs/Construccion.md).

## Limitaciones y mejoras

- El 14 de diciembre entró agua por las tapas y se soltó el soporte del motor. Ambas piezas se rediseñaron después.
- El PWM llega a cerca del 96 %. Falta el ajuste para el 100 %.
- El diseño final no lleva guarda en la hélice. Conviene agregarla.
- Si se suelta el cable entre la placa de potencia y la de control, el motor puede quedar encendido. El estado seguro no debería depender de ese cable.
- Falta comparar las tres hélices y medir el alcance máximo y la pérdida de paquetes en el agua.

## Créditos

Proyecto en pareja para **Electrónica Análoga II**, Ingeniería Mecatrónica, Universidad de Pamplona.

- **Juan Camilo Perico Mogollón:** adaptación del casco, diseño mecánico y diseño de las placas. También ayudó a soldar.
- **Compañero de equipo:** fabricación casera de las placas y soldadura.
- **Entre los dos:** primera prueba del circuito en protoboard.

**Modelo base del casco:** [RC Catamaran Racing Boat](https://www.thingiverse.com/thing:3828814), de **tkardaridis**, con licencia Creative Commons Atribución. Ese modelo parte del [Catamaran Offshore Racing Boat](https://grabcad.com/library/catamaran-offshore-racing-boat-rc-model-1), de **MilkNAME8**. La versión de este repositorio fue modificada por nosotros.

**Uso de IA:** se utilizó Claude (Anthropic) para escribir el firmware y apoyar el diseño de las placas, el modelado 3D y la documentación. El montaje, la soldadura y las mediciones del circuito se hicieron a mano.

## Licencia

- **Código, electrónica y piezas propias:** [MIT](LICENSE).
- **Casco y tapas:** [Creative Commons Atribución](mecanica/LICENCIA_CASCO.md), por estar basados en un modelo con esa licencia.
