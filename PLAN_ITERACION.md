# Plan de iteración — pulido UI/UX y loop por eventos

Estado: acordado con el usuario. Fecha: 2026-12-23.

Este documento complementa `PLAN.md`; no lo reemplaza. Cubre cuatro mejoras puntuales sobre la implementación de los hitos 5–7.

---

## 1. Modales con Enter

**Problema actual:** `App_Build()` maneja `Esc` para modales pero no `Enter` como acción primaria; además `UI_TextInput` consume `Enter` en campos de una línea, por lo que el prompt/planta no reciben la confirmación.

**Plan:**
- En `App_Build()` detectar `VK_RETURN` no repetido en los eventos del frame antes de construir la UI y guardar un flag `enter_pressed`.
- Después de `UI_ShellBuild()`, si no hubo acción de botón y `enter_pressed`:
  - `ConfirmModal` activo → `AppAction_ConfirmAccept`;
  - `Modal_TextPrompt` → `AppAction_PromptAccept`;
  - `Modal_Crop` → `AppAction_CropAccept` (respetando validación de recorte mínimo);
  - `Modal_CueEditor` → `AppAction_CueAccept` (si hay banda válida);
  - `Modal_PlantaEditor` → `AppAction_PlantaEditorAccept`;
  - `Modal_Guide` → `AppAction_GuideClose`.
- Evitar doble disparo si un botón ya tomó Enter por foco/click.
- En el modal de prompt/planta, Enter dentro del `UI_TextInput` debe confirmar el modal en vez de quedarse consumido.
- Confirmar que `Esc` sigue cancelando/cerrando y que Enter dentro de los campos sigue funcionando sin cerrar dos veces.

**Verificación:** abrir cada modal y confirmar con Enter; probar también Enter en el campo de texto del prompt y del editor de planta, y con un campo inválido (debe mostrar validación sin cerrar).

---

## 2. Menú contextual en el árbol y renombrado con F2

**Plan:**
- Eliminar las filas de botones `+B`, `+P`, `+C`, `Ren`, `Elim` del árbol.
- Agregar estado persistente en `App` para el menú contextual del árbol:
  ```cpp
  typedef struct TreeContextMenu {
      B8 open;
      U64 edificio_id, bloque_id, croquis_id, planta_id;
      // tipo de nodo: edificio, bloque, croquis, planta
  } TreeContextMenu;
  ```
- Detectar clic derecho (`UI_SigRightClicked`) en cada fila del árbol:
  - seleccionar/contextualizar el nodo;
  - guardar el target en `App`;
  - abrir el menú con `UI_MenuOpen(key, mouse)`.
- Construir el menú con `UI_MenuBegin`/`UI_MenuItem`/`UI_MenuSeparator`/`UI_MenuEnd`:
  - **Edificio:** `Nuevo bloque`, `Nueva planta`, separador, `Renombrar`, `Eliminar`.
  - **Bloque:** `Subir croquis`, `Renombrar`, `Eliminar`.
  - **Croquis:** `Renombrar`, `Eliminar`.
  - **Planta:** `Editar planta`, `Eliminar planta`.
- Cerrar el menú contextual al elegir una acción o al hacer clic fuera (comportamiento de popups de `ui.h`).
- **No usar doble clic para ninguna acción especial.** El doble clic se comporta como clics normales (sin abrir renombrar ni modales extra).
- Agregar atajo **`F2`**:
  - actúa sobre el nodo seleccionado en el árbol:
    - edificio/bloque/croquis → abre el prompt `Renombrar...`;
    - planta → abre el editor de planta;
  - si hay un `TextInput` con foco, `F2` no se intercepta;
  - si hay modal/confirm abierto, se ignora;
  - si no hay nodo seleccionado, no hace nada.
- El menú contextual y `F2` ejecutan exactamente las mismas acciones (`AppAction_RenameEdificio/Bloque/Croquis`, `AppAction_OpenPlantaEditor`).
- Actualizar la guía rápida/atajos para mencionar `F2` y el clic derecho.

**Verificación:** clic derecho en cada tipo de nodo muestra las acciones correctas; clic simple selecciona; `F2` abre renombrar/editor según el nodo seleccionado; el doble clic no dispara acciones especiales; eliminar sigue confirmando.

---

## 3. File dialogs nítidos (DPI)

**Problema actual:** `main.cpp` no declara DPI awareness del proceso. En pantallas con escalado (125/150/200%), Windows virtualiza y escala el diálogo común (`GetOpenFileNameW` / `GetSaveFileNameW`), por eso se ve borroso.

**Plan:**
- Declarar DPI awareness antes de crear la ventana principal y antes de cualquier diálogo:
  - llamar dinámicamente a `SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)` si existe; fallback a `SetProcessDpiAwareness` o `SetProcessDPIAware`.
  - validar también que el `GetOpenFileNameW`/`GetSaveFileNameW` se abran con `hwndOwner` correcto y coordenadas en píxeles físicos.
- Revisar `WM_DPICHANGED`/tamaño de cliente si hace falta para que el render nativo siga usando píxeles físicos sin blur.
- Si el diálogo clásico sigue viéndose inconsistente con el tema/DPI, evaluar migrar a `IFileOpenDialog`/`IFileSaveDialog` (COM) con `FOS_FORCEFILESYSTEM`, `SetDefaultExtension` y owner; implicaría agregar `ole32.lib`, `shell32.lib`/`uuid` en `build.bat`. Como primera iteración, el fix principal es DPI awareness; la migración a IFileDialog queda como fallback si la verificación visual lo requiere.

**Verificación:** probar en 100%, 125% y 150% de escalado; los diálogos deben renderizarse nítidos y del tamaño correcto, y las rutas devueltas deben seguir siendo UTF-8 válidas.

---

## 4. Redibujado solo por eventos (menor uso de CPU)

**Problema actual:** el loop principal hace `PeekMessage`, espera el `frame_latency_waitable` y renderiza en cada iteración (~60 FPS) aunque no haya input ni cambios.

**Plan:**
- Introducir un flag central `g_app.needs_frame` / `App_RequestFrame()`:
  - marcarlo en `WindowProc` para todo input/evento del sistema: mouse, teclado, rueda, `WM_CHAR`, foco, resize, DPI, `WM_PAINT`, etc.;
  - marcarlo desde el programa en `App_ApplyAction()` (o al final de `App_Build()` si se aplicó una acción) para que el frame siguiente muestre el cambio;
  - marcarlo para peticiones de captura/telemetría (F10/F12) y al iniciar la app.
- Cambiar el loop principal:
  - si `needs_frame` está activo → renderizar;
  - si no, bloquear en `MsgWaitForMultipleObjectsEx(0, NULL, timeout, QS_ALLINPUT, MWMO_INPUTAVAILABLE)` hasta el próximo evento o deadline;
  - procesar todos los mensajes recibidos y volver a decidir si hace falta frame.
- Calcular el timeout de espera con un `App_NextWakeMs(now_ms)`:
  - **autosave:** próximo `next_save_ms`, `last_edit_ms + AUTOSAVE_DEBOUNCE_MS` y `dirty_since_ms + AUTOSAVE_MAX_DIRTY_MS` para cada `Doc` dirty/error;
  - **toasts:** próximo `expire_ms`;
  - **UI:** exponer en `ui.h` si hay animaciones activas (`hot_t`/`active_t`/scroll suavizado), caret de `TextInput` con foco (parpadeo) y tooltips esperando el delay; si hay animación, próximo wake ~16 ms; si solo caret/tooltip, el delay correspondiente.
- Evitar vsync bloqueante en frames bajo demanda:
  - presentar con `sync_interval = 0` cuando el frame fue disparado por evento, o usar el waitable solo mientras haya animaciones continuas;
  - no esperar el waitable cuando no se va a renderizar.
- Manejar `WM_PAINT` con `ValidateRect` para no entrar en loop de repintado; si la ventana está minimizada/oculta, no renderizar y solo esperar mensajes.
- Mantener el flush de autosave/cierre de ventana como está (síncrono en `WM_CLOSE`).

**Verificación:**
- En reposo sin mouse/teclado, la CPU debe bajar casi a 0%.
- Mover mouse, escribir, hacer zoom/pan, abrir modales, cambiar pestañas y resize deben responder igual que antes.
- Verificar que los cambios de acciones (crear edificio, cambiar herramienta, abrir modal, eliminar, guardar) se reflejan siempre en el frame siguiente.
- Verificar autosave a los 5 s, debounce de 280 ms, toasts que expiran y caret/animaciones funcionando sin quedarse congelados.

---

## Orden sugerido de implementación

1. **Enter en modales** en `app.h`.
2. **Menú contextual + F2** en `ui_tree.h` / `app.h` (sin doble clic).
3. **DPI awareness / file dialogs** en `main.cpp` (+ `build.bat` solo si se migra a IFileDialog).
4. **Loop por eventos y scheduling de wakeups** en `main.cpp` + helpers en `app.h` y `ui.h`.
5. Build `/W4`, `test.bat` verde y prueba manual de cada punto.
