# Máquina de estados de vuelo

Vive en `firmware/lib/core/` y es código puro: recibe muestras en unidades SI, el tiempo y el estado del
interruptor de armado, y devuelve el estado y las transiciones. No conoce sensores, pines ni dónde se guarda el log.

## Estados

| Estado | Identificador en código y log | Valor | Qué pasa |
|---|---|---|---|
| ENCENDIDA | `POWERED_ON` | 0 | Autodiagnóstico de sensores y log. Espera el armado. |
| ARMADA | `ARMED` | 1 | En la rampa, calibrada y lista. Log a tasa completa. |
| EN VUELO | `IN_FLIGHT` | 2 | Despegue detectado: propulsión e inercia. |
| APOGEO | `APOGEE` | 3 | Punto más alto. Se da la orden de abrir el paracaídas de estabilización (*drogue*). |
| ESTABILIZACIÓN | `STABILIZATION` | 4 | Baja rápido con el *drogue*, hasta la altura de abrir el principal. |
| DESCENSO | `DESCENT` | 5 | Se da la orden de abrir el paracaídas principal. Baja lento hasta tocar tierra. |
| ESPERA | `WAITING` | 6 | En tierra, esperando la recuperación. Baliza sonora. |

```mermaid
stateDiagram-v2
    [*] --> POWERED_ON
    POWERED_ON --> ARMED: interruptor cerrado + autodiagnóstico OK + calibración en rampa
    ARMED --> POWERED_ON: interruptor abierto
    ARMED --> IN_FLIGHT: despegue (aceleración o altura)
    IN_FLIGHT --> APOGEE: altura bajando o timeout
    APOGEE --> STABILIZATION: acción de apogeo hecha
    STABILIZATION --> DESCENT: altura de abrir el principal o timeout
    DESCENT --> WAITING: aterrizaje detectado o timeout
```

## Transiciones

Cada transición queda registrada en el stream `state` con un `reason` (enum `reason` del log).

| Desde → Hacia | Guarda | `reason` |
|---|---|---|
| — → POWERED_ON | arranque | `BOOT` |
| POWERED_ON → ARMED | interruptor cerrado durante `arm_debounce_ms` **y** autodiagnóstico OK **y** calibración en rampa completa (ver abajo) | `ARM_SWITCH_ON` |
| ARMED → POWERED_ON | interruptor abierto durante `arm_debounce_ms` | `ARM_SWITCH_OFF` |
| ARMED → IN_FLIGHT | \|a\| > `launch_g` sostenido durante `launch_ms` | `LAUNCH_ACCEL` |
| ARMED → IN_FLIGHT | respaldo: altura > `launch_alt_m` | `LAUNCH_BARO` |
| IN_FLIGHT → ARMED | pasaron `apogee_lockout_ms` desde el despegue sin [confirmar el vuelo](#confirmación-del-vuelo) | `LAUNCH_NOT_CONFIRMED` |
| IN_FLIGHT → APOGEE | vuelo confirmado **y** pasaron `apogee_lockout_ms` desde el despegue **y** la altura está `apogee_drop_m` por debajo del máximo durante `apogee_samples` muestras seguidas | `APOGEE_BARO` |
| IN_FLIGHT → APOGEE | respaldo: pasaron `apogee_timeout_ms` desde el despegue | `APOGEE_TIMEOUT` |
| APOGEE → STABILIZATION | se dio la orden de abrir el *drogue* | `APOGEE_ACTION_DONE` |
| STABILIZATION → DESCENT | pasaron `main_delay_ms` desde el apogeo **y** la altura está por debajo de `main_alt_m` durante `main_samples` muestras seguidas | `MAIN_ALTITUDE` |
| STABILIZATION → DESCENT | respaldo: pasaron `main_timeout_ms` desde el apogeo | `MAIN_TIMEOUT` |
| IN_FLIGHT → APOGEE | solo [sin barómetro](#sin-barómetro): pasaron `apogee_lockout_ms` **y** la velocidad vertical inercial no es positiva durante `apogee_samples` muestras de la IMU seguidas | `APOGEE_IMU` |
| STABILIZATION → DESCENT | solo sin barómetro: pasaron `main_delay_ms` desde el apogeo | `MAIN_DELAY` |
| DESCENT → WAITING | la altura varía menos de `landed_alt_m` durante `landed_window_ms` **y** \|a\| ≈ 1 g | `LANDED` |
| DESCENT → WAITING | respaldo: pasaron `landed_timeout_ms` desde el apogeo | `LANDED_TIMEOUT` |

Notas:

- **Autodiagnóstico:** el `WHO_AM_I` del IMU es `0x68` (MPU6050) o `0x70` (MPU6500), el `chip_id` del BMP280 es `0x58` y el archivo
  de log está abierto. Si falla, se queda en POWERED_ON y lo indica con el buzzer.
- **Calibración en rampa:** al cerrar el interruptor, el cohete tiene que estar quieto durante `calib_ms`. En
  ese tiempo se promedian el bias del giróscopo y la presión de referencia `p0`, y el resultado se escribe en
  el stream `calib`. Si se mueve, la calibración vuelve a empezar sola (ver [Armado](#armado)). Se hace en la rampa (no al encender) para que `p0` corresponda al punto de lanzamiento.
  Ver [Armado](#armado).
- **Una vez en vuelo, el interruptor se ignora.** No se puede desarmar en el aire.
- **Ningún disparo sin [confirmar el vuelo](#confirmación-del-vuelo).**
- **El bloqueo después del despegue** (`apogee_lockout_ms`) evita falsos apogeos por transitorios de presión
  durante la propulsión. La altura máxima se empieza a medir al terminar el bloqueo, para que un transitorio
  tampoco pueda fijarla.
- **Las órdenes a los paracaídas** salen una sola vez por vuelo: al entrar en APOGEE y en DESCENT, y antes de escribir en el
  log, que puede bloquear. La máquina de estados solo decide. El controlador las pasa a dos `IParachuteOutput`, que esconden
  el mecanismo, y la transición en el stream `state` es el registro de la orden. No dice si el paracaídas se abrió.
- **El *drogue* y el principal nunca salen juntos:** si el apogeo queda por debajo de `main_alt_m`, el principal espera
  `main_delay_ms`. El timeout del principal es un respaldo para un barómetro que falla: abrirlo demasiado alto solo hace que
  el cohete derive más, pero abrirlo demasiado tarde puede hacer que llegue al suelo sin frenar.
- **Arranque:** el registro de `BOOT` en el stream `state` tiene `from` y `to` en `POWERED_ON`, porque el enum no
  tiene un valor para "sin estado".
- **Si falla el log, la máquina de estados sigue funcionando:** depende de los sensores, no del log.
- |a| es la norma del vector de aceleración. No depende de la orientación de montaje y en reposo vale ≈ 1 g.

## Parámetros (`flight_config`)

Sus valores por defecto están en la sección `flight` de [constants.jsonc](../shared/constants.jsonc), y son provisorios: hay que
ajustarlos con pruebas de banco y, más adelante, con el simulador. Cada log guarda en su header los valores con los que voló.

| Parámetro | Uso |
|---|---|
| `arm_debounce_ms` | antirrebote del interruptor |
| `calib_ms` | tiempo quieto para calibrar en la rampa |
| `use_baro` | `false` en la versión [sin barómetro](#sin-barómetro) |
| `pad_rest_tolerance_g` | sin barómetro: cuánto se puede apartar \|a\| de 1 g para considerar que el cohete está en reposo |
| `pad_rest_ms` | sin barómetro: tiempo en reposo que vuelve a cero la integración, después de un golpe |
| `pad_level_ms` | sin barómetro: constante de tiempo del filtro que toma la dirección de la gravedad en la rampa |
| `calib_gyro_spread_dps` | diferencia máxima, en °/s, entre la lectura más alta y la más baja de cada eje del giróscopo durante la calibración |
| `launch_g` | umbral de aceleración para detectar el despegue |
| `launch_ms` | tiempo que se tiene que sostener |
| `launch_alt_m` | respaldo barométrico del despegue |
| `prepare_after_launch_ms` | tiempo mínimo desde el despegue hasta que las salidas que disparan se preparan, por ejemplo cargando el banco |
| `confirm_alt_m` | altura que el cohete tiene que alcanzar antes de que pase `apogee_lockout_ms` para confirmar el vuelo |
| `apogee_lockout_ms` | sin detección de apogeo después del despegue |
| `apogee_drop_m` | caída respecto de la altura máxima |
| `apogee_samples` | muestras seguidas que confirman la caída |
| `apogee_timeout_ms` | apogeo forzado por tiempo |
| `main_alt_m` | altura de abrir el paracaídas principal |
| `main_delay_ms` | tiempo mínimo entre el apogeo y el principal |
| `main_samples` | muestras seguidas que confirman la altura |
| `main_timeout_ms` | principal forzado por tiempo desde el apogeo |
| `landed_alt_m` | variación máxima de altura para considerar que aterrizó |
| `landed_window_ms` | ventana de estabilidad |
| `landed_accel_tolerance_g` | desvío máximo de \|a\| respecto de 1 g para considerar que aterrizó |
| `landed_gyro_dps` | sin barómetro: rotación máxima, en °/s, para considerar que aterrizó |
| `landed_timeout_ms` | aterrizaje forzado por tiempo |

## Tasa de log por estado

Los períodos están en la sección `rates` de [constants.jsonc](../shared/constants.jsonc), con este prefijo según el estado:

| Estado | Prefijo |
|---|---|
| POWERED_ON | `powered_on_` |
| ARMED, IN_FLIGHT, APOGEE, STABILIZATION, DESCENT | `full_` |
| WAITING | `waiting_`. La IMU no se lee. |

Desde ARMED se loguea a tasa completa, así el despegue queda registrado sin necesitar un buffer
pre-disparo. Es lo más simple: la espera en la rampa ocupa espacio en la SD, pero sobra.

## Armado

**El cohete tiene que estar en reposo durante la calibración.** Antes de que el firmware lo comprobara, 2 de 4 armados a mano en el banco
quedaron con errores de 2,1 y 5,6 °/s en el bias del giróscopo, y los otros 2 con hasta 0,25 °/s.

**Cómo lo comprueba:** durante la calibración guarda, para cada eje del giróscopo, la lectura más alta y la más baja. Si en algún eje
se separan más de `calib_gyro_spread_dps`, el cohete se movió: descarta todo lo promediado, incluida la presión, y vuelve a contar
`calib_ms` desde esa muestra. Arma recién cuando pasa `calib_ms` entero sin moverse.

- **Mide la diferencia y no el valor:** el bias de un giróscopo quieto puede ser de varios °/s, y es justamente lo que se calibra. La
  diferencia no depende del bias, solo del ruido y del movimiento.
- **Acota el error:** el bias es el promedio de las muestras, así que queda a menos de `calib_gyro_spread_dps` de cualquiera de ellas.
- **Solo mira el giróscopo:** lo que se calibra es el bias del giróscopo y `p0`. Un empujón sin rotación no los arruina, y en la práctica
  mover el cohete con la mano siempre lo rota algo.
- **No detecta un giro lento y constante** durante toda la ventana, porque la diferencia queda chica. Es improbable a mano.
- **Si nunca queda quieto, no arma**, por ejemplo con mucho viento en la rampa. Sigue con 1 pitido cada 2 s aunque el interruptor esté
  cerrado, y el stream `status` lo muestra con `arm_switch` activo en POWERED_ON. Hay que medir en la rampa cuánto se mueve, y ajustar el
  umbral si hace falta: cada log guarda el que usó.
- En POWERED_ON la IMU se lee a 10 Hz, así que la ventana tiene unas 20 muestras.

**Entrada de armado:** en la placa de vuelo es un plug "remove before flight". Un plug con la punta y el cuerpo puenteados va en un jack
entre GP14 y GND: puesto, desarma, y al sacarlo, arma (`GpioPlugArmInput`). En este documento, "interruptor cerrado" quiere decir
armado, así que con el plug equivale a **plug afuera**. `main.cpp` elige la implementación: `GpioArmInput` es un interruptor que arma
cerrado.

- **Un cable cortado se lee como el plug afuera.** Para que un jack desconectado o mal soldado no arme, solo arma después de haber visto el
  plug puesto desde el encendido. Si un cable se corta después, el cohete se arma igual.
- **Hay que encender con el plug puesto.** Si se enciende sin el plug, no arma hasta ponerlo y volver a sacarlo.

1. **Antes de armar:** con el plug puesto, dejar el cohete quieto, con 1 pitido corto cada 2 s.
2. **Sacar el plug:** con suavidad. La calibración empieza `arm_debounce_ms` después.
3. **Después de sacarlo:** no tocar ni mover el cohete hasta oír 2 pitidos cortos. Tarda al menos `arm_debounce_ms` + `calib_ms`, y más
   si se movió.
4. **Si se movió antes de esos 2 pitidos:** no hace falta volver a poner el plug. Basta con dejarlo quieto: la calibración vuelve a empezar
   sola.
5. **Para desarmar en la rampa:** volver a poner el plug.

## Sonidos

El zumbador y el LED de la placa siguen el mismo ritmo, que depende del estado. Lo decide `core/flight/indicator_pattern`, y
`IIndicator` solo enciende y apaga.

| Situación | Ritmo | Qué significa |
|---|---|---|
| Arranque | 1 pitido de 0,2 s | La placa arrancó. Suena antes de los sensores y del log, así que no depende de ellos. |
| POWERED_ON, autodiagnóstico fallido | 5 pitidos por segundo | Falta un sensor o el log: no se puede armar. |
| POWERED_ON | 1 pitido corto cada 2 s | Todo bien, sin armar. |
| ARMED | 2 pitidos cortos cada 2 s | Armada, calibrada y lista. |
| IN_FLIGHT, APOGEE, STABILIZATION, DESCENT | Silencio | Nadie lo oye en el aire, y así ahorra batería para la baliza. |
| WAITING | 0,5 s de sonido cada 2 s | Baliza para encontrar el cohete. |

## Confirmación del vuelo

Un despegue (más de `launch_g` durante `launch_ms`) no alcanza para disparar: también lo cumple un golpe, una caída o alguien que levanta
el cohete de un tirón. Antes de que termine `apogee_lockout_ms`, el cohete tiene que haber subido `confirm_alt_m`. Si no, vuelve a ARMED
con `LAUNCH_NOT_CONFIRMED`, sin disparar nada, y el interruptor de armado vuelve a contar.

- **Alcanza con cualquiera de las dos alturas:** la barométrica o la [inercial](#sin-barómetro). Así, un sensor que falla no puede
  frenar un vuelo real. La inercial se calcula en las dos versiones.
- **Está pensada para no molestar a un vuelo real.** En el modelo de OpenRocket del cohete final (H68), pasa los 10 m a los 1,15 s del
  encendido y a los 3 s va por los 98 m. En cambio, en una prueba en la placa, un tirón de 7 g con la mano subió unos 2 m.
- **El apogeo por tiempo** (`apogee_timeout_ms`) también necesita el vuelo confirmado.

## Disparo con el banco

En la placa Argentum, cada paracaídas lo abre un nicrom que se enciende con el banco de capacitores. Lo maneja `BankParachuteOutput`,
una salida por nicrom sobre un mismo `CapacitorBank`. La lógica es pura, en `core/firing/bank_sequencer`, con los parámetros de la
sección `firing` de [constants.jsonc](../shared/constants.jsonc).

**Cuándo se carga:**

- **Al [confirmar el vuelo](#confirmación-del-vuelo)**, no antes, y cuando pasaron al menos `prepare_after_launch_ms` desde el
  despegue (0 en vuelo, así que carga al confirmar). En la rampa el banco está vacío: un golpe, un error o una falla de
  software no tienen con qué encender nada. La confirmación llega poco más de 1 s después del encendido (H68), y el banco llega a 8,8 V en 0,25 s,
  así que está listo segundos antes del apogeo.
- **Se mantiene cargado hasta el apogeo.** La batería de 9 V compensa lo que pierden los capacitores (unos 0,1 V/s).
- **Se recarga entre el drogue y el principal.**
- **Deja de cargar al aterrizar** (WAITING). El banco no tiene resistencia de descarga: lo que quede, queda. Hay que tratarlo como
  cargado hasta medirlo.

**Cada disparo:**

1. **Carga** hasta `min_fire_v` (6 V). Si no llega en `max_charge_wait_ms` (2 s), dispara igual: es mejor intentarlo que no abrir.
2. **Corta la carga** y espera `charge_off_settle_ms` (50 ms), para que la batería de 9 V no alimente el nicrom.
3. **Prende el nicrom** durante `pulse_ms` (1 s). El banco se vacía en unos 100 ms.
4. **Vuelve a cargar** para el otro nicrom.

**Garantías:**

- **Nunca hay dos nicrom prendidos a la vez,** ni un nicrom con la carga prendida.
- **Cada nicrom se enciende una sola vez.**
- **Si el principal se pide durante el pulso del drogue, espera** al final del pulso y a la recarga. Con `main_delay_ms` en 2 s no
  hace falta: el pulso del drogue termina a 1,05 s y el banco ya está cargado cuando llega el pedido.

- **Después del último nicrom deja de cargar,** para que nadie tenga que manipular un banco cargado al recuperar el cohete.

`GpioParachuteOutput`, que pone un pin en alto sin cargar nada, sigue disponible para un LED en una protoboard.

### Ensayo en el banco

El env `pico2-sd-ensayo` sirve para probar en la mesa todo el camino hasta los nicrom: el plug, la calibración, la detección del
despegue, la carga del banco y los dos disparos. **Nunca para volar.** Es la versión sin barómetro con tres cambios en `main.cpp`:

| Qué | Vuelo | Ensayo |
|---|---|---|
| Confirmación del vuelo | subir `confirm_alt_m` (10 m) | inmediata: un tirón con la mano alcanza |
| Carga del banco | al confirmar el vuelo | a los **18 s** del despegue, 2 s antes del nicrom 1 (`prepare_after_launch_ms`) |
| Drogue (nicrom 1) | apogeo por la IMU | **20 s** después del despegue (`APOGEE_TIMEOUT`) |
| Principal (nicrom 2) | `main_delay_ms` después del apogeo | **2 s** después del nicrom 1 |

El log dice `"target":"pico2-ensayo"` en su header, para no confundirlo con un vuelo.

**Ojo:** una vez armada, cualquier tirón o golpe de más de `launch_g` durante `launch_ms` arranca la cuenta, y el plug ya no la frena.
Para abortar, desconectar la batería de 9 V: el firmware espera la carga 2 s y pulsa igual, pero con el banco vacío no pasa nada.

## Sin barómetro

El env `pico2-sd-imu` vuela solo con la IMU: el barómetro no se inicia, no se lee y no se loguea, y el autodiagnóstico no lo pide.
Es para un vuelo de prueba cuyo objetivo es medir el apogeo, sin depender de a qué altura llegue el cohete. `main.cpp` lo elige
con `use_baro` en `false`, y la versión con barómetro sigue igual.

| Qué | Con barómetro | Sin barómetro |
|---|---|---|
| Calibración | bias del giróscopo y `p0` | solo el bias del giróscopo |
| Despegue | aceleración, o altura como respaldo | solo aceleración |
| Apogeo | la altura baja `apogee_drop_m` | la velocidad vertical inercial deja de ser positiva (`APOGEE_IMU`) |
| Principal | la altura baja de `main_alt_m` | `main_delay_ms` después del apogeo (`MAIN_DELAY`) |
| Aterrizaje | altura estable y \|a\| ≈ 1 g | \|a\| ≈ 1 g y rotación por debajo de `landed_gyro_dps` durante `landed_window_ms` |
| `alt_cm` del stream `status` | altura barométrica | altura inercial hasta el apogeo, y después queda fija en ese valor |

Los respaldos por tiempo (`apogee_timeout_ms` y `landed_timeout_ms`) son los mismos.

**Velocidad inercial** (`core/flight/inertial`):

1. **En la rampa:** con \|a\| a 1 g ± `pad_rest_tolerance_g`, toma la dirección de la gravedad con un filtro pasa-bajos y deja la
   velocidad y la altura en 0. Solo esas muestras cuentan como gravedad: el empuje nunca.
2. **Desde la primera muestra fuera del reposo:** gira la actitud con el giróscopo, ya sin bias, lleva la aceleración a la vertical,
   le resta la gravedad medida en la rampa e integra. No depende de `launch_g`: el H68 arranca suave y vibra alrededor de 2 g, y
   volver a cero en cada muestra por debajo perdía la velocidad del primer tramo. La velocidad vuelve a 0 solo si el cohete queda en
   reposo `pad_rest_ms` seguidos, como después de un golpe que no llegó a ser despegue.
3. **Resultado:**
   - **Funciona montada de cualquier lado,** porque la vertical sale de la gravedad medida, no del montaje.
   - **El error crece con el tiempo,** así que sirve para los segundos entre el despegue y el apogeo, no para el descenso.
   - **En la simulación del cohete final (H68)** detectó el apogeo entre 0 y 0,2 s después del real, nunca antes, con 10 semillas. La
     altura estimada quedó entre −1 % y +5 % de la real (207 a 219 m, contra 209,6 m). Con barómetro lo detecta unos 0,7 s tarde.

**Qué no hace:** el principal abre `main_delay_ms` después del *drogue*, sin importar la altura. Abrirlo tan arriba hace que el cohete
derive más con el viento.

## Antes de conectar un paracaídas

`main.cpp` usa `BankParachuteOutput`: con la batería de 9 V conectada, la placa enciende los nicrom. Con cargas de pólvora ya voló
una vez, el 2026-11-22 ([informe](vuelos/README.md)).

Hecho:

- **Exigir evidencia de vuelo:** ver [Confirmación del vuelo](#confirmación-del-vuelo).
- **Disparar con el banco:** ver [Disparo con el banco](#disparo-con-el-banco). La secuencia completa se probó en la placa con
  nicrom y sin pólvora, con el [ensayo en el banco](#ensayo-en-el-banco).
- **Ajustar los tiempos y las alturas** al vuelo esperado del cohete final (H68), del modelo de OpenRocket del equipo.

Falta, antes del próximo vuelo:

- **No armar con la IMU fallando.** En el primer vuelo la placa armó con la IMU sin responder. La calibración termina cuando pasó
  `calib_ms` y llegó al menos una muestra de la IMU, aunque sea la única. El autodiagnóstico solo mira si la IMU arrancó, no si
  sigue respondiendo, así que la placa siguió armada 30 s sin IMU.
- **Guardar en el log la tensión del banco, la de VSYS y los pulsos de disparo.** En el primer vuelo el main no explotó, y sin esos
  datos no se puede saber si su nicrom recibió corriente.
- **Reforzar la detección del apogeo con barómetro.** Un pico de presión breve después de `apogee_lockout_ms` puede disparar un
  apogeo falso con el cohete todavía subiendo. En simulación ayudaron un veto con la velocidad integrada de la IMU y más muestras de
  confirmación. La versión sin barómetro no tiene este problema.
- **Seguridad física:** un corte físico de la energía de disparo, independiente del software y de la electrónica, y prueba de
  continuidad de los nicrom. Nunca armar pirotecnia solo por software.

## A futuro

- Dividir IN_FLIGHT en **propulsado** e **inercial**. Hace falta para el control en vuelo.
