# Plan de implementación — Contador de piezas (nativo, C-style C++)

Estado: acordado con el usuario. Fecha: 2026-12-23.

Este documento reemplaza cualquier plan anterior del prototipo. La referencia funcional es
`apps/web-demo/appsy` **solo para lo que se mantiene**; las decisiones de este plan tienen
prioridad cuando haya conflicto.

---

## 1. Resumen

Reescribir la demo web como aplicación nativa de escritorio en C-style C++ sobre
`apps/contador-desktop/code/big-dog-fw` (Win32 + D3D11, unity build en `main.cpp`, sin STL
ni CRT en el código propio).

La aplicación trabaja con **documentos en archivos `.cbor`** abiertos en pestañas dentro de
una misma ventana. El autoguardado escribe **patches CBOR** append-only sobre el archivo y
la compactación se fuerza al guardar manualmente.

### 1.1 Decisiones cerradas

- **Se mantiene:** jerarquía edificio/cuerpo → bloque → croquis, plantas y ubicación (`cue`)
  con minimapa, edición manual de polígonos y vértices, recorte de imágenes, repetidas,
  inspector, guía rápida, ejemplo inicial, navegación y estructura general de la UI.
- **Se elimina:** autodetección (incluido el Web Worker y el botón Detectar), calibración de
  escala, `placed`, `marker`, `status`, thumbstacks sobre el croquis, `lastMeta`, y todo lo
  asociado a esos conceptos.
- **Se agrega:** campo `eje` de texto libre en cada pieza.
- **Área:** sigue siendo texto libre. La mini-calculadora de expresiones (estilo celda de
  Excel) queda para una iteración futura; no se implementa ahora. No agregar campos nuevos
  para anticiparla.
- **Miniaturas:** no se guardan. Se derivan al dibujar desde la imagen del croquis, su
  `crop` y el `bbox` de la pieza (UV sobre la textura original).
- **Plantas:** al subir una planta se recorta y se recodifica como PNG; el asset guardado ya
  es la planta recortada. `Planta` no guarda `crop`.
- **Croquis:** se guarda la imagen original como asset + rectángulo `crop`.
- **Formato:** CBOR; imágenes como byte strings crudos (sin base64) dentro del mismo
  archivo. Base64 solo se usa internamente al importar JSON legacy.
- **Archivo:** contenedor propio con cabecera, snapshot CBOR y patches CBOR.
- **Autoguardado:** tick de 5 s por documento + debounce de 280 ms; flush inmediato al
  cerrar, cambiar de pestaña, perder foco o `Ctrl+S`.
- **Guardado manual:** `Guardar` / `Ctrl+S` hace flush y **compacta** el archivo (snapshot
  limpio con reemplazo atómico).
- **Exportar:** escribe una copia CBOR limpia (snapshot sin patches) en otro path.
- **Apertura:** detecta automáticamente por contenido si el archivo es `.cbor` o JSON
  legacy. No hay botón separado de “Importar JSON legacy”.
- **Multi-documento:** pestañas en la misma ventana; todos los documentos abiertos tienen
  archivo propio y se autoguardan de forma independiente.
- **Todos los documentos tienen path desde que se crean:** `Nuevo`, abrir JSON legacy y
  cargar `Ejemplo` piden destino `.cbor` antes de abrir la pestaña. Si se cancela, no se
  crea/abre el documento.
- **Layout de archivo:** NO se usa un layout tipo WAD con offsets como referencia. Se
  mantiene snapshot CBOR + patches. Los assets se referencian siempre por ID estable; una
  capa `DocFile` encapsula el acceso por si en el futuro conviene separar/assets indexados.

### 1.2 Fuera de alcance

- Autodetección de piezas.
- Calibración y cálculo automático de área.
- Calculadora de expresiones en `area`.
- Undo/redo.
- Importación de PDF, reemplazo de imagen de croquis/planta, rotación/escala en collage.
- Sincronización, multiusuario, audio, exportar a otros formatos.
- Layout de assets con offsets/tabla tipo WAD (ver §12).

---

## 2. Puntos de partida del repositorio

- `apps/contador-desktop/code/main.cpp`: entry point y backend de plataforma/D3D11; hoy
  incluye `big-dog-fw/demos/demo_ui.h` y llama a `DemoUI_*`. Hay que reemplazar esa demo por
  la app nueva.
- `apps/contador-desktop/code/big-dog-fw/`: `base.h`, `font.h`, `render2d.h`, `ui.h`,
  `icons.h`, `telemetry.h` y stb. Es la base del framework; extender solo lo necesario y
  respetar sus capas.
- `apps/contador-desktop/build.bat` compila únicamente `code/main.cpp` como TU único.
- `apps/contador-desktop/tests/base_test.cpp` incluye `../code/base.h`, pero el archivo
  actual está en `code/big-dog-fw/base.h`: corregir ese include en el hito 0.
- Fixtures legacy disponibles (intencionalmente son 2):
  - `apps/web-demo/json_examples/piezas-2026-12-11.json` (10,8 MB; 2 edificios, 9 croquis,
    165 piezas, 21 assets).
  - `apps/web-demo/json_examples/piezas-2026-12-14.json` (16,5 MB; 3 edificios, 16 croquis,
    613 piezas, 30 assets).
- `apps/importer-legacy/README.md` existe como espacio para el importador; la
  implementación vivirá en la app (`code/app/`), no como ejecutable separado.

---

## 3. Arquitectura de la aplicación

### 3.1 Capas y dependencias

```
main.cpp (Win32 / D3D11 / plataforma / loop)
  └─ big-dog-fw: base.h, render2d.h, font.h, ui.h, icons.h
       └─ app: doc, model, cbor, doc_file, legacy_json, images, autosave, ui_*
```

Reglas:

- El código de `app/` no incluye cabeceras de Windows ni D3D ni CRT. Solo `base.h`,
  `render2d.h`/`ui.h` y lo declarado en el borde de `main.cpp`.
- Los headers de app se incluyen desde `main.cpp` en orden de dependencia, después de que
  `main.cpp` haya incluido stb/render/font/UI y definido las funciones de plataforma.
- El código de app usa memoria de arenas y arrays propios; no `new/delete`, no STL, no
  excepciones.
- Los strings de UI por frame se formatean con `String8_Format` en `g_ui.frame_arena` y no
  se guardan en el modelo.
- Los textos persistentes del modelo viven en buffers del documento (ver §4).

### 3.2 Estructura de archivos propuesta

Todo dentro de `apps/contador-desktop/code/` (headers incluidos desde `main.cpp`, TU único):

```
code/
  main.cpp                     # entry, plataforma, D3D, loop; incluye app y llama App_*
  app/
    app.h                      # App, Doc, DocUi, ciclo de vida, frame builder
    model.h                    # structs del modelo, arrays, helpers, validación, geometría
    cbor.h                     # codec CBOR (writer/reader) sobre base.h
    doc_file.h                 # contenedor .cbor, patches, compactación, DocFile
    autosave.h                 # estado dirty/timers/flush/compact por Doc
    legacy_json.h              # parser JSON + base64 + mapeo legacy -> modelo
    images.h                   # decode/encode imágenes, crop, UV de miniaturas
    ui_theme.h                 # colores, tamaños, helpers de estilo/layout
    ui_shell.h                 # topbar, tab strip, toasts, layout general
    ui_tree.h                  # sidebar Estructura + Plantas
    ui_canvas.h                # canvas, toolbar, minimap, interacción de dibujo
    ui_tray.h                  # lista única de piezas
    ui_inspector.h             # inspector contextual y formularios
    ui_modals.h                # modales: crop, cue, planta, repetidas, guía, diálogos
    ui_icons.h                 # iconos/glifos propios si no alcanza icons.h
    demo_data.h                # construcción del documento Ejemplo
```

Los archivos de test nuevos van en `apps/contador-desktop/tests/` (ver §11).

### 3.3 Estado global y multi-documento

Reemplazar el `state` único de la demo por:

```cpp
struct DocUi {
    U64 sel_edificio, sel_bloque, sel_croquis, sel_pieza;
    View2D view;             // scale, x, y, ready
    ToolKind tool;           // Select, Polygon
    DraftPolygon drawing;    // puntos en curso
    ...
};

struct Doc {
    String8 path;            // UTF-8, absoluta o la que devuelva el diálogo
    DocModel model;          // proyecto + assets + arena dueña
    DocFile file;            // handle/estado del archivo .cbor
    DocSaveState save_state; // Saved, Dirty, Saving, Error
    U64 last_edit_ms;
    U64 dirty_since_ms;
    U64 next_save_ms;
    String8 save_error;
    DocUi ui;
    AssetTextureCache textures; // texturas decodificadas lazy
    B8 active_modal_blocks;  // si hace falta
};

struct App {
    Doc *docs;  U32 doc_count, doc_cap;
    U32 active_doc;          // índice o APP_NO_DOC
    Arena persist_arena;     // estado de app/modales/...
    ModalState modal;        // modal activo (crop, cue, etc.)
    ToastQueue toasts;
};
```

Reglas:

- Cada `Doc` tiene su propia arena de modelo, su `DocFile`, sus timers, su selección, su
  cámara y sus texturas. Los timers de autoguardado corren para todos los documentos,
  incluso los de pestañas en segundo plano.
- La UI construye el documento activo; los cambios de una pestaña no afectan a otra.
- Cambiar de pestaña: flush inmediato del documento saliente si está dirty, actualizar
  `active_doc`, cancelar modales/borradores transitorios, marcar la nueva selección.
- Cerrar pestaña: flush; si falla el guardado, confirmar antes de cerrar; si es la última,
  mostrar estado vacío (Nuevo / Abrir / Cargar ejemplo).
- Abrir un path que ya está abierto en otra pestaña: enfocar esa pestaña, no duplicarlo.
- Los diálogos modales operan sobre `active_doc`; mientras hay un modal abierto se bloquea
  la interacción con el resto de la UI (las pestañas y el topbar no responden salvo el
  propio modal).
- El título de la ventana puede reflejar el documento activo y su estado dirty (opcional,
  pero recomendable).

---

## 4. Modelo de datos

### 4.1 Esquema nuevo

IDs numéricos `U64` (empezando en 1, nunca 0, sin reutilización dentro de un documento).
Referencias por ID estable. El orden de los arrays es el orden de presentación.

```text
DocModel
├─ assets[]: Asset
└─ proyecto: Proyecto

Asset {
    U64 id;
    String8 nombre;
    U8 *bytes; USize size;   // bytes crudos del archivo (PNG/JPEG/etc.)
    U32 width, height;       // dimensiones decodificadas
}

Proyecto {
    Edificio *edificios; U32 edificio_count;
}

Edificio {
    U64 id;
    String8 nombre;
    Planta *plantas; U32 planta_count;
    Bloque *bloques; U32 bloque_count;
}

Planta {
    U64 id;
    String8 nombre;
    U64 asset_id;            // asset ya recortado y recodificado (PNG)
}

Bloque {
    U64 id;
    String8 nombre;
    Croquis *croquis; U32 croquis_count;
}

Croquis {
    U64 id;
    String8 nombre;
    U64 asset_id;            // imagen original sin recortar
    RectPx crop;             // {S32 x,y,w,h} en píxeles del asset
    U64 planta_id;           // 0 = sin planta asignada
    RectPx cue;              // {S32 x,y,w,h} en píxeles de la planta
    B8 has_cue;
    Pieza *piezas; U32 pieza_count;
}

Pieza {
    U64 id;
    Vec2F32 *polygon; U32 polygon_count; // coords locales al crop del croquis
    String8 clave;
    String8 eje;
    String8 area;
    String8 referencia;
    String8 num_estimacion;
    String8 num_generador;
}
```

Campos eliminados respecto de la demo: `version` de proyecto, `nombre` de proyecto,
`lastMeta`, `calibracion`, `areaAuto`, `bbox`, `placed`, `marker`, `status`, `source`,
`thumb`, `createdAt`, `updatedAt` de piezas/croquis/plantas, `crop` de planta (el asset ya
está recortado). `status`/“completa” se derivan al vuelo con `Pieza_HasRequired()`.

### 4.2 Textos y límites

- Los textos persistidos se guardan en buffers fijos por campo dentro de la arena del
  documento o en el struct con capacidad acotada (por ejemplo 256 bytes para campos de
  pieza, 512 para nombres). Mantener el terminador `\0` por comodidad de edición, pero
  tratar los strings como UTF-8 con longitud.
- En importación legacy, validar UTF-8; si un texto excede la capacidad, truncar en límite
  de codepoint y avisar en el diagnóstico de importación (no romper el archivo entero).
- `num_generador` se guarda como texto para preservar ceros a la izquierda.
- Validación de pieza (reglas heredadas de la demo):
  - Obligatorios: `num_estimacion` no vacío (trim) y `num_generador` no vacío y solo
    dígitos ASCII (`0-9`).
  - Opcionales: `clave`, `eje`, `area`, `referencia`.
  - Al guardar ficha: si faltan obligatorios o `num_generador` es inválido → alerta y foco
    en el primer campo problemático; si faltan opcionales → confirmación listando los
    faltantes (incluido `eje`) y opción de guardar igualmente.
  - Las ediciones de campos se reflejan en el modelo y marcan dirty para autoguardado; el
    botón `Guardar ficha` hace trim, valida y muestra el toast.
- `num_estimacion` / `num_generador` de piezas nuevas arrancan vacíos (sin `lastMeta`).

### 4.3 Geometría y derivados

- `Vec2F32` para puntos de polígono (coordenadas locales al crop del croquis).
- `RectPx { S32 x,y,w,h }` para `crop` y `cue` (recortes y bandas redondeados a píxeles).
- `Pieza_BBox` se calcula on demand desde `polygon`.
- `bbox` y miniaturas no se persisten.
- `Pieza_PointInPolygon`, `Pieza_Centroid` (para etiqueta y navegación de repetidas),
  `Pieza_NormalizeKey` (trim + mayúsculas + colapsar espacios) se implementan en
  `model.h`; testear con casos con acentos/espacios.
- Colores de canvas: pieza completa (obligatorios OK) en cian; incompleta en ámbar/rosa;
  seleccionada con borde más grueso y handles en vértices. Ya no existe el estado “sin
  ubicar” ni “colocada”.
- El label de clave sobre el polígono se dibuja solo si `view.scale > 0.32`, igual que en
  la demo.
- No hay área automática ni calibración.

### 4.4 Assets e imágenes

- `Asset.bytes` guarda los bytes crudos de la imagen en el archivo del documento. Para
  croquis subidos: bytes originales del archivo elegido. Para plantas: PNG recodificado del
  recorte.
- `images.h`:
  - Decodificar/inspeccionar dimensiones desde memoria (stb) sin pasar por archivo.
  - Recortar en RGBA y codificar PNG a memoria con callback de stb (`stbi_write_png_to_func`)
    hacia un buffer de arena; nunca usar archivos temporales ni CRT directo.
  - Subir textura D3D11 desde píxeles (aprovechar/agregar helper en `main.cpp`).
  - Cache de texturas por asset id en cada `Doc`; carga lazy al necesitar dibujar; liberar
    todas al cerrar el documento.
  - `Image_ThumbUV(asset, croquis.crop, bbox)`: calcula rectángulo UV normalizado con
    padding `max(8, min(w,h)*0.08)` en px de crop, clamp al crop, para usar en
    `UI_ImageBox`/dibujo de miniaturas.
- Dimensiones de asset se guardan en el modelo y en CBOR; en importación legacy, si faltan
  o no coinciden, decodificar cabecera para obtenerlas.
- No se guardan thumbnails en ningún lado.

---

## 5. Formato de archivo `.cbor`

### 5.1 Principios

- Archivo contenedor propio, autocontenido, con assets como `bstr` de CBOR dentro del mismo
  archivo.
- Sin offsets de assets en el modelo. Todo se referencia por `asset_id`.
- Apertura secuencial: un bloque base + cero o más patches.
- `Exportar` produce un archivo con el mismo formato y solo el registro base.
- Un archivo exportado puede abrirse como documento normal y seguir recibiendo patches.
- No usar layout tipo WAD/offsets: el tamaño típico (~11 MB con assets crudos) y el modelo
  (~100–240 KB) no lo justifican. `DocFile` encapsula el formato para poder cambiarlo en el
  futuro sin tocar el modelo.

### 5.2 Cabecera y registros

Cabecera fija (little-endian):

```
magic[4] = "PZCB"
version  = u16 (1)
flags    = u16 (0)
```

A continuación una secuencia de registros, cada uno con cabecera binaria:

```
kind       u8       0 = base snapshot, 1 = patch
reserved   u8[3]    = 0
size       u32      tamaño del payload CBOR
crc32      u32      CRC32 del payload
payload    u8[size]  un ítem CBOR definite-length
```

- El primer registro debe ser `base` (kind 0); después solo patches (kind 1).
- Cada payload CBOR es un mapa. Escritor con orden fijo de claves y longitudes definidas;
  lector acepta cualquier orden y longitudes definidas (rechazar indefinidas si no se
  implementan).
- Límites de seguridad en lectura: validar `size` contra el tamaño restante, profundidad
  máxima de anidamiento, longitudes, UTF-8 de textos y que no haya enteros fuera de rango.
  Cualquier fallo devuelve `ErrorStatus` con detalle.

### 5.3 Schema CBOR

Base:

```cbor
{
  "format": "piezas",
  "project": { "edificios": [ ... ] },
  "assets": [
    { "id": 1, "name": "plano.png", "width": 1222, "height": 1005, "bytes": h'...' }
  ]
}
```

Patch:

```cbor
{
  "seq": 1,                    ; entero secuencial desde 1 tras la base
  "project": { "edificios": [ ... ] },  ; modelo completo SIN assets
  "assets_added": [             ; assets nuevos desde el último patch/base
    { "id": 2, "name": "...", "width": ..., "height": ..., "bytes": h'...' }
  ]
}
```

Modelo (claves text, mismo nombre que en memoria en lo posible):

- `Edificio`: `id`, `nombre`, `plantas`, `bloques`.
- `Planta`: `id`, `nombre`, `assetId`.
- `Bloque`: `id`, `nombre`, `croquis`.
- `Croquis`: `id`, `nombre`, `assetId`, `crop` (`x,y,w,h`), `plantaId` (si no es 0),
  `cue` (`{x,y,w,h}` si `has_cue`), `piezas`.
- `Pieza`: `id`, `polygon` (array de `[x,y]` o mapas `{x,y}`; elegir uno y documentarlo),
  `clave`, `eje`, `area`, `referencia`, `numEstimacion`, `numGenerador`.
- `assetId`/`plantaId` se omiten o valen 0 según se acuerde; usar 0 internamente y omitir
  campos opcionales nulos al escribir es más compacto; el decoder debe aceptar ausencia y 0.
- Floats: usar f32/f64 IEEE 754; el decoder acepta ambos y convierte a F32. Strings UTF-8.
- `crc32`: implementar CRC32 estándar (polinomio IEEE) en `cbor.h`/`doc_file.h`, sin CRT.

### 5.4 Apertura y replay

1. Leer cabecera; si no es `PZCB` → no es CBOR nuestro.
2. Leer registro base; validar CRC y CBOR; construir modelo + assets.
3. Leer patches secuenciales:
   - validar CRC, `seq` incremental y CBOR;
   - agregar `assets_added` al mapa de assets;
   - reemplazar el proyecto por el del patch.
4. Si el último registro está truncado o tiene CRC inválido:
   - usar el último estado válido;
   - registrar diagnóstico/aviso para mostrar al usuario (“se descartó el último guardado
     parcial”);
   - truncar el archivo al final del último registro válido en el próximo guardado o al
     abrir si es seguro.
5. Si la base es inválida o falta → fallo de apertura con error visible. No abrir pestaña
   parcialmente.
6. Completar referencias inválidas: si un `plantaId` no existe, tratarlo como 0; si un
   `assetId` no existe, es error de archivo corrupto (no inventar imagen).

### 5.5 Escritura, patches y compactación

- **Snapshot base (Exportar / compactar / archivo nuevo):**
  1. serializar proyecto actual + todos los assets referenciados (mejor: todos los assets
     vivos del doc; el GC se hace en compactación);
  2. escribir a un temporal en el mismo directorio (`<path>.tmp` o `.tmp-<pid>`), con
     `FlushFileBuffers`, cerrar;
  3. reemplazar atómicamente con `MoveFileExW(..., MOVEFILE_REPLACE_EXISTING |
     MOVEFILE_WRITE_THROUGH)`;
  4. si falla, borrar el temporal y dejar el archivo original intacto;
  5. reabrir el handle de escritura del documento (Windows no permite reemplazar/renombrar
     con el handle abierto de forma sencilla; cerrar antes de reemplazar).
- **Patch (autoguardado):**
  - payload con proyecto actual (sin assets) + assets agregados desde el último
    patch/base;
  - `size`/CRC se conocen tras serializar; abrir append, escribir registro completo,
    opcionalmente flush al SO; actualizar offset/seq;
  - si falla la escritura, no marcar el documento como guardado; marcar error y conservar
    dirty;
  - no escribir patches si no hay cambios.
- **Compactación:**
  - se fuerza en `Guardar`/`Ctrl+S` (siempre, aunque no haya cambios) y en `Exportar` (para
    el archivo exportado no aplica al original);
  - automática al superar `patches_bytes >= 40% del tamaño del snapshot` o `patch_count >
    100`; se evalúa después de cada append;
  - al compactar se descartan assets que ya no referencia el proyecto;
  - tras compactar, `patch_count = 0`, `assets_added` vacío.
- **Consistencia externa:** antes de append/compactar, comparar tamaño y mtime del archivo
  con los registrados al abrir/último guardado; si cambió fuera de la app, no escribir y
  pasar a estado Error con mensaje claro. No abrir dos pestañas del mismo path.

### 5.6 Capa `DocFile`

`doc_file.h` expone una API conceptual:

- `DocFile_Open(path, &file, &model, &err)` — detecta `PZCB` o delega a legacy JSON.
- `DocFile_WriteSnapshot(path, model, &err)` — escritura atómica (nuevo/exportar/compactar).
- `DocFile_AppendPatch(&file, model, new_assets, &err)`.
- `DocFile_Compact(&file, model, &err)`.
- `DocFile_Flush/Close`.

Mantenerla separada del modelo y de la UI. El estado de archivo guarda path, handle,
`base_size`, `file_size`, `patch_count`, `last_seq`, `assets_in_file`, mtime de referencia.

---

## 6. Autoguardado y ciclo de guardado

Constantes iniciales (ajustables en un solo lugar):

```cpp
AUTOSAVE_INTERVAL_MS      = 5000
AUTOSAVE_DEBOUNCE_MS      = 280
AUTOSAVE_MAX_DIRTY_MS     = 10000
COMPACT_PATCH_RATIO       = 0.40   // patch bytes / base bytes
COMPACT_PATCH_COUNT_MAX   = 100
```

### 6.1 Estados

Por documento: `Saved`, `Dirty`, `Saving`, `Error`.

Texto visible en topbar/pestaña:

- `Saved` → `Guardado`
- `Dirty` → `Cambios sin guardar`
- `Saving` → `Guardando…`
- `Error` → `Error al guardar` (con tooltip/detalle del `ErrorStatus`)

En la pestaña, un punto/indicador de dirty/error además del nombre del archivo.

### 6.2 Reglas

- Toda mutación del modelo llama a `Doc_MarkDirty(doc, now)`:
  - si pasa de Saved a Dirty: `dirty_since = now`, `next_save = now + 5000`;
  - actualiza `last_edit = now`;
  - no marca dirty durante carga/importación inicial ni durante render.
- En cada frame, `Autosave_Update(app, now)` recorre todos los docs:
  - si `Dirty` y `now >= next_save`:
    - si `now - last_edit >= 280 ms` → escribir patch;
    - si no, y `now - dirty_since >= 10000 ms` → escribir patch igualmente (límite máximo
      durante escritura continua);
    - si no, dejar para el siguiente frame/tick.
  - tras append OK: `Saved`, limpiar `dirty_since`; si se supera umbral de compactación,
    compactar (en el mismo tick) y volver a `Saved`.
  - si append falla: `Error`, conservar dirty; reintentar en el próximo tick o en guardado
    manual.
- **Guardar / Ctrl+S:** escribir snapshot compactado directamente (si hay cambios o no),
  reemplazar atómicamente, `Saved`, resetear timers. Mostrar toast `Proyecto guardado.`
  (o error).
- **Cerrar pestaña / cambiar pestaña / perder foco / cerrar ventana:** si está Dirty,
  append de patch inmediato (ignora debounce/intervalo). Antes de cerrar ventana, recorrer
  todos los docs; si algún flush falla, mostrar error y no cerrar silenciosamente.
- **Exportar:** flush append si está dirty, luego `DocFile_WriteSnapshot` al path elegido;
  no cambia el path ni el estado del documento original; toast de éxito/error.
- **Abrir/Nuevo/Ejemplo:** si la escritura inicial falla, no dejar pestaña “fantasma”; mostrar
  error.
- No hay archivo interno de recuperación ni IndexedDB. El único estado persistente es el
  archivo `.cbor`.

### 6.3 Cambios en el archivo de trabajo y handles

- Mantener un handle de escritura abierto por documento para append. En compactación/guardar
  manual: cerrar handle de escritura, escribir temporal, renombrar, reabrir.
- Para leer/replay al abrir se puede cargar el archivo entero en la arena del documento o
  usar reads por streaming; con archivos de ~20 MB, cargar entero es aceptable en una
  primera versión, pero `DocFile` debe liberar el buffer tras parsear (los assets se copian
  a la arena del modelo o se guardan como slices del buffer; elegir una de las dos y ser
  consistente). Preferencia: copiar assets al arena del documento y liberar buffer temporal.
- Toda la E/S usa UTF-8 en la app y UTF-16 solo en el borde Win32 (`base.h` ya tiene
  helpers de conversión).

---

## 7. Plataforma, Entrada de archivos e Imágenes

### 7.1 Extensiones en `base.h` + `main.cpp`

Agregar al borde de plataforma (implementación en `main.cpp`, declaración en `base.h`):

- Archivos:
  - `Platform_FileWriteAtomic(path, bytes, err)` / o primitivas para crear temporal,
    append, flush, rename;
  - handle de archivo con open append/close/flush/truncate (para patches);
  - `Platform_FileGetInfo` (existe/tamaño/mtime) y `Platform_FileDelete`;
  - `Platform_FileWriteAll`/`ReadAt` si se necesita.
- Diálogos nativos:
  - `Platform_DialogOpenFile(arena, filters, multi, &paths, err)`;
  - `Platform_DialogSaveFile(arena, default_name, filter, &path, err)`.
  - Implementar con `GetOpenFileNameW`/`GetSaveFileNameW` (agregar `comdlg32.lib` al link
    de `build.bat`), o `IFileOpenDialog` si se prefiere; devolver rutas UTF-8 en arena.
  - Filtros: proyectos `*.cbor;*.json`, imágenes `*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tga`.
- Imágenes:
  - helper para decodificar bytes desde memoria y subir a D3D11 texture (usar stb ya
    incluido); no reimplementar decoders.
  - Para codificar PNG de recorte, usar `stbi_write_png_to_func` en `images.h` (stb ya está
    en el TU); no usar `malloc/free` directamente en app.
- Las funciones de plataforma deben devolver `B8` + `ErrorStatus *err` y seguir la política
  de errores de `DESIGN.md` (sin excepciones).

### 7.2 Selección de archivos en la UI

- `Nuevo` (botón `+` en tab strip): `SaveFile` para `.cbor`; si cancela, no hacer nada;
  crear doc vacío con ese path y escribir snapshot base; abrir pestaña.
- `Abrir` (botón en tab strip / `Ctrl+O`): `OpenFile` con filtro `.cbor;*.json`; si es JSON
  legacy, tras parsear pedir `SaveFile` para `.cbor`; si cancela, no abrir; si es CBOR,
  abrir directo. Cada archivo va a una pestaña nueva; si ya está abierto, enfocar.
- `Exportar` (topbar): `SaveFile` con nombre sugerido (por ejemplo `<nombre>-export.cbor`);
  escribir snapshot limpio; no modificar el documento original.
- `Guardar` (topbar) y `Ctrl+S`: compactar el documento activo.
- `Ejemplo` (solo en estado vacío; quizás también en algún menú futuro): pedir `SaveFile`
  `.cbor`, construir el documento demo y escribir snapshot; abrir pestaña.
- Subir croquis/planta: `OpenFile` de imágenes; no se usa input HTML.
- No implementar drag & drop de archivos en esta iteración salvo que sobre tiempo; no es
  requisito de las decisiones.

---

## 8. UI y UX

### 8.1 Estructura general (se mantiene la navegación)

1. **Topbar** (~56–60 px): marca `P` + “Piezas / control de prefabricados”, breadcrumbs
   `Edificio / Bloque / Croquis`, acciones a la derecha: `Repetidas`, `Guardar`, `Exportar`,
   y estado de guardado. Sin botón `Ejemplo` en topbar (queda en estado vacío).
2. **Tab strip** (~32 px) debajo del topbar: pestañas de documentos con nombre de archivo,
   indicador dirty/error y `×`; botones `+` (Nuevo) y `Abrir…`; scroll horizontal si hay
   muchas. `Ctrl+W` opcional para cerrar pestaña activa.
3. **Sidebar izquierda** (286 px; responsive ~240): título `Estructura` + botón `+` para
   nuevo edificio; árbol Edificio → Bloques → Croquis + sección Plantas; acciones por fila
   visibles en hover/selección (+ bloque, + planta, + croquis, renombrar, eliminar); al pie
   `Guía rápida`.
4. **Centro** (flex):
   - canvas shell con imagen del croquis y overlays;
   - toolbar flotante arriba-izquierda: `Seleccionar (V)`, `Pieza (P)`, separador,
     `Ajustar (F)`, zoom `+`/`-`; sin `Escala` ni `Detectar`;
   - badge informativo abajo-izquierda (zoom, cantidad de piezas, herramienta);
   - minimapa de planta abajo-derecha con toggle colapsar y botón `Ubicar`;
   - estado vacío centrado cuando no hay croquis seleccionado (con `Cargar ejemplo` y
     `Nuevo edificio`).
5. **Lista de piezas** (antes bandeja; ~170 px abajo del centro): una sola lista horizontal
   de piezas del croquis activo, sin tabs. Cada tarjeta: miniatura derivada, clave o “Sin
   clave”, resumen de estimación/generador, indicador de completa/incompleta, y acciones
   (eliminar). Clic selecciona pieza, resalta el polígono en canvas y abre inspector.
   Título/contador por ejemplo `Piezas (N)`.
6. **Inspector derecho** (344 px; responsive ~310): contextual:
   - sin edificio → Nuevo edificio;
   - edificio sin croquis → bloques/plantas + acciones;
   - croquis sin pieza → datos del croquis, ubicación en planta, resumen (total,
     incompletas, completas), botón `Dibujar pieza` opcional;
   - pieza seleccionada → cabecera/eliminar, estado derivado Completa/Incompleta, thumb,
     alertas, formulario (`Clave`, `Eje`, `Área`, `Referencia`, `Núm. de estimación`,
     `Núm. de generador`), botón `Guardar ficha`. Sin acciones de colocar/quitar
     thumbstack ni área sugerida.
7. **Modales:** crop de croquis/planta, editor de ubicación (`cue`), editor de planta,
   repetidas, guía rápida, confirmaciones, alerta, pedir texto (renombrar/crear) y pedir
   número si queda alguno. Los diálogos del SO se usan solo para archivos.
8. **Toasts:** abajo al centro, tipos info/success/warn/error, con duración.

### 8.2 Interacción del canvas

- Herramientas: `Select` y `Polygon`. Se elimina `calibrate`.
- Seleccionar: clic sobre pieza la selecciona; clic en vacío deselecciona; arrastrar vacío
  (o botón central/espacio) hace pan; rueda hace zoom alrededor del cursor (0.05–8);
  `F` ajusta; handles de vértices del polígono seleccionado se arrastran con snap al
  crop/rango; al soltar actualiza polígono/derivados y marca dirty.
- Polígono: clic agrega vértice clamp al `crop`; clic cerca del primer vértice con ≥3
  cierra; doble clic/Enter cierra (eliminando duplicado cercano); Esc cancela; menos de 3,
  bbox <4 o área de pantalla/polígono degenerada → aviso y no crea pieza.
- Al crear una pieza manual: campos vacíos (sin lastMeta), se selecciona, se abre ficha,
  tool vuelve a `Select`, se marca dirty. No hay thumbstack ni `placed`.
- `Supr`/`Backspace` sobre pieza seleccionada pide confirmación y elimina.
- Dibujo de piezas: relleno/borde según completa/incompleta/seleccionada; color de label
  de clave; sin overlays de calibración, sin líderes a markers.
- El minimapa y el editor de `cue` se mantienen exactamente como en la demo (planta
  asignada, banda roja para el croquis actual, bandas azules para otros croquis del mismo
  edificio en la misma planta, etiquetas).

### 8.3 Edición de texto y formularios

- Usar `UI_TextInput`/`UI_TextEdit` del framework.
- Mantener un `UI_TextEdit` por campo visible del inspector, con buffer de capacidad fija;
  inicializar al cambiar pieza/croquis/selección. No reinitializar mientras el campo tiene
  foco (como hacía `renderInspector` de la demo).
- Al cambiar el texto, copiar al campo del modelo y `Doc_MarkDirty`.
- `Guardar ficha`: trim de strings, validar; marcar bordes inválidos en campos requeridos;
  foco al primer inválido; opcionales faltantes → modal de confirmación; toast de guardado.
- Inputs de búsqueda/filtros no requeridos.
- `Repetidas`: modal con selector `Por clave` / `Por referencia`, tabla con grupos >1
  ordenados por cantidad, columnas: valor + refs/áreas, estimaciones (chips), cantidad,
  ubicaciones; botón `Ver` navega al croquis/pieza y cierra modal. Implementar tabla con
  layout/scroll propio (o `UI_Table*` si encaja; si no, cajas/scroll).
- Guía rápida: actualizar textos para reflejar que no hay detección/calibración; mantener
  el aviso de la guía si aplica.

### 8.4 Tema y mejoras UI/UX

- Tokens de color equivalentes al tema oscuro de la demo:
  fondo `#070c16`, paneles `#0b1220/#0f192b`, líneas `#223354`, texto `#e8eef9`,
  muted `#8fa2c4`, accent `#38bdf8`, ok `#34d399`, amber `#fbbf24`, danger `#fb7185`,
  página `#ffffff`.
- Mantener la fuente del framework (JetBrains Mono cargada en `main.cpp`) en esta
  iteración; no introducir un sistema de pesos. Mejorar legibilidad usando jerarquía por
  tamaño/color (evitar 9–10 px para textos importantes; tamaños mínimos ~11–12 px para
  metadatos y ~13–15 px para cuerpo; títulos 18–22 px dentro del rango 10–26 del atlas).
- Iconos: usar `icons.h` actual (ampliar con iconos 8x8 simples si hace falta) o glifos
  simples dibujados con primitivas; evitar depender de emojis/Unicode que la fuente no
  tenga. Botones con tooltip y estado hover/active claros.
- Todas las acciones destructivas con confirmación; feedback visible mediante toast y
  estado de guardado; estados vacíos con próxima acción clara.
- Responsive como la demo: a ≤1250 px estrechar sidebars y ocultar etiquetas de toolbar
  manteniendo iconos; tamaño mínimo de ventana sugerido ~1050x700 (aplicar si es simple).
- Keyboard shortcuts: `V`, `P`, `F`, `+`, `-`, `Enter`, `Esc`, `Supr`, `Ctrl+S`, `Ctrl+O`,
  `Ctrl+W` (opcional). No interceptar atajos mientras hay foco en un TextInput.

---

## 9. Importador JSON legacy

### 9.1 Detección

- Al abrir un archivo:
  1. leer primeros bytes; si empieza con `PZCB` → abrir como CBOR.
  2. si no, intentar JSON legacy:
     - aceptar BOM UTF-8 y espacios iniciales;
     - parsear JSON estricto con parser propio (`legacy_json.h`);
     - si falla, error de apertura con offset/línea.
- No confiar en la extensión. Un `.json` con contenido CBOR o viceversa se detecta por
  contenido.

### 9.2 Parser JSON y base64

- Parser propio en C-style C++ sobre arena temporal, sin STL/CRT:
  - soporta objetos, arrays, strings UTF-8 con escapes `\" \\ \/ \b \f \n \r \t \uXXXX`
    (incluidos pares sustitutos), números (int/float), `true/false/null`;
  - límite de profundidad (p. ej. 64) y validación de UTF-8;
  - DOM simple (nodos con tipo, hijos/keys en arrays) o parseo dirigido al esquema; la
    primera opción es más simple para tolerar campos desconocidos.
- Base64 decoder para `dataUrl`: parsear `data:<mime>;base64,<payload>`; decodificar a
  bytes crudos; validar padding/caracteres; error si no es data URL base64 válida.
- El JSON de ejemplo pesa hasta 16,5 MB; parsear en arena temporal y liberar al terminar.
  Medir; mostrar toast de éxito/error; no bloquear en exceso (en C++ debería ser rápido).

### 9.3 Mapeo legacy → modelo nuevo

- Envoltorio esperado: `{ "app": "piezas-mvp", "project": { "edificios": [...] },
  "assets": [...] }`; requerir `project.edificios` array; tolerar archivos sin `app` o
  `lastMeta`; ignorar `version`, `exportedAt`, `nombre` de proyecto.
- Assets legacy: por cada `{id, name, dataUrl, width, height}`:
  - decodificar `dataUrl` a bytes crudos;
  - asignar nuevo `U64 id` y registrar mapa `id_legacy_string -> U64`;
  - dimensiones: usar width/height del JSON si son positivos; si faltan, decodificar
    cabecera con stb desde los bytes;
  - `name` fallback `"imagen"`.
- Edificios/Bloques/Croquis/Plantas:
  - asignar IDs nuevos; mapear referencias `assetId` y `plantaId` a los nuevos IDs;
  - `planta.crop` legacy se ignora (el asset legacy de planta ya está recortado);
  - `croquis.crop` legacy `{x,y,w,h}` → `RectPx` redondeado/clamp; si falta o es inválido,
    fallback al tamaño completo del asset;
  - `cue` legacy `{x,y,w,h}` → `RectPx` + `has_cue=true`; si es null/ausente → `has_cue=false`;
  - `calibracion` se ignora.
- Piezas:
  - `polygon` → `Vec2F32[]`; ignorar piezas con menos de 3 puntos o polygon inválido
    (reportar en diagnóstico; no corromper el resto) — decidir si abortar o saltar; para
    fixtures conocidos no ocurre. Preferencia: omitir piezas inválidas y contar aviso.
  - `clave`, `area`, `referencia`, `numEstimacion`, `numGenerador` a texto (trim solo de
    espacios de control? conservar contenido; validar UTF-8); `eje = ""`.
  - Ignorar `bbox`, `areaAuto`, `placed`, `marker`, `status`, `source`, `thumb`,
    `createdAt`, `updatedAt`.
- Al final:
  - validar que todo `assetId`/`plantaId` referenciado exista (si no, error o null según
    campo; `plantaId` inválido → 0; `assetId` inválido → error de importación);
  - pedir destino `.cbor`, escribir snapshot base y abrir como documento normal.
- Tests: importar los dos fixtures actuales y verificar conteos y que referencias/assets
  existen; además fixtures sintéticos para nulls/opcionales/IDs repetidos.

---

## 10. Documento Ejemplo

- Copiar los dos assets necesarios desde la demo a `apps/contador-desktop/assets/images/`
  (o subcarpeta `demo/`): `posterior-a.png` y `lat-izq-a.png`, o generarlos como assets
  embebidos si se prefiere evitar dependencia de archivos; propuesta: copiarlos como assets
  del proyecto desktop y cargarlos con `App_Path`.
- Construcción (equivalente a `demo.js`):
  - `posterior` (asset original) y `lateral` (asset original);
  - planta `Planta esquemática` como recorte `{935, 790, 265, 210}` de `posterior`,
    recodificado a PNG como asset propio;
  - edificio `Cuerpo A`, bloque `Bloque 1`;
  - croquis `Posterior Cuerpo A` con `posterior`, crop `{10,130,1200,600}` y cue
    `{12,28,220,16}` en la planta;
  - croquis `Lat Izquierda Cuerpo A` con `lateral`, crop `{10,120,1200,620}` y cue
    `{8,38,15,130}`;
  - sin piezas.
- Al pulsar `Cargar ejemplo` en estado vacío: pedir path `.cbor`, construir este documento
  (crop/encode de planta), escribir snapshot y abrir tab.

---

## 11. Tests y build

### 11.1 Build

- `apps/contador-desktop/build.bat`: agregar librerías necesarias para diálogos de archivo
  (por ejemplo `comdlg32.lib`, y `ole32.lib`/`shell32.lib` si se usa IFileDialog) a
  `LINKER_FLAGS`; mantener `main.cpp` como único TU y los flags actuales.
- `apps/contador-desktop/run.bat` sigue ejecutando el `.exe` desde `BUILD.out`.
- Hito 0: corregir `tests/base_test.cpp` (`#include "../code/big-dog-fw/base.h"`) y
  verificar que `test.bat` compila y corre.

### 11.2 Test suite nueva

Agregar tests C++ sin D3D/Win32 en `apps/contador-desktop/tests/contador_test.cpp` (o
varios incluidos), compilados por `test.bat` (ajustar `test.bat` para compilar y correr
`base_test` y `contador_test`; usar arena temporal y archivos bajo `BUILD.out` limpiándolos
al final). Los módulos de app testeados deben poder incluirse sin `main.cpp`:

- **CBOR:** roundtrip de todos los tipos usados (map, array, text, bytes, u64, i64, f32/f64,
  bool, null); rechazo de truncados, longitudes inválidas, UTF-8 inválido, profundidad
  excesiva; bytes con `\0`.
- **CRC32:** vector conocido.
- **Contenedor `.cbor`:**
  - escribir snapshot y leerlo con modelo/assets idénticos;
  - append de patches y replay con assets acumulados y último modelo;
  - archivo con último registro truncado/CRC corrupto → recupera último estado válido;
  - archivo sin base/magic inválido → error;
  - compactación elimina assets muertos y patches; el archivo resultante se lee como base;
  - `seq` fuera de orden → error/parada.
- **Modelo/geometría:** bbox, centroid, point-in-polygon, normalización de clave, reglas
  required/optional, validación de generador (solo dígitos, preservar ceros), agrupación de
  repetidas, `RectPx` clamp/round.
- **Legacy import:** parsear fixtures `apps/web-demo/json_examples/*.json` (si existen;
  verificar conteos esperados de edificios/croquis/piezas/assets y que `eje` queda vacío,
  `has_cue`, `plantaId`, bytes de assets no vacíos); base64; JSON malformado; campos
  desconocidos ignorados; data URL inválida.
- **Autosave:** si se separa la lógica de tiempo en funciones puras, testear con reloj
  simulado: dirty + debounce, tick 5s, máximo 10s, flush inmediato, error de escritura
  mantiene dirty, compactación en guardado manual/umbral.
- **Imágenes/UV:** cálculo de UV de miniatura con padding/clamp; crop clamp; PNG encode a
  memoria (si stb está disponible en test) sin CRT directo.

### 11.3 Verificación manual mínima (por hito y final)

- Crear `Nuevo` → pide path `.cbor`; editar nombres/agregar bloque/planta/croquis; ver
  dirty → autoguardado a los ~5 s y estado `Guardado`.
- Cambiar entre 2–3 pestañas con autoguardados independientes; cerrar una y verificar
  flush; reabrir archivo y comprobar persistencia.
- `Ctrl+S` compacta (tamaño del archivo baja/queda solo base); `Exportar` genera copia
  abrible; abrir copia exportada.
- Simular cierre/crash dejando un final truncado (copiar archivo y cortar bytes) → abrir
  recupera hasta último patch válido.
- Subir croquis (imagen) → crop → seleccionar, pan/zoom/fit; subir planta → crop; asignar
  planta y dibujar/guardar `cue`; minimapa y editor de cue.
- Dibujar polígono con todos los cierres (clic en primer vértice, doble clic, Enter,
  Esc); arrastrar vértices; eliminar pieza con confirmación; crear pieza nueva vacía.
- Completar ficha: probar obligatorios faltantes, generador con letras/espacios, opcionales
  faltantes (incluido eje), guardar; verificar miniatura derivada en lista e inspector.
- Repetidas por clave y por referencia; `Ver` navega a pieza/croquis.
- Abrir los dos JSON legacy (elegir destino `.cbor`): verificar apertura, assets,
  edificios/croquis/piezas, ubicación y que se puede guardar/autoguardar; cancelar destino
  no abre nada.
- Cargar ejemplo desde estado vacío → pide destino `.cbor`, crea proyecto y assets;
  verificar croquis y minimapa.
- Revisar foco de teclado en inputs (atajos no se disparan al escribir); errores de archivo
  (permisos, path inválido, archivo externo modificado) muestran error y no corrompen.
- Compilar con `/W4` sin warnings nuevos; correr `test.bat` verde.

---

## 12. Riesgos y decisiones abiertas menores

- **Rendimiento de apertura/JSON legacy:** archivos de 16,5 MB; el parser propio debe ser
  razonablemente rápido y liberar arenas temporales. Medir antes de optimizar.
- **Memoria de imágenes:** no mantener todas las texturas decodificadas; cache lazy y
  liberar al cerrar doc. Los bytes crudos de assets sí viven en el arena del doc.
- **Guardado en Windows:** compartir/cerrar handles correctamente al reemplazar; usar
  `MoveFileExW` con reemplazo y write-through; no dejar temporales huérfanos. Si dos
  instancias externas modifican el archivo, detectar por tamaño/mtime y bloquear escritura.
- **Patches y crash:** registro con `size + CRC`; si un append queda a medias, el replay se
  detiene en el último registro válido y el archivo se trunca/compacta después. No hace
  falta WAL separado.
- **Campos de texto:** buffers fijos acotados; decidir capacidades exactas al implementar
  (sugerido 256/512 bytes) y documentar truncado legacy.
- **Arena por documento:** todas las asignaciones del modelo deben salir del arena del doc
  para cerrar sin fugas; no usar `Platform_MemAlloc` directo en estructuras del modelo sin
  dueño claro.
- **WAD/offsets:** descartado para esta versión; `DocFile` deja la puerta abierta a una
  tabla de assets en el futuro sin cambiar IDs ni modelo.
- **Calculadora de área:** no implementar ahora; no agregar campos al modelo para
  anticiparla. Cuando llegue, evaluar expresión sobre `area` (texto) y definir si se guarda
  expresión o resultado.
- **Tests existentes:** `base_test.cpp` tiene el include roto por el cambio de framework;
  arreglarlo no es parte funcional pero es necesario para una suite verde.

---

## 13. Hitos de implementación

Cada hito debe dejar `build.bat` compilando sin errores y, cuando aplique, `test.bat`
verde. No avanzar al siguiente sin cumplir los criterios de “Terminado cuando”.

### Hito 0 — Baseline y saneamiento

- Corregir include de `tests/base_test.cpp` y verificar `test.bat`.
- Confirmar que `build.bat` compila la demo actual (referencia).
- Crear esqueleto de `code/app/` y reemplazar la inclusión/llamadas de `DemoUI_*` por
  stubs `App_*` (sin funcionalidad todavía).
- Terminado cuando: framework compila y corre; la app arranca mostrando una ventana vacía
  sin crashes; `test.bat` corre.

### Hito 1 — Plataforma de archivos e imágenes

- Extender `base.h`/`main.cpp`: E/S de archivos (append/flush/atomic rename/delete/info),
  diálogos Open/Save, decode de imagen desde memoria y encode PNG de recorte.
- Implementar `cbor.h` con writer/reader y tests unitarios de CBOR/CRC.
- Terminado cuando: tests de CBOR pasan; una prueba manual (temporal) puede abrir diálogo,
  escribir/renombrar un archivo y decodificar/codificar una imagen.

### Hito 2 — Modelo, geometría y validación

- Definir structs, arenas por documento, helpers de arrays/IDs, geometría, validación,
  normalización, repetidas.
- Implementar `model.h` y tests.
- Terminado cuando: tests de modelo/geometría/validación pasan.

### Hito 3 — Contenedor `.cbor`, snapshots y patches

- Implementar `doc_file.h`: header, records, CRC, base, append patch, replay con cola
  truncada, compactación atómica, GC de assets, estado de archivo.
- Tests de contenedor y compactación.
- Terminado cuando: tests de archivo pasan; se puede crear snapshot + patches y releer el
  modelo/assets correctamente tras truncar cola y tras compactar.

### Hito 4 — Documentos múltiples, pestañas y ciclo de guardado

- `App`/`Doc`/`DocUi`, lista de documentos, operaciones Nuevo/Abrir/Guardar/Exportar/Cerrar
  con diálogos y prompts de destino; detección por contenido (CBOR; JSON aún stub hasta
  hito 8).
- `autosave.h`: dirty, timers 5 s/280 ms/10 s, flush en cambio/cierre/foco, compactación en
  guardar manual, estados y errores; tests con reloj simulado.
- UI básica de topbar + tab strip + estados vacíos + toasts + layout de paneles vacíos.
- Terminado cuando: puedo crear dos documentos `.cbor`, alternar pestañas, ver dirty/guardado
  y comprobar que cada archivo se actualiza por separado; `Ctrl+S` compacta; Exportar produce
  copia; cerrar y reabrir conserva datos.

### Hito 5 — Assets, cropping y texturas

- Implementar `images.h`: carga de archivo de imagen, crop modal, crop de planta a PNG,
  cache de texturas, UV de miniaturas, liberación al cerrar doc.
- UI de crop y flujo de subida de croquis/planta en árbol/inspector.
- Terminado cuando: se puede crear edificio/bloque, subir croquis con recorte, subir y
  recortar planta, verlas en canvas/minimapa y todo persiste tras reabrir `.cbor`.

### Hito 6 — Árbol, inspector y canvas de croquis

- Sidebar Estructura + Plantas con acciones (crear/renombrar/eliminar y confirmaciones).
- Canvas: pan/zoom/fit, selección de piezas, dibujo de polígonos, edición de vértices,
  colores/estado derivado, label de clave, atajos; sin calibración/detección/thumbstacks.
- Inspector contextual del croquis (sin pieza) y formulario de pieza con `eje`, campos
  obligatorios/opcionales, validaciones, guardar ficha; lista única de piezas con miniaturas
  derivadas y selección sincronizada con canvas.
- Terminado cuando: flujo dibujar → completar ficha → guardar → repetir y navegar funciona
  con persistencia; no quedan referencias a features eliminadas.

### Hito 7 — Plantas, ubicación y minimapa

- Selector de planta del croquis, editor de `cue` con bandas de otros croquis, minimapa con
  colapsar/Ubicar, editor de planta (nombre/eliminar).
- Terminado cuando: se puede asignar planta, marcar/editar/quitar cue, ver minimapa y
  persiste al reabrir.

### Hito 8 — Importador JSON legacy

- Implementar `legacy_json.h` (parser JSON, base64, mapeo) y la integración en Abrir:
  detección automática, destino `.cbor`, errores y avisos de truncado/omisión.
- Tests con los dos fixtures reales y sintéticos.
- Terminado cuando: abrir ambos JSON crea un `.cbor` con el modelo convertido (sin campos
  eliminados, con `eje=""`, assets como bytes crudos) y el documento funciona en la UI.

### Hito 9 — Ejemplo, repetidas y guía rápida

- Copiar assets de ejemplo al proyecto desktop y construir el documento Ejemplo con crop de
  planta PNG.
- Modal de Repetidas (clave/referencia, tabla, navegación Ver).
- Actualizar Guía rápida y textos; estados vacíos (Cargar ejemplo / Nuevo edificio / Abrir).
- Terminado cuando: desde estado vacío cargo ejemplo, se abre en pestaña tras pedir path,
  minimapa/croquis funcionan y Repetidas navega correctamente.

### Hito 10 — Pulido UI/UX y verificación final

- Pasada de tema, tamaños tipográficos, iconos, hovers/focus, responsive, tooltips,
  títulos de ventana, confirmaciones y mensajes de error.
- Completar checklist manual de §11.3, revisar warnings `/W4`, correr toda la suite.
- Terminado cuando: build limpio, tests verdes, checklist manual completo y no quedan
  referencias a autodetección/calibración/thumbstacks en UI, modelo ni docs.
