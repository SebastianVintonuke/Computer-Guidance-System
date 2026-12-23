# Vuelos

Cada vuelo tiene su carpeta, con el nombre de la fecha. Adentro van el log de la SD (`.BIN`), el informe para el equipo
(`informe.tex` e `informe.pdf`) y los datos y el script con los que se armó.

| Fecha | Cohete | Firmware | Log | Resultado |
|---|---|---|---|---|
| [2026-11-22](2026-11-22/) | Argentum 1, motor H68, lanzamiento con ACEMA | `pico2-vuelo` (`6cd7c29`), sin barómetro | `CGS00006.BIN` | Unos 155 m. Ningún paracaídas abrió. |

## 2026-11-22: primer vuelo

El informe completo está en [informe.pdf](2026-11-22/informe.pdf). [trayectoria.py](2026-11-22/trayectoria.py) genera
`trayectoria.csv`, `eventos.csv` y `datos.tex` a partir del log. Los tiempos se cuentan desde el encendido del motor.

**Qué funcionó:**

- **Armado:** con el plug "remove before flight", y la placa armada 105 s en la rampa.
- **Despegue:** detectado a los 0,46 s y confirmado a los 1,25 s, a 10 m.
- **Apogeo:** la IMU estimó la altura máxima en unos 155 m a los 6,78 s, y el firmware detectó el apogeo 0,04 s después.
  OpenRocket preveía 211 m. La diferencia se explica por una trayectoria inclinada, unos 70° al llegar al apogeo, y una
  propulsión más corta que la del modelo.
- **Disparo del drogue:** la carga explotó 0,28 s después de la orden, con un pico de 9,25 g.
- **Log:** se registró completo hasta el impacto. Un replay por el código del core reproduce exactamente las mismas decisiones.

**Qué falló:**

- **El drogue no frenó el cohete.** La carga explotó, pero la aceleración siguió cerca de 0 g: el paracaídas no salió o no se
  abrió.
- **El main no explotó.** El firmware dio la orden a los 8,82 s, pero no aparece ningún golpe en la aceleración.
- **El cohete cayó libre,** a unos 25 m/s y girando a unos 400 °/s. El impacto arrancó la lectora de SD de la placa, y se
  perdió el último tramo del log que estaba en el buffer.

**Problemas encontrados en el log**, a resolver antes del próximo vuelo:

1. **Armado con la IMU fallando.** En el segundo armado de la jornada se sacó el plug mientras la IMU no respondía. La
   placa armó con la primera muestra que volvió, 25 s después, porque la calibración solo pide una muestra cuando ya pasó
   `calib_ms`. Después siguió armada 30 s sin IMU, porque el autodiagnóstico solo mira si la IMU arrancó, no si sigue
   respondiendo.
2. **La IMU dejó de responder por I2C** cuatro veces en la rampa: 8 s, 19,5 min, 5 min y 7 min. Se recuperó sola cada vez y
   en el vuelo anduvo bien. Hay que asegurar el cableado.
3. **No se sabe qué pasó con el canal 2** (GP21, el del main). El log no guarda la tensión del banco ni los pulsos, así que
   no se puede saber si el nicrom recibió corriente.
4. **`cgs decode` desarma mal el desborde de `micros()`** en logs de más de 71 min. Lo hace por separado en cada stream, y
   los streams poco frecuentes (`state`, `calib`) quedan corridos en múltiplos de 4294,967 s. El análisis del vuelo lo hizo
   una sola vez, en el orden del archivo.

**Próximos pasos:**

- Corregir el armado (1).
- Asegurar el cableado de la IMU (2).
- Revisar el canal 2 (3).
- Guardar en el log la tensión del banco, la de VSYS y los pulsos de disparo (3).
- Corregir el decoder (4).
- Que el equipo revise por qué el drogue no abrió.
