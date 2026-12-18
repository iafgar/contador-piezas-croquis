# Feature: reemplazar la imagen de un croquis

Estado: borrador archivado el 2026-12-18. **No se implementa todavía.**

> **Nota:** este borrador quedó de lado. El plan vigente es `../../contador-desktop-prototype.md` (versión 4), que ya no tiene croquis ni plantas; antes de retomar la feature hay que revisarla contra ese plan.
>
> La referencia original era la versión 3 del plan, archivada en `../../borradores/contador-desktop-prototype-v3.md` (hitos 0 a 7).

Pertenece al prototipo de escritorio "contador de piezas" (C++ + ImGui). Revisa las decisiones pendientes de la última sección antes de empezar.

## Problema

Las piezas de un croquis suelen venir en varias estimaciones y de generadores distintos, y cada generador publica su croquis con otra resolución. Si aparece una versión de mejor calidad (por ejemplo un PDF a 300 DPI en lugar de una captura), hoy no hay forma de usarla: las piezas ya dibujadas están ligadas a los píxeles de la imagen original.

## Objetivo

Permitir cambiar la imagen de un croquis conservando todas sus piezas, recortes y ubicaciones en planta. La nueva imagen debe ser el mismo dibujo que la anterior (misma vista, mismas piezas en las mismas posiciones), solo que con mejor calidad o resolución.

## Flujo

1. En el inspector del croquis, el botón "Reemplazar imagen" abre el diálogo para elegir el archivo nuevo.
2. Se abre un modal con dos paneles con zoom y desplazamiento:
   - **Izquierda:** la imagen actual con sus piezas dibujadas encima.
   - **Derecha:** la imagen nueva.
3. El usuario marca dos puntos de referencia en la imagen actual (por ejemplo, la esquina de una pieza y el extremo de una cota) y los mismos dos puntos en la imagen nueva.
4. La app calcula la transformación y muestra una vista previa: las piezas dibujadas sobre la imagen nueva.
5. Si la vista previa coincide, el usuario confirma y la app aplica el reemplazo. Si no, ajusta los puntos o cancela sin cambios.

## Cálculo

Con los puntos `A`, `B` de la imagen actual y `A'`, `B'` de la imagen nueva:

- `escala = dist(A', B') / dist(A, B)`
- `P' = A' + (P − A) · escala`

La transformación es uniforme (misma escala en x e y) y no contempla rotación. Se aplica a todos los vértices de las piezas y a las dos esquinas opuestas del recorte; el recorte nuevo se ajusta a los límites de la imagen.

Las ubicaciones en planta no cambian, porque están en píxeles de la planta esquemática, que no se reemplaza.

## Qué cambia en los datos

- El croquis pasa a apuntar al asset nuevo.
- Se actualizan el recorte y los polígonos de todas sus piezas.
- El asset anterior se elimina solo si ningún otro croquis lo usa.
- El formato del archivo JSON no cambia.

## Límites

- Si el dibujo nuevo tiene las piezas en otras posiciones, no es un reemplazo: es otro croquis y se crea desde cero.
- La precisión del ajuste depende de los puntos elegidos; conviene elegirlos lejos entre sí.
- Las imágenes muy grandes (un PDF a 300 DPI puede superar el tamaño máximo de textura de la GPU) se reducen solo para mostrarlas; las coordenadas se guardan siempre en los píxeles originales.

## Hito

8. **Reemplazar imagen:** botón en el inspector, modal de alineación con dos pares de puntos, vista previa y aplicación. Depende de los hitos 1 (imágenes) y 2 (piezas) del plan principal.

## Decisiones pendientes

Cada punto incluye la propuesta recomendada; falta confirmar.

1. **Alcance.** ¿Solo croquis, o también la planta esquemática? Para la planta sirve el mismo mecanismo, pero las ubicaciones en píxeles de todos los croquis que la usan tendrían que transformarse también.
   Propuesta: empezar solo con croquis.
2. **Alineación.** ¿El método de dos pares de puntos es suficiente? La alternativa es marcar el mismo rectángulo en ambas imágenes, que es un clic más y no aporta precisión.
   Propuesta: dos pares de puntos.
3. **Reversibilidad.** ¿Alcanza con la vista previa antes de confirmar, o se necesita además un "Deshacer reemplazo" que restaure la imagen y las piezas anteriores? El prototipo no tiene deshacer general; un deshacer de un solo nivel, válido hasta cerrar la app, es barato de agregar.
   Propuesta: vista previa antes de confirmar, sin deshacer.
4. **Imagen anterior.** ¿Se descarta del archivo (si ningún otro croquis la usa) o se conserva como respaldo? Conservarla agranda el JSON.
   Propuesta: descartarla si ningún otro croquis la usa.
