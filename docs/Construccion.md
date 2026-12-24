# Guía de construcción

## 1. Firmware

| Placa | Carpeta | Placa en Arduino CLI | Versión |
|---|---|---|---|
| Lancha | `firmware/receptor` | `esp32:esp32:esp32` | 4.0.0 |
| Control | `firmware/emisor` | `esp32-bluepad32:esp32:esp32` | 4.1.0 |

```
arduino-cli compile --upload -p COM6 --fqbn esp32:esp32:esp32 firmware/receptor
arduino-cli compile --upload -p COM5 --fqbn esp32-bluepad32:esp32:esp32 firmware/emisor
```

- Cambie `COM5` y `COM6` por sus puertos. Si no carga, mantenga pulsado **BOOT** y toque **EN**.
- `protocolo.h` debe ser idéntico en todas las carpetas.
- No hay que averiguar la MAC de las placas: cada una adopta la que trae el archivo. No encienda dos lanchas a la vez.
- Reinicie una vez la placa de control nueva para que quede apagado el Bluetooth de baja energía.

### Opción con dos placas en el control

Use `mando` (con Bluepad32) y `control` (esp32 4.0.0) de `firmware/opcion_3_placas` en vez de `emisor`. Conecte GPIO17 de `mando` con GPIO16 de `control`, y las tierras entre sí.

## 2. Pines de la lancha

| Función | Pin |
|---|---|
| Referencia del motor (DAC1) | GPIO25 |
| Referencia del timón (DAC2) | GPIO26, con 2,2 kΩ a GND |
| Pulsos del corte de seguridad | GPIO27 |
| Voltaje del MOSFET | GPIO34 |
| Corriente del motor, 0,21 V/A | GPIO35 |
| Pantalla OLED | SDA 21, SCL 22 |

## 3. Placas

Imprima los PDF `*_cobre_*` al **100 %**, sin ajustar a la página, y compruebe la regla de 50 mm. Las guías de montaje traen los puentes y la tabla de cables. Ajuste el MT3608 a **12 V** antes de conectarlo.

## 4. Impresión en PETG

| Piezas | Capa | Paredes | Relleno |
|---|---|---|---|
| Casco | 0,20 mm | Sin registro | Sin registro |
| Tapas | 0,20 mm | 4 | 15 a 20 %, con el borde abajo |
| Soporte del motor | 0,20 mm | 4 | 40 % |
| Acople | 0,12 a 0,16 mm | 4 | 100 %, sin soportes del laminador |
| Hélices y pala del timón | 0,12 mm | 4 | 100 % |
| Engranaje y sector | 0,12 mm | Sin registro | 100 % |

- El acople sale armado. Arranque los seis soportes que trae y gírelo suave hasta que se suelte.
- Para que el eje no toque el fondo del acople, recorte 2 mm la bocina y 2,5 mm el alambre, por el lado del motor.
- Lime una cara plana en los ejes donde aprieta cada tornillo.

## 5. Uso

1. Ponga el mando en **NS** y emparéjelo.
2. Con el acelerador en cero, pulse **A** para armar. **B** desarma.
3. Joystick izquierdo: acelerador. Joystick derecho: timón.
4. **Calibrar el timón:** desarmada, mantenga **+** durante 2 s y ajuste con el joystick derecho o las flechas. **A** guarda y **B** cancela.

> Haga las primeras pruebas **sin la hélice**.
