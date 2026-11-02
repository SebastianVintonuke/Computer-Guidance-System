# 0007 — El eje z del cuerpo apunta a la nariz

- Estado: Aceptado
- Fecha: 2026-11-01

## Contexto

La spec definía el marco del cuerpo con x hacia la nariz. Venía del plan inicial, sin una justificación escrita, y lo más
probable es que siguiera la convención aeronáutica, donde x apunta hacia adelante.

Este cohete, en cambio, sale vertical desde una rampa. Con x hacia la nariz, sus ejes no coinciden con los del mundo cuando
está en la rampa, y hacía falta una conversión más: el visor usaba un marco propio con x hacia arriba.

## Decisión

- **Marco del cuerpo:** z a lo largo del eje longitudinal, hacia la nariz. x e y completan la terna derecha.
- **Marco del mundo:** z hacia arriba, igual que el cuerpo en la rampa. x e y son horizontales y son los del cuerpo al
  despegar. No apuntan a ningún punto cardinal, porque no hay brújula.
- **Visor 3D:** usa estos mismos ejes en su escena, así que no convierte nada.

## Consecuencias

- **En reposo sobre la rampa:** la aceleración medida es +1 g en z, y la orientación es la rotación identidad.
- **Giros:** el rolido es el giro sobre z. Inclinar la nariz es girar sobre x o y.
- **Bibliografía:** las fórmulas escritas con x hacia adelante, como las de algunos estimadores (etapa 4), hay que adaptarlas a
  estos ejes. Solo cambia la notación, no la física.
- **Logs anteriores:** los bytes y el formato no cambian, pero `mount` ahora se lee distinto. Solo había logs simulados, que hay
  que generar de nuevo.
- **Sin efecto en las decisiones de vuelo:** la máquina de estados usa el módulo de la aceleración, que no depende de los ejes.
- **Falta el montaje real:** `mount` vale `"+X+Y+Z"` de forma provisoria. Significa que el eje Z del sensor apunta a la nariz, o
  sea, el módulo perpendicular al eje del cohete. Hay que ajustarlo cuando se defina cómo va montado, y entonces también
  conviene definir hacia dónde apuntan x e y respecto del cohete, por ejemplo respecto de una aleta.
