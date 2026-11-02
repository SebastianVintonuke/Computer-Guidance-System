# 0006 — El log va en una microSD y se descarta la flash interna

- Estado: Aceptado
- Fecha: 2026-11-01

## Contexto

El log se escribe a través del puerto `ILogSink`, así que el resto del firmware no depende de dónde se guarda. Se
evaluó guardarlo en los 4 MB de flash interna de la Pi Pico 2 H, sobre LittleFS, para no necesitar un módulo adicional.
Se llegó a implementar, sin probarlo en la placa, y se retiró porque no se va a usar en vuelo y tiene problemas propios:

- **Pausas:** el chip no puede ejecutar código desde la flash mientras la borra, así que todo el firmware se detiene,
  incluido el otro núcleo. A tasa completa se borraría un sector de 4 KB cada 1,7 s aproximadamente, y cada borrado suele
  tardar decenas de ms.
- **Capacidad:** unos 25 minutos a tasa completa en 3,5 MB, contando la espera en la rampa.
- **Descarga:** los logs solo salen por USB, con la placa en modo BOOTSEL, y hay que borrarlos a mano.

## Decisión

- **En vuelo, el log va en una microSD por SPI**, como otra implementación de `ILogSink`.
- **Mientras tanto, en el banco se usa `SerialLogSink`**, que envía los bytes del log por el puerto serie USB, en el mismo
  formato que un archivo. Permite probar `cgslog` y el decoder sin hardware adicional. El puerto lleva solo el log, y
  [`cgs decode`](../../tools/README.md) lo convierte en texto a través de un pipe.

## Consecuencias

- **No se puede volar hasta que esté la SD:** `SerialLogSink` no guarda nada y depende del cable USB. Si nadie abre el
  puerto, su `begin()` falla y el autodiagnóstico impide armar.
- **El puerto altera los tiempos:** enviar lleva tiempo, y puede bloquear hasta 1 s si la PC deja de leer. Sirve para
  ver qué se registra, no para medir huecos ni la duración del loop.
- **Quedan para la SD:** la prueba de corte de energía, la latencia de escritura y el uso de los dos núcleos. Con la SD
  esperar a la tarjeta solo frena al núcleo que guarda, así que la separación en dos núcleos funciona directamente.
- **Cambiar de almacenamiento no toca** `cgslog`, el controlador ni el core: solo `main.cpp`.
