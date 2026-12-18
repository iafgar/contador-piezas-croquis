# Iconos de UI: nomenclatura y fuente

Estado: **decidido** (investigación cerrada). Ámbito: `apps/contador-desktop` (Dear ImGui) y `apps/web-demo` (HTML).

## 1. Decisión

| Aspecto | Decisión |
|---|---|
| Filosofía de nombres | **Por acción**, en una capa semántica propia (`action.new`, `action.edit`, `action.close`…) |
| Proveedor de glifos | **Material Icons (versión estática)**, `MaterialIcons-Regular.ttf` |
| Licencia | Apache 2.0 (sin obligación de atribución) |
| Headers C++ | `IconsMaterialDesign.h` de [IconFontCppHeaders](https://github.com/juliettef/IconFontCppHeaders) |
| Integración | Icon font fusionada en la fuente base de Dear ImGui (`MergeMode`) |

Se descarta dibujar los SVG a mano y se descarta Material Symbols (variable) por los motivos de la §5.

## 2. Por qué esta nomenclatura

No existe un único estándar universal, pero sí varias convenciones consolidadas:

- **freedesktop.org Icon Naming Specification** — la referencia clásica de escritorio (GNOME/KDE). Organiza los nombres en categorías (*Actions, Applications, Categories, Devices, Emblems, Places, Status…*) y usa prefijos de dominio: `document-new`, `edit-copy`, `view-refresh`, `dialog-close`, `window-close`, `list-add`, `zoom-in`. Es exactamente el vocabulario descrito: hoja en blanco = `document-new`, X = `dialog-close`, lápiz = `document-edit`. <https://specifications.freedesktop.org/icon-naming-spec/latest/>
- **Material Symbols / Material Icons** (Google) — nombres por concepto: `add`, `edit`, `close`, `delete`, `save`, `search`. Apache 2.0.
- **SF Symbols** (Apple) — nombres jerárquicos con puntos: `doc.badge.plus`, `square.and.pencil`, `xmark`, `trash`.
- **Lucide / Feather / Tabler / Phosphor / Heroicons** — `kebab-case` y nombres **por apariencia** (`file-plus`, `pencil`, `floppy-disk`), no por uso. Lucide lo explica explícitamente: «name icons for what they depict, not how someone might use it». <https://lucide.dev/contribute/icons/naming-conventions>
- **Pictogrammers MDI** — usa términos software habituales y reserva `close` exclusivamente para cerrar (`*-remove` para otras X). <https://pictogrammers.com/docs/guides/icon-naming>

Hay por tanto dos filosofías en conflicto:

| Filosofía | Ventaja | Inconveniente |
|---|---|---|
| Nombrar por **acción** (freedesktop, Material) | La UI es estable aunque cambie el dibujo o el proveedor | El nombre depende del producto |
| Nombrar por **apariencia** (Lucide) | Reutilizable como librería genérica | `save` pasa a llamarse `floppy-disk`: acopla la UI al set |

Elegimos **por acción** y aislamos al proveedor detrás de una capa semántica. Así, cambiar de set de iconos solo implica cambiar el mapa, no la UI.

### Tus ejemplos en los distintos sistemas

| Acción | freedesktop | Material | SF Symbols | Lucide |
|---|---|---|---|---|
| Nuevo (hoja) | `document-new` | `note_add` / `add` | `doc.badge.plus` | `file-plus` |
| Editar (lápiz) | `document-edit`\* | `edit` / `create` | `square.and.pencil` | `pencil` / `square-pen` |
| Cerrar (X) | `window-close` | `close` | `xmark` | `x` |
| Guardar | `document-save` | `save` | `square.and.arrow.down` | `floppy-disk` |
| Borrar | `edit-delete` | `delete` | `trash` | `trash-2` |

(\*) `document-edit` es una extensión habitual de los themes, no del núcleo de la especificación.

## 3. Registro semántico

Los nombres de la izquierda son los que usa la UI. Los de la derecha son el glyph real de Material Icons. Codepoints verificados contra [`MaterialIcons-Regular.codepoints`](https://github.com/google/material-design-icons/blob/master/font/MaterialIcons-Regular.codepoints).

| Nombre semántico | Macro (`IconsMaterialDesign.h`) | Glyph | Codepoint |
|---|---|---|---|
| `action.new` | `ICON_MD_NOTE_ADD` | `note_add` | `e89c` |
| `action.add` | `ICON_MD_ADD` | `add` | `e145` |
| `action.edit` | `ICON_MD_EDIT` | `edit` (lápiz) | `e3c9` |
| `action.create` | `ICON_MD_CREATE` | `create` (lápiz sobre hoja) | `e150` |
| `action.close` | `ICON_MD_CLOSE` | `close` (X) | `e5cd` |
| `action.clear` | `ICON_MD_CLEAR` | `clear` (X) | `e14c` |
| `action.cancel` | `ICON_MD_CANCEL` | `cancel` | `e5c9` |
| `action.confirm` | `ICON_MD_CHECK` | `check` | `e5ca` |
| `action.delete` | `ICON_MD_DELETE` | `delete` | `e872` |
| `action.save` | `ICON_MD_SAVE` | `save` | `e161` |
| `action.search` | `ICON_MD_SEARCH` | `search` | `e8b6` |
| `action.copy` | `ICON_MD_CONTENT_COPY` | `content_copy` | `e14d` |
| `action.cut` | `ICON_MD_CONTENT_CUT` | `content_cut` | `e14e` |
| `action.paste` | `ICON_MD_CONTENT_PASTE` | `content_paste` | `e14f` |
| `action.undo` | `ICON_MD_UNDO` | `undo` | `e166` |
| `action.redo` | `ICON_MD_REDO` | `redo` | `e15a` |
| `action.refresh` | `ICON_MD_REFRESH` | `refresh` | `e5d5` |
| `action.open` | `ICON_MD_FOLDER_OPEN` | `folder_open` | `e2c8` |
| `action.folder` | `ICON_MD_FOLDER` | `folder` | `e2c7` |
| `action.zoom_in` | `ICON_MD_ZOOM_IN` | `zoom_in` | `e8ff` |
| `action.zoom_out` | `ICON_MD_ZOOM_OUT` | `zoom_out` | `e900` |
| `action.back` | `ICON_MD_ARROW_BACK` | `arrow_back` | `e5c4` |
| `action.settings` | `ICON_MD_SETTINGS` | `settings` | `e8b8` |

Reglas para ampliar este registro:

1. El nombre semántico describe **la acción**, nunca el dibujo (`action.close`, no `action.xmark`).
2. `kebab-case` en minúsculas (o `dot.case` agrupado por dominio, como aquí); inglés americano.
3. Un mismo concepto nunca dos nombres: si aparece un sinónimo, se documenta como alias del existente.
4. Solo se añade un glyph si hay una acción real que lo use en la UI.

## 4. Integración en Dear ImGui

El proyecto usa Dear ImGui **1.93.2 WIP** (`apps/contador-desktop/deps/imgui-master/imgui.h`), es decir ≥ 1.92: dispone del sistema de fuentes dinámico, por lo que **no hace falta precalcificar rangos de glyphs** si el backend soporta `ImGuiBackendFlags_RendererHasTextures`.

```cpp
#include "IconsMaterialDesign.h"

// Init, después de crear el contexto de ImGui:
ImGuiIO& io = ImGui::GetIO();
io.Fonts->AddFontDefaultVector();          // fuente de texto base

ImFontConfig icons_cfg;
icons_cfg.MergeMode = true;                // fusionar iconos en la fuente base
io.Fonts->AddFontFromFileTTF(FONT_ICON_FILE_NAME_MD, 0.0f, &icons_cfg);
```

Uso directo:

```cpp
ImGui::Button(ICON_MD_ADD " Nuevo");
ImGui::MenuItem(ICON_MD_EDIT " Editar");
ImGui::Button(ICON_MD_CLOSE);              // solo icono
```

Uso a través de la capa semántica (recomendado):

```cpp
// ui_icons.h: macros que envuelven los ICON_MD_* del registro
#define UI_ICON_NUEVO    ICON_MD_NOTE_ADD
#define UI_ICON_EDITAR   ICON_MD_EDIT
#define UI_ICON_CERRAR   ICON_MD_CLOSE
#define UI_ICON_ELIMINAR ICON_MD_DELETE
// ... el resto del registro

ImGui::Button(UI_ICON_NUEVO " Nuevo");
```

> `UI_ICON_*` son macros (literales de cadena con secuencias `\x`), no `constexpr const char*`: solo los literales se concatenan en tiempo de compilación, así que `UI_ICON_EDITAR " Editar"` forma una sola cadena. Es el mismo patrón que documenta Dear ImGui con `ICON_FA_SEARCH " Search"`.

### Fallback para backends antiguos

Si el backend no tiene `ImGuiBackendFlags_RendererHasTextures`, hay que pasar rangos explícitos (y el array debe permanecer vivo hasta que se construya el atlas):

```cpp
static const ImWchar icons_ranges[] = { ICON_MIN_MD, ICON_MAX_16_MD, 0 };
ImFontConfig icons_cfg;
icons_cfg.MergeMode = true;
io.Fonts->AddFontFromFileTTF(FONT_ICON_FILE_NAME_MD, 16.0f, &icons_cfg, icons_ranges);
```

Si se quiere ancho fijo para alinear iconos, usar `icons_cfg.GlyphMinAdvanceX` **pasando un tamaño explícito** en `AddFontFromFileTTF()`.

Referencia oficial: <https://github.com/ocornut/imgui/blob/master/docs/FONTS.md> (secciones *Using Icon Fonts* y *Troubleshooting*).

### Web demo

El mismo registro semántico se reutiliza en `apps/web-demo` cargando Material Symbols como fuente web y usando ligaduras:

```html
<span class="material-symbols-outlined">edit</span>
```

Los nombres de la columna «Glyph» del registro son válidos tanto en la TTF estática como en las ligaduras de Material Symbols.

## 5. Por qué NO otras opciones

| Opción | Motivo de descarte |
|---|---|
| **Material Symbols** (variable) | Es fuente variable con ejes `FILL`, `GRAD`, `opsz`, `wght`. El rasterizador por defecto de ImGui (`stb_truetype`) no aplica ejes variables; habría que compilar con `imgui_freetype` y validar el resultado. La versión estática evita el riesgo. |
| **Font Awesome 6 Free** | Funciona perfectamente (es el ejemplo de la doc de ImGui), pero exige atribución: fuentes bajo SIL OFL 1.1, iconos SVG bajo CC BY 4.0, código MIT. Los archivos llevan los comentarios embebidos, pero obliga a no eliminarlos. <https://fontawesome.com/license/free> |
| **Segoe MDL2 / Segoe Fluent Icons** | Ya vienen con Windows (cero assets que distribuir), pero no son redistribuibles y atan la UI a Windows. Útil solo como alternativa futura si el app deja de ser multiplataforma. |
| **SVG rasterizados en runtime** | Requiere añadir un rasterizador (nanoSVG/lunasvg/resvg) y gestionar texturas. No aporta nada frente a una icon font para iconos monocromos. |

## 6. Verificaciones pendientes al implementar

1. Confirmar si el backend de render de `contador-desktop` soporta `ImGuiBackendFlags_RendererHasTextures`. Si no, aplicar el fallback de la §4.
2. Añadir `MaterialIcons-Regular.ttf` y `IconsMaterialDesign.h` como dependencias/vendoring, con su licencia Apache 2.0.
3. Compilar con `/utf-8` en MSVC (los textos de la UI llevan acentos). Ya es el valor por defecto en los ejemplos de ImGui desde 2023.
4. Comprobar en `Metrics/Debugger > Fonts` que los glyphs `e000`–`f8ff` están realmente cargados (si aparecen cuadrados blancos, el problema es el atlas o los rangos).
5. Mantener `UI_ICON_*` (`ui_icons.h`) como único punto de entrada: ningún botón debe usar `ICON_MD_*` directamente.

## 7. Fuentes consultadas

- freedesktop.org Icon Naming Specification — <https://specifications.freedesktop.org/icon-naming-spec/latest/>
- Lucide, naming conventions — <https://lucide.dev/contribute/icons/naming-conventions>
- Pictogrammers, icon naming — <https://pictogrammers.com/docs/guides/icon-naming>
- Apple, Human Interface Guidelines / SF Symbols — <https://developer.apple.com/design/human-interface-guidelines/icons>
- Dear ImGui, Using Fonts — <https://github.com/ocornut/imgui/blob/master/docs/FONTS.md>
- IconFontCppHeaders — <https://github.com/juliettef/IconFontCppHeaders>
- Google Material Icons (TTF + codepoints) — <https://github.com/google/material-design-icons/tree/master/font>
- Font Awesome Free License — <https://fontawesome.com/license/free>
- Microsoft, Segoe MDL2 Assets — <https://learn.microsoft.com/en-us/windows/apps/design/style/segoe-ui-symbol-font>
