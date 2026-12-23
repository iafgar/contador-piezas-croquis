# Piezas · MVP de control de prefabricados

Aplicación local para revisar croquis de localización, detectar piezas prefabricadas, registrarlas como *thumbstacks* y comparar piezas repetidas entre estimaciones.

No hace peticiones a internet: todo se ejecuta en el equipo y los datos se guardan en IndexedDB dentro de un perfil de Chrome dedicado.

---

## Requisitos

- Windows 10/11.
- Google Chrome o Microsoft Edge (Chromium).
- PowerShell (viene con Windows).

No hace falta Node, Python ni instalar dependencias.

---

## Cómo ejecutar

1. Haz doble clic en **`start.cmd`**.
2. Se abre una ventana de Chrome en modo aplicación (`--app`), sin pestañas ni barra de direcciones.
3. Al cerrar esa ventana, el servidor local se detiene automáticamente.

También puedes abrir `start.ps1` desde PowerShell:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\start.ps1
```

La app se sirve en `http://localhost:5173/`. El puerto es fijo para que el origen de IndexedDB sea estable y los datos persistan.

### Si algo falla

- **El puerto 5173 está ocupado**: cierra la otra instancia de la app o el proceso que lo esté usando.
- **Chrome/Edge no encontrado**: instala uno de los dos.
- **Quiero borrar todos los datos**: cierra la app y elimina `%LOCALAPPDATA%\PiezasMVP\chrome-profile`. Antes, exporta el proyecto desde la app si quieres conservarlo.
- **Logs del servidor**: `%LOCALAPPDATA%\PiezasMVP\server.log` y `server.err.log`.

---

## Flujo de trabajo

1. **Crea un edificio / cuerpo**. Se crea con un bloque por defecto.
2. **Agrega una planta esquemática** y recórtala para dejar solo la planta.
3. **Sube un croquis de localización** y recorta el área de dibujo (excluye título, leyenda y la planta de la esquina).
4. **Asigna la planta** al croquis y pulsa **Ubicar** para dibujar una banda sobre la fachada. La banda aparece en el mini-mapa de la esquina.
5. **Detecta piezas** o dibújalas a mano.
6. **Arrastra cada thumbstack** desde la bandeja hasta el croquis. También puedes usar el botón **Colocar**.
7. Completa la ficha: clave, área, referencia, **núm. de estimación** y **núm. de generador**.
8. Revisa **Repetidas** para ver piezas que comparten clave o referencia y en qué estimaciones aparecen.

### Jerarquía

```
Edificio / Cuerpo
 └─ Bloque
     ├─ Croquis (vista / fachada)
     └─ Planta esquemática (varias por edificio)
```

Las plantas pertenecen al edificio. Cada croquis elige una planta y guarda su propia banda de ubicación.

---

## Reglas de validación

- **Obligatorios**: `Núm. de estimación` y `Núm. de generador`. Si faltan, no se guarda la ficha y se muestran en rojo.
- **Estimación**: admite texto libre, por ejemplo `1 rev. 3` o `1 rev. 5 ins`.
- **Generador**: solo números (se conservan los ceros a la izquierda). Si se escribe una letra, espacio o signo, la ficha no se guarda y se muestra una alerta.
- **Opcionales**: `Clave`, `Área` y `Referencia`. Si faltan, al guardar aparece una confirmación con la lista de campos vacíos; se puede guardar igualmente.
- **Reutilización**: al dibujar una pieza nueva, se precargan el último `Núm. de estimación` y `Núm. de generador` válidos usados. Así se pueden registrar varias piezas seguidas sin repetir los números.
- Una pieza puede colocarse sin datos; queda marcada como **incompleta** (borde rojo y aviso en el croquis) hasta completar los obligatorios.

---

## Detección de piezas

El detector está en `app/js/detect-worker.js` y corre en un Web Worker.

Para este material se usa una estrategia **por color + relleno**, más robusta que un Canny genérico sobre un croquis con mucho texto y cotas:

1. Se construye una máscara del **relleno gris** de las piezas.
2. Se detectan los **contornos rojos/verdes** del achurado y se usan como barrera.
3. Se hacen dos pasadas: una con barrera (piezas verdes/zonas cerradas) y otra sin barrera (piezas rojas y grises).
4. Cada componente conexa se simplifica a un polígono (casco convexo + RDP), lo que devuelve rectángulos, trapecios y polígonos de 4–8 vértices.
5. Se filtran áreas, relaciones de aspecto y fragmentos; se eliminan duplicados por IoU.

El resultado son **candidatos**, no verdades absolutas: se revisan en la bandeja, se eliminan los que no sirvan y se completa la ficha. Para piezas sin achurado o capturas de baja resolución, el dibujo manual con snapping visual sigue siendo el respaldo.

**Siguiente paso técnico**: añadir un pase Canny/Sobel para piezas sin relleno y afinar vértices contra el borde detectado.

> Las capturas de ejemplo son de ~1200 px. Con los PDF/PNG originales a 200–300 DPI la detección mejora notablemente.

---

## Escala y área

- Pulsa **Escala** y haz clic en dos puntos de una cota conocida (por ejemplo, 4.30 m entre niveles).
- A partir de ahí, cada pieza nueva calcula su área automáticamente.
- En piezas existentes, la ficha muestra **Área calculada** con un botón **Usar**.
- Si no calibras, el área se escribe a mano.

---

## Datos y respaldo

- **Autoguardado** en IndexedDB (con un pequeño indicador “Guardando… / Guardado”).
- **Exportar**: descarga un `.json` con el proyecto y las imágenes embebidas.
- **Importar**: reemplaza el proyecto actual por el archivo.
- No hay cuentas, servidor remoto ni sincronización.

---

## Atajos

| Tecla | Acción |
|---|---|
| `V` | Seleccionar |
| `P` | Dibujar polígono |
| `C` | Calibrar |
| `F` | Ajustar a pantalla |
| `Enter` | Cerrar polígono |
| `Esc` | Cancelar / deseleccionar |
| `Supr` | Eliminar pieza seleccionada |
| `Ctrl+S` | Forzar guardado |

Rueda del ratón: zoom. Arrastrar sobre el lienzo: mover. Arrastrar un thumbstack: reubicarlo.

---

## Estructura del proyecto

```
app/
  index.html
  css/app.css
  js/
    main.js             arranque
    core.js             estado, IndexedDB, export/import
    ui.js               paneles, formularios, bandeja
    canvas.js           lienzo, zoom, polígonos, thumbstacks
    detect.js           ejecución del detector
    detect-worker.js    segmentación de piezas
    planta.js           planta esquemática y banda de ubicación
    crop.js             recorte de imágenes
    duplicates.js       vista de piezas repetidas
    demo.js             carga del ejemplo
    dom.js / util.js    helpers
  ejemplos/             imágenes de ejemplo
  icons/
server.ps1              servidor local (solo desarrollo)
start.ps1               lanzador
start.cmd               doble clic
poc/detect.html         prueba de concepto aislada del detector
```

---

## Limitaciones conocidas (MVP)

- El recorte del croquis se fija al crearlo; para cambiar el encuadre hay que crear otro croquis.
- No hay deshacer/rehacer.
- La detección puede incluir falsos positivos; está pensada para revisión manual.
- No hay importación directa de PDF (se convierte a PNG antes de subirlo).
- No hay multiusuario ni sincronización.
- El área automática depende de una calibración correcta.

---

## Desarrollo

Para servir la app sin abrir Chrome:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\server.ps1
```

La prueba de concepto `poc/detect.html` compara variantes de segmentación sobre el croquis de ejemplo. Para verla hay que abrirla con acceso a archivos locales:

```powershell
chrome --allow-file-access-from-files "C:\ruta\a\appsy\poc\detect.html"
```
