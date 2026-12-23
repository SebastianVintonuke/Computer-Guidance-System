# hardware

Componentes, conexiones y restricciones del hardware de cada etapa. Acá van a ir también los esquemáticos
(KiCad), fotos y la lista de materiales detallada.

## Etapa 1 — La placa Argentum

La placa de vuelo es la del equipo: una sola placa de una cara, grabada a mano, con componentes de agujero pasante, que va a lo
largo del tubo. Tiene todo lo de abajo, incluido el circuito de disparo. Las baterías van fuera de la placa. Su diseño en KiCad
todavía no está en este repo.

## Lista de materiales

| Componente | Notas |
|---|---|
| Raspberry Pi Pico 2 H (RP2350) | 520 KB de RAM, 4 MB de flash, 150 MHz, doble núcleo. Lógica de **3,3 V**. |
| IMU de 6 ejes, I2C | La de la placa es una MPU6500 (`WHO_AM_I` 0x70), no una MPU6050 original. El driver acepta las dos. |
| BMP280 | Barómetro, I2C, de 3,3 V. No voló: ver [advertencias](#advertencias). |
| Módulo microSD por SPI | **De 3,3 V, sin regulador.** Voló con un SD/TF Board V1.6.2. Tarjeta FAT32 de 32 GB o menos, de marca. |
| Jack de audio y plug "remove before flight" | Arma el cohete. El plug tiene la punta y el cuerpo puenteados. Ver [Armado](../docs/state-machine.md#armado). |
| Zumbador activo | Avisos y baliza de recuperación. Verificar que suene con la tensión de la batería, 3 V a 4,2 V. |
| Transistor NPN | Por ejemplo 2N3904, BC547 o 2N2222. Enciende el zumbador. |
| Resistencias de 1 kΩ y 10 kΩ | Para el transistor del zumbador |
| Diodo 1N4148 | Solo si el zumbador es de tipo magnético |
| Banco de capacitores, con su batería de 9 V | Enciende los nicrom de los paracaídas. Ver [Circuito de disparo](#circuito-de-disparo). |
| Un MOSFET y un LED de fase por nicrom | El LED se enciende junto con su nicrom, así que el disparo también se ve sin cargas. |
| Batería LiPo 1S (3,7 V) a `VSYS` | `VSYS` acepta de 1,8 a 5,5 V. Ver advertencias. |

## Conexiones

Todo esto funcionó en la placa y en el vuelo del 2026-11-22, salvo el BMP280. Los buses son los que `arduino-pico` usa por
defecto para `Wire` y `SPI`, así que no hace falta configurarlos. Los pines están en
[board_pins.h](../firmware/targets/pico2/board_pins.h).

| Función | GPIO | Pin físico | Notas |
|---|---|---|---|
| I2C SDA | GP4 | 6 | IMU (`0x68`) y BMP280 (`0x76`) en el mismo bus |
| I2C SCL | GP5 | 7 | |
| INT de la IMU | GP6 | 9 | Reservado, para usar la FIFO a futuro. La placa Argentum no lo conecta. |
| Plug de armado | GP14 | 19 | `INPUT_PULLUP`. Con el plug puesto lee GND y desarma; al sacarlo, arma. Un cable cortado se lee como el plug afuera. |
| Zumbador | GP15 | 20 | A través de un transistor. Ver [Zumbador](#zumbador). |
| SD MISO | GP16 | 21 | |
| SD CS | GP17 | 22 | |
| SD SCK | GP18 | 24 | |
| SD MOSI | GP19 | 25 | |
| Nicrom 1, drogue | GP20 | 26 | Compuerta de su MOSFET y LED de fase. Ver [Circuito de disparo](#circuito-de-disparo). |
| Nicrom 2, principal | GP21 | 27 | |
| Carga del banco | GP22 | 29 | En alto, la batería de 9 V carga el banco. `main.cpp` lo pone en bajo antes que nada. |
| Tensión del banco | GP26 (ADC0) | 31 | A través de un divisor de 18 kΩ sobre 10 kΩ |
| LED de estado | GP25 | — | El de la placa |
| 3,3 V para los módulos | `3V3(OUT)` | 36 | Alimenta la IMU, el BMP280 y la SD |
| Batería | `VSYS` | 39 | |
| GND | GND | 38 | Hay varios; todos los módulos comparten masa |

La placa también lleva GP7, GP8 y GP9 a su circuito de disparo, pero el firmware no los usa.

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

## Circuito de disparo

Cada paracaídas se abre con una carga de pólvora que enciende un nicrom. La corriente sale de un banco de capacitores
(unos 23,5 mF), que carga una batería de 9 V aparte, no la LiPo.

- **Carga:** GP22 enciende la llave entre la batería de 9 V y el banco. El banco llega a unos 8,8 V en 0,25 s.
- **Medición:** GP26 lee la tensión del banco a través del divisor de 18 kΩ sobre 10 kΩ. El ADC llega como máximo a 9,24 V,
  así que el banco puede estar un poco más alto que lo que se lee.
- **Disparo:** GP20 o GP21 encienden el MOSFET de su nicrom, que vacía el banco en unos 100 ms. En las pruebas de banco cada
  nicrom tuvo un pico de 12 a 18 A, y VSYS no bajó de 4,1 V.
- **Sin resistencia de descarga:** el banco tarda en perder la carga, unos 0,1 V/s. Hay que tratarlo como cargado hasta medirlo.

Cuándo carga y cómo dispara el firmware: [Disparo con el banco](../docs/state-machine.md#disparo-con-el-banco).

## Advertencias

- **Todo a 3,3 V.** No conectar módulos a 5 V: con un único riel de 3,3 V los pull-ups de I2C quedan a la tensión
  correcta.
- **Módulos de SD pensados para 5 V:** muchos traen un regulador que necesita unos 5 V en su entrada y pueden no
  funcionar alimentados con 3,3 V. Conviene uno sin regulador. El HW-125 que ya tenemos es de este tipo: sirve solo para el
  banco, alimentado desde `VBUS`. En vuelo no hay 5 V, así que hace falta un módulo de 3,3 V.
- **BMP280:** con `SDO` a GND responde en `0x76`, que es lo que asume el firmware. Con `SDO` a 3,3 V responde en `0x77`. En la
  placa Argentum, con el módulo puesto, SDA y SCL quedaban en 0 y ningún sensor respondía. Sin él, la IMU respondía bien. Por eso
  el primer vuelo usó la versión sin barómetro.
- **El USB y el BMP280 no entran a la vez** en la placa Argentum.
- **Cableado de la IMU:** en la rampa del primer vuelo dejó de responder cuatro veces por I2C, y se recuperó sola. Hay que
  asegurarlo antes del próximo.
- **Golpe al aterrizar:** en el primer vuelo el impacto arrancó la lectora de SD de la placa.
- **USB y batería a la vez:** el USB también alimenta `VSYS`. Poner un diodo Schottky entre la batería y `VSYS` para
  no conectarlas directamente. Las versiones del diseño de la placa Argentum que se revisaron no lo tenían: hasta confirmarlo,
  no conectar las dos a la vez.
- **Latencia de la SD:** algunas tarjetas se traban 100–250 ms al escribir. Si el mismo bucle lee sensores
  y escribe, se pierden muestras, y los timestamps lo hacen visible. Mitigaciones, de la más simple a la más compleja:
  1. Tarjeta de marca y archivo pre-asignado.
  2. Buffer circular en RAM, que ahora sobra.
  3. Escribir la SD desde el segundo núcleo y dejar el primero para sensores y lógica de vuelo. Es lo que hace el firmware
     ([ADR 0010](../docs/adr/0010-la-sd-se-escribe-desde-el-segundo-nucleo.md)).

## Uso de recursos

La versión de vuelo (`pico2-vuelo`) ocupa unos 88 KB de flash y unos 52 KB de RAM, 32 KB de ellos para la cola del log. Memoria y
flash no son una restricción de diseño en esta etapa. Lo que sí hay que vigilar es el **tiempo**: en una prueba de 30 minutos
armada, el loop tardó como máximo 0,54 ms, la tarjeta se trabó hasta 128 ms y la IMU no tuvo intervalos de más de 10,18 ms.
