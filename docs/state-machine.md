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
| IN_FLIGHT → APOGEE | pasaron `apogee_lockout_ms` desde el despegue **y** la altura está `apogee_drop_m` por debajo del máximo durante `apogee_samples` muestras seguidas | `APOGEE_BARO` |
| IN_FLIGHT → APOGEE | respaldo: pasaron `apogee_timeout_ms` desde el despegue | `APOGEE_TIMEOUT` |
| APOGEE → STABILIZATION | se dio la orden de abrir el *drogue* | `APOGEE_ACTION_DONE` |
| STABILIZATION → DESCENT | pasaron `main_delay_ms` desde el apogeo **y** la altura está por debajo de `main_alt_m` durante `main_samples` muestras seguidas | `MAIN_ALTITUDE` |
| STABILIZATION → DESCENT | respaldo: pasaron `main_timeout_ms` desde el apogeo | `MAIN_TIMEOUT` |
| DESCENT → WAITING | la altura varía menos de `landed_alt_m` durante `landed_window_ms` **y** \|a\| ≈ 1 g | `LANDED` |
| DESCENT → WAITING | respaldo: pasaron `landed_timeout_ms` desde el apogeo | `LANDED_TIMEOUT` |

Notas:

- **Autodiagnóstico:** el `WHO_AM_I` del IMU es `0x68` (MPU6050) o `0x70` (MPU6500), el `chip_id` del BMP280 es `0x58` y el archivo
  de log está abierto. Si falla, se queda en POWERED_ON y lo indica con el buzzer.
- **Calibración en rampa:** al cerrar el interruptor, el cohete tiene que estar quieto durante `calib_ms`. En
  ese tiempo se promedian el bias del giróscopo y la presión de referencia `p0`, y el resultado se escribe en
  el stream `calib`. Se hace en la rampa (no al encender) para que `p0` corresponda al punto de lanzamiento.
  Ver [Armado](#armado).
- **Una vez en vuelo, el interruptor se ignora.** No se puede desarmar en el aire.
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
| `launch_g` | umbral de aceleración para detectar el despegue |
| `launch_ms` | tiempo que se tiene que sostener |
| `launch_alt_m` | respaldo barométrico del despegue |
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

**El cohete tiene que estar en reposo durante la calibración.** El firmware no comprueba que esté quieto: promedia lo que mida
durante `calib_ms`, aunque se mueva. En el banco, 2 de 4 armados a mano quedaron con errores de 2,1 y 5,6 °/s en el bias del giróscopo,
y los otros 2 con hasta 0,25 °/s.

1. **Antes de armar:** dejar el cohete quieto al menos 5 s, con 1 pitido corto cada 2 s. Es un valor provisorio, hasta medirlo en la rampa.
2. **Cerrar el interruptor:** con un toque suave, y soltarlo enseguida. La calibración empieza `arm_debounce_ms` después.
3. **Después de cerrarlo:** no tocar ni mover el cohete hasta oír 2 pitidos cortos. Tarda al menos `arm_debounce_ms` + `calib_ms`.
4. **Si se movió antes de esos 2 pitidos:** abrir el interruptor, esperar otra vez a que quede quieto y volver a cerrarlo. Al abrirlo se
   descarta la calibración.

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

## Antes de conectar un paracaídas

La placa todavía no abre nada: `main.cpp` usa `GpioParachuteOutput` con dos LED en lugar de las cargas de pólvora. Antes de conectar una carga, falta:

- **Exigir evidencia de vuelo.** Hoy, más de `launch_g` durante `launch_ms` en la rampa, como un golpe, ya cuenta como
  despegue. En vuelo el interruptor se ignora, y `apogee_timeout_ms` pasa a APOGEE sin comprobar que el cohete haya subido, así
  que **un golpe con el cohete armado terminaría en un disparo en la rampa**. Hay que comprobar el vuelo antes de cualquier
  disparo y poder volver a ARMED si el despegue no se confirma.
- **Reforzar la detección del apogeo.** Un pico de presión breve después de `apogee_lockout_ms` puede disparar un apogeo falso con
  el cohete todavía subiendo. En simulación ayudaron un veto con la velocidad integrada de la IMU y más muestras de confirmación.
- **Ajustar los tiempos y las alturas** con el vuelo esperado del cohete real. Los valores de arriba son provisorios.
- **Seguridad física:** un corte físico de la energía de disparo, independiente del software y de la electrónica, y prueba de
  continuidad si hay pirotecnia. Nunca armar pirotecnia solo por software.

## A futuro

- Dividir IN_FLIGHT en **propulsado** e **inercial**. Hace falta para el control en vuelo.
