# hardware

Componentes, conexiones y restricciones del hardware de cada etapa. Acá van a ir también los esquemáticos
(KiCad), fotos y la lista de materiales detallada.

## Etapa 1 — Lista de materiales

| Componente | Notas |
|---|---|
| Raspberry Pi Pico 2 H (RP2350) | 520 KB de RAM, 4 MB de flash, 150 MHz, doble núcleo. Lógica de **3,3 V**. |
| MPU6050 (módulo GY-521) | IMU de 6 ejes, I2C |
| BMP280 | Barómetro, I2C. Elegir un módulo de 3,3 V. |
| Módulo microSD por SPI | **De 3,3 V, sin regulador.** Ver advertencias. Tarjeta FAT32 de 32 GB o menos, de marca. |
| Interruptor de armado | Con traba o con llave, para que no se mueva en la rampa |
| Zumbador activo | Avisos y baliza de recuperación. Verificar que suene con la tensión de la batería, 3 V a 4,2 V. |
| Transistor NPN | Por ejemplo 2N3904, BC547 o 2N2222. Enciende el zumbador. |
| Resistencias de 1 kΩ y 10 kΩ | Para el transistor del zumbador |
| Diodo 1N4148 | Solo si el zumbador es de tipo magnético |
| Dos LED con una resistencia de 1 kΩ cada uno | Solo para el banco: muestran las órdenes de abrir los paracaídas |
| Batería LiPo 1S (3,7 V) a `VSYS` | `VSYS` acepta de 1,8 a 5,5 V. Ver advertencias. |

## Conexiones

Ya funcionaron en la placa los sensores, el interruptor, el zumbador y los LED. La SD grabó un log de banco con un módulo SD/TF Board V1.6.2, escribiendo desde el segundo núcleo: en 30 minutos armada, la tarjeta se trabó hasta 128 ms y la IMU no tuvo intervalos de más de 10,18 ms. Los buses son los que `arduino-pico` usa por defecto para `Wire` y `SPI`, así que no
hace falta configurarlos.

| Función | GPIO | Pin físico | Notas |
|---|---|---|---|
| I2C SDA | GP4 | 6 | MPU6050 (`0x68`) y BMP280 (`0x76`) en el mismo bus |
| I2C SCL | GP5 | 7 | |
| MPU6050 INT | GP6 | 9 | Reservado, para usar la FIFO a futuro |
| Interruptor de armado | GP14 | 19 | `INPUT_PULLUP`; cerrado a GND = armado. Si se corta un cable, lee "desarmado". |
| Zumbador | GP15 | 20 | A través de un transistor. Ver [Zumbador](#zumbador). |
| SD MISO | GP16 | 21 | |
| SD CS | GP17 | 22 | |
| SD SCK | GP18 | 24 | |
| SD MOSI | GP19 | 25 | |
| LED del paracaídas de estabilización | GP20 | 26 | Ver [LED de los paracaídas](#led-de-los-paracaídas) |
| LED del paracaídas principal | GP21 | 27 | |
| GND para los LED | GND | 28 | |
| LED de estado | GP25 | — | El de la placa |
| 3,3 V para los módulos | `3V3(OUT)` | 36 | Alimenta el MPU6050, el BMP280 y la SD |
| Batería | `VSYS` | 39 | |
| GND | GND | 38 | Hay varios; todos los módulos comparten masa |

## Zumbador

El zumbador no va directo al pin, porque puede consumir más corriente de la que conviene sacar de un GPIO. El pin enciende un
transistor, y el transistor enciende el zumbador. Se alimenta de `VSYS` para que el ruido al encenderse no llegue a los 3,3 V de
los sensores.

```text
VSYS (pin 39) ────────────────┬───────────┐
                              │ +         │ cátodo (la banda)
                          [zumbador]   [1N4148]   solo si es magnético
                              │ −         │ ánodo
                              ├───────────┘
                              │
                              C
GP15 (pin 20) ──[1 kΩ]──┬──── B   transistor NPN
                        │     E
                     [10 kΩ]  │
                        │     │
GND (pin 18) ───────────┴─────┘
```

- **Resistencia de 1 kΩ:** limita la corriente que sale del pin.
- **Resistencia de 10 kΩ:** mantiene el transistor apagado mientras el pin no está configurado, por ejemplo al arrancar.
- **Patas del transistor:** el orden de C, B y E cambia según el modelo. Verificarlo en su hoja de datos.
- **Polaridad del zumbador:** el positivo suele estar marcado con `+` y ser la pata más larga. Al revés, no suena.
- **Volumen:** con USB, `VSYS` está cerca de 5 V, y con la batería baja a unos 3 V a 4,2 V, así que puede sonar más bajo. Hay que
  probarlo también con batería.

## LED de los paracaídas

Muestran en el banco las órdenes de abrir cada paracaídas, sin ninguna carga. Cada orden enciende su LED durante 1 s.

```text
GP20 (pin 26) ──[1 kΩ]──(+) LED (−)──┐
GP21 (pin 27) ──[1 kΩ]──(+) LED (−)──┴── GND (pin 28)
```

La pata `+` del LED es la más larga. **Un pin no puede disparar una carga:** los paracaídas serán con pólvora, y para eso hace falta
un circuito de disparo propio. Ver [Antes de conectar un paracaídas](../docs/state-machine.md#antes-de-conectar-un-paracaídas).

## Advertencias

- **Todo a 3,3 V.** No conectar módulos a 5 V: con un único riel de 3,3 V los pull-ups de I2C quedan a la tensión
  correcta.
- **Módulos de SD pensados para 5 V:** muchos traen un regulador que necesita unos 5 V en su entrada y pueden no
  funcionar alimentados con 3,3 V. Conviene uno sin regulador. El HW-125 que ya tenemos es de este tipo: sirve solo para el
  banco, alimentado desde `VBUS`. En vuelo no hay 5 V, así que hace falta un módulo de 3,3 V.
- **BMP280:** con `SDO` a GND responde en `0x76`, que es lo que asume el firmware. Con `SDO` a 3,3 V responde en `0x77`.
- **USB y batería a la vez:** el USB también alimenta `VSYS`. Poner un diodo Schottky entre la batería y `VSYS` para
  no conectarlas directamente. Es la situación normal al probar en el banco.
- **Latencia de la SD:** algunas tarjetas se traban 100–250 ms al escribir. Si el mismo bucle lee sensores
  y escribe, se pierden muestras, y los timestamps lo hacen visible. Mitigaciones, de la más simple a la más compleja:
  1. Tarjeta de marca y archivo pre-asignado.
  2. Buffer circular en RAM, que ahora sobra.
  3. Escribir la SD desde el segundo núcleo y dejar el primero para sensores y lógica de vuelo. Es lo que hace el firmware
     ([ADR 0010](../docs/adr/0010-la-sd-se-escribe-desde-el-segundo-nucleo.md)).

## Uso de recursos

El firmware actual ocupa unos 68 KB de flash y unos 17 KB de RAM. Memoria y flash ya no son una restricción de diseño en esta etapa. Lo que sí hay que medir es **tiempo**: la duración del loop y la latencia de la
SD (paso 1.5 del [roadmap](../docs/roadmap.md)).
