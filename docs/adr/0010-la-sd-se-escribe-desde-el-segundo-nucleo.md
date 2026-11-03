# 0010 — La microSD se escribe desde el segundo núcleo

- Estado: Aceptado
- Fecha: 2026-11-02

## Contexto

Con `SdLogSink` en el mismo loop que los sensores, cada `sync()` de la tarjeta frenaba todo. En el primer log de banco, armada y
durante 3 minutos, la IMU tenía que leer cada 10 ms, pero hubo 102 intervalos de más de 15 ms y el más largo fue de 27,9 ms. Los
huecos caían justo en el `sync()` de cada segundo. Algunas tarjetas se traban 100 a 250 ms, y eso frenaría también las decisiones
de vuelo.

El RP2350 tiene dos núcleos, y la arquitectura ya dejaba prevista la separación ([architecture.md](../architecture.md)).

## Decisión

- **El núcleo 0 monitorea:** sensores, máquina de estados y log. **El núcleo 1 escribe la tarjeta.**
- **Una cola entre los dos:** `ByteQueue`, un buffer circular de bytes con un solo productor y un solo consumidor. Cada lado avanza su
  propio contador atómico, así que ninguno espera ni toma un lock.
- **La cola es otro `ILogSink`:** `QueuedLogSink` envuelve al almacenamiento real. Su `write()` copia a la cola y su `sync()` deja
  un pedido, sin esperar. `pump()`, en el núcleo 1, escribe a la tarjeta en bloques de 512 B y atiende los `sync()` pedidos.
- **Si la cola se llena, se descartan registros enteros** y se cuentan los bytes. Los sensores y las decisiones nunca esperan.
- **Un dueño por periférico:** I2C y USB, núcleo 0. SPI y tarjeta, núcleo 1, después de que `begin()` abre el archivo en el núcleo 0,
  porque el header necesita el número de sesión.
- La cola es de 32 KB, unos 13 s de log a tasa completa.

## Consecuencias

- **Se gana:** en el mismo banco, el intervalo más largo de la IMU armada bajó a 10,01 ms, sin ninguno de más de 12 ms. En una
  prueba de 30 minutos, la tarjeta se trabó hasta 128 ms, y aun así la IMU no pasó de 10,18 ms ni la cola de 541 B.
- **Se pierde:** hay código concurrente. Queda encerrado en `lib/logqueue/`, que es puro y tiene tests nativos, incluido uno con dos
  hilos. La PC ordena la memoria de forma más estricta que el RP2350, así que esa prueba no reemplaza a la de la placa.
- **No cambian** el core, `cgslog`, el controlador ni el formato. Con la consola (`pico2`) no hay cola.
- **El simulador usa la misma cola**, con `pump()` en el mismo hilo después de cada vuelta, y avisa si se descartaron bytes.
- **Pendiente:** registrar en el log los bytes descartados, para no tener que inferirlos de los huecos.
