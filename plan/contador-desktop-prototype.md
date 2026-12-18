# Plan: prototipo de escritorio "contador de piezas" (C++ + ImGui)

Fecha: 2026-12-18. Versión 4.

Reemplaza a la versión 3 y se implementa desde cero: `apps/contador-desktop/code/` está vacío y las ramas `attempt/*` anteriores se descartan; no se reutiliza su código.

Las features futuras viven en `features/` y **no** forman parte de este plan.

---

## 0. Borradores archivados

No forman parte de este plan y no se usan como referencia para implementar:

- `plan/borradores/contador-desktop-prototype-v3.md`: versión 3 de este plan. Se deja como archivo histórico.
- `plan/features/borradores/reemplazar-imagen-croquis.md`: borrador de la feature "reemplazar la imagen de un croquis". Queda de lado; antes de retomarlo hay que revisarlo contra este plan.

## 1. Reglas para quien implementa

1. Leer este documento entero antes de empezar.
2. Implementar **un hito por vez**, en orden. No avanzar al siguiente hasta cumplir su lista "Terminado cuando".
3. Al terminar cada hito, `build.bat` debe compilar sin errores y la prueba manual del hito debe funcionar.
4. No agregar funcionalidad que no esté en este documento. Si algo no está definido o es ambiguo, preguntar antes de asumir.
5. No modificar nada dentro de `deps/`. Sí se pueden agregar dependencias nuevas en subcarpetas propias (por ejemplo `deps/icons/`), sin tocar las existentes.
6. Mantener el texto de la interfaz en español, con las palabras exactas de este documento (botones, avisos y guía rápida).
7. **Unity build:** todo el código propio se compila como una única unidad de traducción: `code/contador_unity.cpp` incluye los `.cpp` propios en orden. `build.bat` nunca compila `code\*.cpp` sueltos. Las dependencias y `third_party_stb.cpp` se compilan como unidades aparte.
8. **Capa base obligatoria:** el código propio no incluye cabeceras del CRT (`<stdio.h>`, `<stdlib.h>`, `<string.h>`, `<math.h>`, etc.) ni llama funciones de libc (`fopen`, `malloc`, `free`, `realloc`, `strcpy`, `strlen`, `memcpy`, `sprintf`, `vsnprintf`, `sscanf`, `qsort`, `assert`, etc.). Todo eso pasa por `base.h`. Las cabeceras del SO (`<windows.h>`, `<d3d11.h>`) solo se incluyen en `base_win32.cpp`, `main.cpp` y los backends de ImGui.
9. **Dependencias aisladas:** ImGui y stb pueden usar el CRT internamente; por ahora se permite. No se llaman funciones de libc desde el código propio y no se incluyen sus implementaciones dentro del unity.
10. **Alcance de "sin libc":** por ahora el objetivo es evitar libc en **nuestra** codebase, no eliminar el CRT del enlace final. El ejecutable sigue enlazando el CRT para las dependencias.
11. **Tiempo de compilación:** mantenerlo al mínimo es una regla de diseño. Por ahora no se mide ni se loguea.
12. **No consultar las ramas `attempt/*` anteriores** para resolver dudas de diseño: la única referencia es este documento.

---

## 2. Herramientas

| Componente | Ruta / versión |
|---|---|
| Visual Studio Community 2026 | `C:\Program Files\Microsoft Visual Studio\18\Community` |
| Entorno MSVC | `...\VC\Auxiliary\Build\vcvars64.bat` (MSVC 14.52: `cl.exe`, `link.exe`) |
| Windows SDK | 10.0.26100 en `C:\Program Files (x86)\Windows Kits\10` |
| Dear ImGui | 1.93.2 WIP, ya en `apps/contador-desktop/deps/imgui-master` |

`cl` y `link` no están en el PATH: siempre hay que llamar a `vcvars64.bat` primero (lo hace `build.bat`).

No usar el `clang++` que aparece en el PATH: es una compilación para ARM64 y no corresponde a este proyecto.

---

## 3. Tecnología

- **Lenguaje:** C++17 estilo C, en MSVC. **Prohibido en el código propio:** STL, excepciones, RTTI, `new`/`delete`, `std::` y toda función o cabecera del CRT/libc. El TU propio se compila con `/EHs-c-` y `/GR-`; ImGui se compila con `/EHsc` porque lo necesita.
- **Build:** unity build con un `build.bat` plano, sin CMake. Ventana Win32 + DirectX 11 + ImGui.
- **Capa base:** `base.h` declara y `base_win32.cpp` implementa todo lo que la app necesita del SO y de la biblioteca estándar: tipos base, `Arena`, memoria, texto, archivos, tiempo, debug y matemática. Para portar a otra plataforma se agrega otra implementación de `base.h` sin tocar el código de la app.
- **Imágenes:** `stb_image.h` (un solo archivo de cabecera), con su implementación en `third_party_stb.cpp`, fuera del unity.
- **Fuente:** la fuente por defecto de ImGui. Ya incluye los acentos del español; no cargar ninguna otra fuente de texto. La única excepción es la icon font de Material Icons, que se fusiona en la fuente base con `ImFontConfig::MergeMode` (ver `docs/ui-icons.md`).
- **Codificación:** todos los `.cpp`/`.h` en UTF-8. El build usa `/utf-8` para que los textos con acentos se vean bien.

### Dependencia que hay que bajar

`stb_image.h` **no está en el repositorio**. En el hito 1, descargarlo de `https://raw.githubusercontent.com/nothings/stb/master/stb_image.h` y guardarlo en `apps/contador-desktop/deps/stb/stb_image.h`.

Iconos de la interfaz (cuando la UI los necesite): `MaterialIcons-Regular.ttf` de `https://github.com/google/material-design-icons/tree/master/font`, `IconsMaterialDesign.h` de `https://github.com/juliettef/IconFontCppHeaders` y la licencia Apache 2.0, en `apps/contador-desktop/deps/icons/`. Los nombres semánticos y su glyph están en `docs/ui-icons.md`; la UI los usa solo a través de la capa `UI_ICON_*` (`ui_icons.h`).

---

## 4. Estructura de archivos

Todo el código propio va en `apps/contador-desktop/`. `code/` está vacío.

```
apps/contador-desktop/
  build.bat                  (hito 0)
  deps/
    imgui-master/            no tocar
    stb/stb_image.h          se baja en el hito 1
    icons/                   MaterialIcons-Regular.ttf, IconsMaterialDesign.h y LICENSE (Apache 2.0)
  build/                     salida del build (la crea build.bat)
  code/
    contador_unity.cpp       única unidad de compilación del código propio
    base.h                   capa base (hito 0)
    base_win32.cpp           implementación Win32 de base.h (hito 0)
    third_party_stb.cpp      STB_IMAGE_IMPLEMENTATION; fuera del unity (hito 1)
    main.cpp                 Win32 + DX11: ventana, bucle, archivos arrastrados (hito 0)
    app.h / app.cpp          estado de la interfaz y app_frame()
    foundation.h             Vec2, Rect, Handle, Array<T>, Pool<T>
    model.h / model.cpp      App global: tablas, altas, bajas en cascada,
                              validación de pieza, caja de imágenes de un bloque
    images.h / images.cpp    decodificar imagen, crear y liberar textura DX11
    geometry.h / geometry.cpp punto en polígono, distancia a segmento, centroide
    json.h / json.cpp        parser y escritor JSON
    storage.h / storage.cpp  guardar, cargar, importar formato legacy, base64
    view.h / view.cpp        cámara del lienzo: zoom, desplazamiento,
                              conversión lienzo <-> pantalla
    canvas.h / canvas.cpp    lienzo del bloque: collage, dibujo y herramientas
    structure.h / structure.cpp  panel "ESTRUCTURA"
    inspector.h / inspector.cpp  panel del inspector
    tray.h / tray.cpp        bandeja de piezas
    crop.h / crop.cpp        modal de recorte al importar una imagen
    dialogs.h / dialogs.cpp  avisos, confirmaciones y diálogo de nombre
    help.h / help.cpp        guía rápida
    ui_icons.h               capa semántica UI_ICON_* (macros) sobre Material Icons
```

Cada archivo se crea en el hito que lo necesita por primera vez.

### build.bat

```bat
@echo off
setlocal
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 (
  echo ERROR: no se pudo inicializar MSVC ^(vcvars64.bat^).
  exit /b 1
)
if not exist build mkdir build

rem Dependencias y stb: unidades aparte, en paralelo, con CRT permitido
cl /nologo /c /std:c++17 /EHsc /utf-8 /W3 /Zi /Od /MP ^
  /Icode /Ideps\stb /Ideps\imgui-master ^
  /Fobuild\ /Fdbuild\ ^
  deps\imgui-master\imgui.cpp ^
  deps\imgui-master\imgui_draw.cpp ^
  deps\imgui-master\imgui_tables.cpp ^
  deps\imgui-master\imgui_widgets.cpp ^
  deps\imgui-master\backends\imgui_impl_win32.cpp ^
  deps\imgui-master\backends\imgui_impl_dx11.cpp ^
  code\third_party_stb.cpp

rem Código propio: un solo TU, sin excepciones ni RTTI
cl /nologo /c /std:c++17 /EHs-c- /GR- /utf-8 /W3 /Zi /Od ^
  /Icode /Ideps\stb /Ideps\imgui-master /Ideps\icons ^
  /Fobuild\ /Fdbuild\ ^
  code\contador_unity.cpp

link /nologo /DEBUG /OUT:build\contador.exe /PDB:build\contador.pdb ^
  build\*.obj ^
  user32.lib gdi32.lib comdlg32.lib shell32.lib ole32.lib d3d11.lib dxgi.lib d3dcompiler.lib
```

Resultado: `build\contador.exe`. La línea de `code\third_party_stb.cpp` se agrega en el hito 1, cuando existe el archivo.

### Reglas del unity build

- `contador_unity.cpp` incluye los `.cpp` propios en orden de dependencia: primero `base_win32.cpp`, después los módulos y `main.cpp` al final.
- Cada `.cpp` incluye su `.h`; los `.h` usan `#pragma once`.
- Nada de `using namespace` a nivel de archivo. Los helpers internos son `static` y llevan prefijo del módulo (`static void canvas_...`), para que no colisionen al incluir todo en un solo TU.
- Los macros que se definan en un `.cpp` se `#undef`-ean al final o se reemplazan por constantes/funciones.
- ImGui, los backends, `third_party_stb.cpp` y todo lo que esté en `deps/` quedan fuera del unity.

### Tiempo de compilación

- El código propio es un solo TU: al editar un archivo se recompila solo `contador_unity.cpp`, no las dependencias.
- Las dependencias se compilan aparte y se pueden paralelizar con `/MP`. No se incluyen cabeceras pesadas desde módulos que no las necesitan.
- `base.h`, `foundation.h`, `model.h`, `geometry.h`, `json.h` y `storage.h` no incluyen `<windows.h>`, `<d3d11.h>` ni `imgui.h`.
- Sin STL ni `iostream`; templates solo `Array<T>` y `Pool<T>`.
- Build diario con `/Od /Zi`; no se agrega `/O2`, LTCG ni PGO por ahora.
- Si el TU crece y el build se vuelve molesto, se parte en dos TUs unity por capa (datos / UI), no se vuelve a compilación por archivo.

---

## 5. Alcance

### Se mantiene

- Importar imágenes (PNG, JPEG, BMP, GIF, TGA, PSD, HDR) con diálogo de archivo y arrastrando archivos a la ventana.
- Recortar cada imagen al importarla.
- Panel lateral "ESTRUCTURA".
- Dibujar piezas como polígonos de n vértices o como cajas.
- La guía rápida, con una nota visible que pida mantenerla al día.

### Se elimina (respecto de la versión 3)

- El concepto de **planta**: el botón "+ Planta", las ubicaciones, el modal "Ubicar en planta", el minimapa y el archivo `locate.*`. Los bloques técnicamente son plantas también.
- El nodo **croquis** en el árbol. Las imágenes pasan a ser contenido del bloque.

### Cambia

- **Clasificación:** Edificio / Cuerpo → Bloque. Dos niveles.
- **Imágenes por bloque:** un bloque tiene una o más imágenes, colocadas en un lienzo donde se arma un collage. Las piezas se dibujan sobre ese lienzo.
- **Herramienta de dibujo:** un solo botón desplegable con las opciones "Polígono" (por defecto) y "Caja".
- **Feedback del dibujo:** colores según el polígono en curso sea válido o no, cierre automático de la figura y vista previa de la caja.

### Fuera de alcance

Deshacer/rehacer, coloreado de piezas, detección de piezas repetidas, formato corb, reemplazo de imagen de un croquis (borrador archivado), escala o rotación de imágenes en el collage, ajuste a rejilla (*snap*) y exportación. No se agrega código para anticiparlos.

---

## 6. Conceptos

| Término | Significado |
|---|---|
| **Edificio / Cuerpo** | Nivel superior. Contiene bloques. |
| **Bloque** | Grupo de imágenes y piezas. Corresponde a una planta del edificio. |
| **Imagen** | Recorte de un croquis, colocado en el lienzo de un bloque. Un bloque tiene una o más. |
| **Lienzo del bloque** | Plano donde se componen las imágenes (el collage) y se dibujan las piezas. |
| **Pieza** | Polígono dibujado sobre el lienzo de un bloque, más sus 8 campos de texto. |
| **Asset** | Archivo de imagen importado. |
| **Dibujo en curso** | Figura que se está dibujando y todavía no es una pieza. |

---

## 7. Modelo de datos

### 7.1 base.h y foundation.h

`base.h` es la capa base. No incluye cabeceras del SO ni del CRT.

```cpp
typedef unsigned char      u8;
typedef unsigned int       u32;
typedef unsigned long long u64;
typedef int                i32;
typedef unsigned long long usize;
typedef float              f32;
typedef double             f64;
typedef int                b32;

struct Arena;                              // memoria que se libera toda de una vez

// Memoria
void* base_alloc(usize size);
void* base_realloc(void* p, usize old_size, usize new_size);
void  base_free(void* p, usize size);
void* base_mem_reserve(usize size);
b32   base_mem_commit(void* p, usize size);
void  base_mem_decommit(void* p, usize size);
void  base_mem_release(void* p, usize size);

// Arena (sobre reserve/commit de memoria del SO)
Arena arena_create(usize size);
void* arena_alloc(Arena* a, usize size);
void  arena_destroy(Arena* a);

// Memoria y texto
void  base_mem_copy(void* dst, const void* src, usize n);
void  base_mem_move(void* dst, const void* src, usize n);
void  base_mem_set(void* dst, u8 value, usize n);
b32   base_mem_equal(const void* a, const void* b, usize n);
usize base_cstr_len(const char* s);
b32   base_cstr_equal(const char* a, const char* b);
void  base_cstr_copy(char* dst, usize dst_size, const char* src); // trunca UTF-8 sin partir caracteres

// Archivos: rutas UTF-8
b32 base_file_read_all(Arena* a, const char* path, u8** out_data, i32* out_size);
b32 base_file_write_all(const char* path, const void* data, usize size);

// Diálogos de archivo de la plataforma; devuelven una ruta UTF-8
b32 platform_open_file_dialog(char* out_path, usize cap, const char* filtro);
b32 platform_save_file_dialog(char* out_path, usize cap, const char* filtro);

// Tiempo, debug y matemática
f64  base_time_seconds(void);
void base_break(void);
void base_assert_fail(const char* expr, const char* file, i32 line);
f32  base_sqrt(f32 x);
```

No se usa `printf`/`vsnprintf`/`sprintf` en código propio. Las funciones de ImGui que reciben formato (`ImGui::Text`) se usan solo dentro de llamadas a ImGui. Si hace falta concatenar texto propio, se agregan a la base funciones mínimas para eso. Las copias en buffers de texto usan `base_cstr_copy`.

`foundation.h` se construye sobre la base:

```cpp
struct Vec2 { f32 x, y; };
struct Rect { f32 x, y, w, h; };           // esquina superior izquierda + tamaño

struct Handle {                            // referencia generacional
    u32 index;                             // índice dentro del pool
    u32 gen;                               // generación; no coincide si el elemento se borró
};
const Handle HANDLE_NULO = { 0xFFFFFFFFu, 0u };
bool handle_eq(Handle a, Handle b);
bool handle_ok(Handle h);                  // distinto de HANDLE_NULO

template<typename T> struct Array {        // array dinámico
    T*  data;
    i32 count;
    i32 cap;
};
// array_init, array_push, array_insert, array_remove_unordered, array_free

template<typename T> struct Pool;
```

`Array<T>` crece con `base_realloc` y libera con `base_free`. El `Arena` se usa únicamente para el árbol del JSON y para datos temporales de importación; se destruye al terminar.

### 7.2 Pool generacional

```cpp
struct PoolSlot { u32 gen; u32 dense_index; bool vivo; };

template<typename T> struct Pool {
    Array<PoolSlot> slots;      // índice disperso: uno por handle emitido, vivo o muerto
    Array<T>        dense;      // elementos vivos
    Array<u32>      dense_a_slot;
};
```

- `pool_init(pool)` crea el pool vacío.
- `pool_add(pool, valor)` devuelve un `Handle`. Reutiliza un slot muerto si lo hay (sumando 1 a su generación).
- `pool_get(pool, handle)` devuelve `T*`, o `nullptr` si el handle es `HANDLE_NULO` o su generación no coincide.
- `pool_remove(pool, handle)` hace swap-remove en `dense` y marca el slot como muerto.
- Para recorrer los elementos vivos: `for (i32 i = 0; i < pool.dense.count; i++) pool.dense.data[i]`.

### 7.3 model.h

```cpp
struct Imagen   { Handle id; char nombre[64];  Handle asset;
                  Rect crop;                   // en píxeles de la imagen completa
                  Vec2 pos; };                 // esquina sup. izquierda, en píxeles del lienzo del bloque

struct Bloque   { Handle id; char nombre[64];
                  Array<Handle> imagenes;      // orden de dibujo: el último va encima
                  Array<Handle> piezas; };     // orden de dibujo

struct Edificio { Handle id; char nombre[64];
                  Array<Handle> bloques; };

struct Pieza    { Handle id;
                  Array<Vec2>  polygon;        // píxeles del lienzo del bloque. Máximo 64 vértices.
                  char referencia[64];
                  char eje[64];
                  char cara[64];
                  char nota[128];
                  char clave[32];
                  char area[32];
                  char numEstimacion[64];
                  char numGenerador[16]; };

struct Asset    { Handle id; char nombre[64];  // nombre del archivo
                  u8* bytes; i32 size;
                  char tipo[8];                // "png", "jpeg", "bmp", "gif", "tga", "psd", "hdr"
                  u32 w, h;                    // tamaño original en píxeles
                  u32 tex_w, tex_h;            // tamaño de la textura (menor si se redujo)
                  ID3D11ShaderResourceView* srv; };

struct App {
    Pool<Edificio> edificios;
    Pool<Bloque>   bloques;
    Pool<Imagen>   imagenes;
    Pool<Pieza>    piezas;
    Pool<Asset>    assets;
    char  proyecto_nombre[64];
    char  archivo_path[1024];                 // "" mientras no se haya guardado
    char  ultimo_numEstimacion[64];           // para la precarga
    char  ultimo_numGenerador[16];
    bool  dirty;
    f32   dirty_timer;
};

extern App g_app;
```

Los buffers de texto son bytes UTF-8 terminados en `\0`; los tamaños incluyen el `\0`.

Una pieza **no** guarda a qué imagen pertenece: sus coordenadas son del lienzo del bloque. Mover una imagen no mueve las piezas.

### 7.4 Funciones de model.cpp

```cpp
Edificio* edificio_nuevo(const char* nombre);   // crea además un bloque "Bloque 1"
Bloque*   bloque_nuevo(Handle edificio, const char* nombre);
Imagen*   imagen_nuevo(Handle bloque, const char* nombre, Handle asset, Rect crop, Vec2 pos);
Pieza*    pieza_nuevo(Handle bloque, const Array<Vec2>& polygon);
Asset*    asset_nuevo(const char* nombre, const u8* bytes, i32 size, const char* tipo, u32 w, u32 h);

void edificio_eliminar(Handle h);
void bloque_eliminar(Handle h);
void imagen_eliminar(Handle h);
void pieza_eliminar(Handle h);
void asset_eliminar_si_no_usado(Handle h);

bool bloque_caja(Handle bloque, Rect* out);     // rectángulo que envuelve todas las imágenes;
                                                // false si el bloque no tiene imágenes
Vec2 bloque_pos_libre(Handle bloque);           // dónde colocar una imagen nueva (ver 9.3)

bool pieza_completa(const Pieza& p);
bool estimacion_valida(const char* texto);
bool generador_valido(const char* texto);
void app_marcar_dirty();
```

Cada función `*_nuevo` agrega el handle nuevo al final del array correspondiente del padre y llama a `app_marcar_dirty()`.

### 7.5 Reglas de borrado

| Se elimina | También se elimina |
|---|---|
| Edificio | Sus bloques, con todas sus imágenes y piezas. |
| Bloque | Sus imágenes y sus piezas. |
| Imagen | Nada más. Las piezas quedan donde están. Su asset, si ninguna otra imagen lo usa. |
| Pieza | Nada más. |

- Borrar un edificio o un bloque pide confirmación (ver 9.9). Borrar una imagen o una pieza no.
- Toda baja también limpia la selección (ver 8.2) y llama a `app_marcar_dirty()`.

### 7.6 Validación de pieza

- `numEstimacion`: obligatorio. Válido si tiene al menos un carácter que no sea espacio.
- `numGenerador`: obligatorio. Válido si tiene al menos un carácter y todos son dígitos (`'0'`–`'9'`).
- `referencia`, `eje`, `cara`, `nota`, `clave` y `area`: opcionales, texto libre, sin validación.
- `pieza_completa` es verdadero solo si los dos campos obligatorios son válidos. No se guarda; se calcula.
- Cuando los dos campos obligatorios son válidos, se copian a `ultimo_numEstimacion` y `ultimo_numGenerador`.
- Una pieza nueva copia esos dos valores como valor inicial.

---

## 8. Coordenadas, selección y estado de la interfaz

### 8.1 Coordenadas

- **Imagen:** `crop` en píxeles de la imagen completa. `pos` en píxeles del lienzo del bloque.
- **Lienzo del bloque:** el origen (0,0) es fijo; x crece a la derecha y y hacia abajo. Una imagen se dibuja en el rectángulo (`pos.x`, `pos.y`, `crop.w`, `crop.h`), a escala 1. Las imágenes pueden quedar en coordenadas negativas; "Ajustar" (tecla `F`) las encuadra igual.
- **Polígono de pieza:** píxeles del lienzo del bloque.
- **Pantalla:** píxeles de la ventana de ImGui.

Conversión del lienzo:

```
pantalla = origen + p * zoom
p        = (pantalla - origen) / zoom
```

`zoom` se limita al rango `[0.05, 20]`.

### 8.2 Selección

```cpp
struct Sel { Handle edificio, bloque, imagen, pieza; };   // HANDLE_NULO si nada
```

- Hay una sola selección en toda la app.
- Al seleccionar un bloque queda seleccionado también su edificio.
- Al cambiar de bloque seleccionado, `imagen` y `pieza` pasan a `HANDLE_NULO`.
- Solo puede haber seleccionada una imagen o una pieza, no ambas: seleccionar una limpia la otra.
- Cuando se elimina un elemento, toda selección de ese elemento o de sus descendientes pasa a `HANDLE_NULO`.

### 8.3 Estado de la interfaz (app.h)

```cpp
enum Herramienta { HERR_SELECCIONAR, HERR_DIBUJAR, HERR_COLLAGE };
enum ModoDibujo  { DIBUJO_POLIGONO, DIBUJO_CAJA };
enum Arrastre    { ARRASTRE_NADA, ARRASTRE_PIEZA, ARRASTRE_VERTICE, ARRASTRE_ARISTA,
                   ARRASTRE_IMAGEN };

struct UiState {
    Sel         sel;
    Herramienta herramienta;      // empieza en HERR_SELECCIONAR
    ModoDibujo  modo_dibujo;      // empieza en DIBUJO_POLIGONO; se recuerda al cambiar de herramienta
    f32         zoom;             // cámara del lienzo
    Vec2        origen;           // en píxeles de pantalla, relativos al lienzo
    bool        bandeja_plegada;  // empieza en false
    Array<Vec2> dibujo;           // vértices del dibujo en curso
    bool        caja_iniciada;    // modo Caja: ya se fijó la primera esquina
    Vec2        caja_a;           // modo Caja: primera esquina
    Vec2        caja_b;           // modo Caja: esquina opuesta, según el cursor
    Arrastre    arrastre;         // empieza en ARRASTRE_NADA
    Handle      arrastre_pieza;   // pieza que se está arrastrando
    Handle      arrastre_imagen;  // imagen que se está arrastrando
    i32         arrastre_indice;  // índice del vértice, o de la arista (vértice i a i+1)
};
```

---

## 9. Funcionalidad

### 9.1 Distribución de la ventana

| Zona | Contenido |
|---|---|
| Barra superior | Nombre del proyecto; botones "Nuevo proyecto", "Abrir", "Guardar como" (hito 3); estado de guardado (hito 3). |
| Panel izquierdo (280 px) | Título "ESTRUCTURA", el árbol y, abajo, el botón "Guía rápida". |
| Centro, arriba | Barra de herramientas y lienzo del bloque. |
| Centro, abajo | Bandeja de piezas. |
| Panel derecho (340 px) | Inspector. |

Todos los paneles son ventanas de ImGui sin decoración, ancladas a los bordes de la ventana principal.

### 9.2 Estructura (árbol)

```
▼ Edificio A                    [+ Bloque] [Renombrar] [Eliminar]
    ▼ Posterior (12)            [+ Imagen] [Renombrar] [Eliminar]
    ▼ Frontal (8)               [+ Imagen] [Renombrar] [Eliminar]
+ Nuevo edificio
```

- Dos niveles: edificio y bloque. Las imágenes no aparecen en el árbol; se listan en el inspector del bloque.
- Cada fila muestra el nombre. Los bloques muestran además su número de piezas entre paréntesis.
- Hacer clic en el nombre selecciona el elemento (8.2).
- Los nodos se expanden y contraen con la flecha y empiezan expandidos.
- "Renombrar" abre el diálogo de nombre (9.9), con el nombre actual como valor inicial.
- "+ Bloque" abre el diálogo de nombre.
- "+ Imagen" abre un diálogo de archivo y después el modal de recorte (9.4).
- Al final del panel, el botón "+ Nuevo edificio" abre el diálogo de nombre.
- Sin edificios, el panel muestra "Sin edificios todavía." y el mismo botón.
- El drag and drop para reordenar se agrega en el hito 5 (ver 10).

### 9.3 Lienzo del bloque y collage

El lienzo del bloque es un plano sobre el que se colocan las imágenes del bloque. Todas se dibujan a escala 1, en el orden de `bloque.imagenes`: la última de la lista queda encima de las anteriores si se superponen.

**Colocación de una imagen nueva:**

- Si el bloque no tiene imágenes, va en (0, 0).
- Si ya tiene, va a la derecha del rectángulo que envuelve a todas (`bloque_caja`), con una separación de 40 px y alineada con su borde superior.
- Después el usuario la acomoda con la herramienta Collage.

**Encuadre:**

- Al seleccionar un bloque se ejecuta "Ajustar" sobre `bloque_caja`.
- Agregar o quitar una imagen vuelve a ejecutar "Ajustar".
- Si el bloque no tiene imágenes, el lienzo mantiene la última cámara.

**Textos del lienzo vacío:**

- Sin bloque seleccionado: "Creá un edificio, agregá un bloque y subí una imagen para empezar."
- Con un bloque seleccionado y sin imágenes: "Este bloque no tiene imágenes. Agregá una con \"+ Imagen\" o arrastrando un archivo a la ventana."

**Herramientas** (botones en la barra encima del lienzo; la activa queda resaltada):

| Herramienta | Control | Tecla | Uso |
|---|---|---|---|
| Seleccionar | Botón "Seleccionar" | `V` | Seleccionar y mover piezas; editar su forma (hito 4). |
| Dibujar | Botón desplegable "Polígono ▾" o "Caja ▾" | `P` o `B` | Dibujar una pieza con el modo elegido. |
| Collage | Botón "Collage" | `C` | Mover, seleccionar y quitar imágenes del bloque. |
| Ajustar | Botón "Ajustar" | `F` | Encajar todas las imágenes del bloque en el lienzo. |

**Botón desplegable de dibujo:**

- Tiene dos zonas. La zona izquierda muestra el modo actual, "Polígono" o "Caja"; la zona derecha es una flecha "▾".
- Clic en la zona izquierda: activa la herramienta Dibujar con el modo que muestra.
- Clic en la flecha: abre un menú con las dos opciones, "Polígono" y "Caja". La opción actual lleva una marca. Elegir una opción la convierte en el modo actual y activa la herramienta Dibujar.
- El modo actual se recuerda: al crear una pieza la herramienta vuelve a Seleccionar, pero el botón sigue mostrando el último modo usado.
- Al arrancar, la app muestra "Polígono ▾" con la herramienta Seleccionar activa.
- Las teclas `P` y `B` eligen el modo y activan la herramienta Dibujar sin abrir el menú.

**Navegación:**

- Rueda del ratón: zoom centrado en el cursor. Cada paso multiplica o divide el zoom por 1,15, manteniendo fijo el punto del lienzo que está bajo el cursor.
- Arrastrar con el botón central, o con el izquierdo sobre una zona vacía en las herramientas Seleccionar y Collage: desplazar.

**Herramienta Collage:**

- Clic sobre una imagen: la selecciona. Si varias se superponen bajo el cursor, gana la que se dibuja encima. Queda marcada con un contorno azul de 2 px.
- Arrastrar desde dentro de una imagen seleccionada o no: la mueve. El desplazamiento es el del cursor dividido por el zoom.
- Clic fuera de todas las imágenes: deselecciona.
- `Supr` quita la imagen seleccionada del bloque. Sus piezas, si las hay, no se tocan.
- Si el bloque tiene piezas y el usuario empieza a arrastrar una imagen por primera vez en la sesión, se abre una confirmación antes de moverla (texto en 9.9). Esa sesión solo se pregunta una vez por bloque.

**Dibujo de las piezas sobre el collage:**

- Pieza sin seleccionar: contorno amarillo de 1 px y relleno amarillo con alfa 0,15.
- Pieza seleccionada: contorno cian de 2 px y un círculo en cada vértice.
- Pieza incompleta: el contorno es rojo, esté o no seleccionada.
- Etiqueta sobre el centroide: `referencia`; si está vacía, `eje`; si también está vacía, nada.
- La pieza seleccionada se dibuja la última, encima de las demás.

### 9.4 Importar una imagen

Formatos: PNG, JPEG, BMP, GIF, TGA, PSD, HDR.

1. Diálogo de archivo de Windows con el filtro `Imágenes|*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tga;*.psd;*.hdr|Todos los archivos|*.*`.
2. Se abre el modal de recorte: la imagen completa ajustada a un área máxima de 900×600. Arrastrar dibuja un rectángulo. Botones: "Recortar" (habilitado si el rectángulo mide al menos 8 px de alto y de ancho), "Usar imagen completa" y "Cancelar".
3. Nombre por defecto: el del archivo sin extensión, con `-` y `_` reemplazados por espacios. Si el bloque ya tiene una imagen con ese nombre, se agrega " (2)", " (3)" y así sucesivamente.
4. Se guarda el archivo entero como asset, el rectángulo en `crop` y la posición que devuelve `bloque_pos_libre`. El lienzo muestra solo el recorte.
5. La imagen nueva queda seleccionada.

**Archivo arrastrado a la ventana:** se trata igual que "+ Imagen" del bloque seleccionado (o del bloque de la pieza seleccionada). Si no hay bloque ni pieza seleccionados, se muestra el aviso "Seleccioná un bloque para soltar una imagen." y se ignora el archivo.

### 9.5 Imágenes (images.cpp)

- La implementación de stb va en `code/third_party_stb.cpp` (`#define STB_IMAGE_IMPLEMENTATION` y `#define STBI_NO_STDIO`), fuera del unity.
- Decodificar con `stbi_load_from_memory(bytes, size, &w, &h, NULL, 4)` (4 canales). **No voltear** la imagen.
- Si `w` o `h` supera 8192, reducir la imagen a la mitad (filtro de caja) las veces que haga falta. `w`/`h` conservan el tamaño original; `tex_w`/`tex_h`, el reducido.
- Crear un `ID3D11Texture2D` con formato `DXGI_FORMAT_R8G8B8A8_UNORM` y su `ID3D11ShaderResourceView`. `ImTextureID` es el puntero al SRV, como en `deps/imgui-master/examples/example_win32_directx11/main.cpp`.
- Al dibujar, usar coordenadas de la imagen original y escalar las UV con `tex_w / w` y `tex_h / h`.
- `asset_eliminar_si_no_usado` libera el SRV y los bytes.

### 9.6 Herramienta Dibujar

**Prioridad al hacer clic en Seleccionar y Collage** (se evalúa en orden inverso al de dibujo; la primera coincidencia gana):

1. Vértice de una pieza: el cursor está a 6 px de pantalla o menos.
2. Arista de una pieza: el cursor está a 5 px de pantalla o menos.
3. Interior de una pieza: el cursor está dentro del polígono.
4. Imagen: el cursor está dentro de su rectángulo. Solo en Collage; en Seleccionar una imagen no captura el clic.

**Limites:** los vértices se limitan al rectángulo que envuelve las imágenes del bloque (`bloque_caja`). Si el bloque no tiene imágenes, la herramienta Dibujar no hace nada.

**Modo Polígono:**

- Cada clic agrega un vértice, hasta un máximo de 64.
- Mientras se dibuja, la figura se muestra siempre cerrada: la herramienta une el primer vértice con el último. El usuario no tiene que cerrarla.
- Colores del dibujo en curso (vértices y aristas, incluida la de cierre):

| Vértices colocados | Color | Significado |
|---|---|---|
| Menos de 3 | Rojo | Todavía no es un polígono válido. |
| 3 o más | Azul | Es un polígono válido. |

- El primer vértice lleva además un anillo exterior más grande, porque hacer clic sobre él cierra la figura.
- Desde el último vértice hasta el cursor se traza una línea del mismo color, más tenue, que muestra dónde iría la próxima arista.
- Se cierra con `Enter`, con doble clic o con un clic a 8 px o menos del primer vértice.
- Al cerrar con 3 o más vértices se crea la pieza, se selecciona y la herramienta vuelve a Seleccionar. Con menos de 3 vértices se descarta.
- `Esc` o clic derecho cancela el dibujo en curso.

**Modo Caja:**

- El primer clic fija la primera esquina.
- Desde ese momento, y mientras se mueve el ratón, el lienzo muestra una caja en azul claro: relleno azul claro semitransparente y contorno azul claro. La esquina opuesta es la posición del cursor sobre el lienzo.
- El segundo clic fija la esquina opuesta. Si el rectángulo mide menos de 2 px de alto o de ancho, se descarta.
- El polígono tiene 4 vértices en este orden: superior izquierda, superior derecha, inferior derecha, inferior izquierda.
- La pieza se selecciona y la herramienta vuelve a Seleccionar.
- `Esc` o clic derecho cancela la caja iniciada.

**Valores de color** (todos en `IM_COL32`):

| Elemento | Color |
|---|---|
| Dibujo en curso inválido (vértices y aristas) | Rojo `(255, 55, 55, 255)` |
| Dibujo en curso válido (vértices y aristas) | Azul `(60, 150, 255, 255)` |
| Línea del último vértice al cursor | El mismo color del dibujo, con alfa 140 |
| Caja en curso: contorno | Azul claro `(150, 205, 255, 255)`, 1,5 px |
| Caja en curso: relleno | Azul claro `(140, 200, 255, 60)` |
| Imagen seleccionada en Collage | Azul `(60, 150, 255, 255)`, 2 px |

### 9.7 Herramienta Seleccionar

- Clic en el interior de una pieza: la selecciona.
- Arrastrar desde el interior: mueve la pieza entera.
- Arrastrar un vértice: mueve ese vértice (hito 4).
- Arrastrar una arista: mueve sus dos vértices (hito 4). Si la arista es vertical (`|dx| < 0.001`), solo se mueve en x. Si es horizontal (`|dy| < 0.001`), solo en y. En cualquier otro caso se mueve libremente.
- Clic fuera de todas las piezas: deselecciona.
- En el hito 2, antes de existir la edición de forma, un clic sobre un vértice o una arista se trata como interior.

**Supr** elimina la pieza seleccionada.

### 9.8 Cambios de herramienta y de bloque

- Cambiar de herramienta, o cambiar de bloque seleccionado, cancela cualquier dibujo o caja en curso.
- Cambiar de herramienta no deselecciona la pieza, salvo al entrar en Collage, donde la selección de pieza pasa a `HANDLE_NULO`.

### 9.9 Bandeja de piezas

- Barra horizontal bajo el lienzo. Cabecera: "PIEZAS (N)" y un botón para plegar o desplegar ("▲" cuando está desplegada, "▼" cuando está plegada).
- Desplegada mide 160 px de alto. Plegada muestra solo la cabecera.
- Lista las piezas del bloque seleccionado. Tabla con las columnas #, Referencia, Eje, Cara, Vértices y Estado. Estado: "Registrada" o "Incompleta".
- Un clic en una fila selecciona la pieza y la centra en el lienzo. La fila seleccionada queda resaltada.
- Sin bloque seleccionado: "Seleccioná un bloque."
- Sin piezas: "Sin piezas. Dibujá una con la herramienta Polígono (P) o Caja (B)."

### 9.10 Inspector

Muestra un solo elemento, según esta prioridad: pieza, imagen, bloque, edificio.

| Selección | Contenido |
|---|---|
| Ninguna | "Seleccioná un elemento." |
| Edificio | Nombre editable; "N bloques"; botón "Eliminar edificio". |
| Bloque | Nombre editable; "N imágenes · M piezas (K incompletas)"; la lista de imágenes; botón "Eliminar bloque". |
| Imagen | Nombre editable; "WxH px"; botón "Quitar imagen". |

**Lista de imágenes del bloque:** una fila por imagen, con su nombre y los botones "Renombrar" y "Quitar". Un clic en el nombre selecciona la imagen y la centra en el lienzo. Sin imágenes: "Sin imágenes. Agregá una con \"+ Imagen\"."

- Cambiar un nombre actualiza el árbol y las listas de inmediato.
- Los botones de eliminar piden confirmación según 7.5; los textos están en 9.12.

**Inspector de pieza:**

- Título: la referencia, o "Sin referencia" si está vacía.
- Línea de estado: "Registrada" (verde) o "Incompleta" (rojo).
- Campos de texto, en este orden: Referencia, Eje, Cara, Nota, Clave, Área, Núm. de estimación `*`, Núm. de generador `*`.
- Los cambios se aplican al modelo directamente, sin botón Guardar, y marcan el proyecto como modificado.
- Debajo de un campo inválido: "Obligatorio" si está vacío; "Solo números" si el generador contiene un carácter que no es un dígito.
- Botón "Eliminar pieza".

### 9.11 Persistencia (hito 3)

El proyecto se guarda en **un único archivo `.json`**, con las imágenes en base64.

**Barra superior:**

- "Nuevo proyecto": pide confirmación y deja un proyecto vacío.
- "Abrir": diálogo de archivo. Si hay cambios sin guardar, pide confirmación antes de reemplazar el proyecto.
- "Guardar como": diálogo de archivo; fija `archivo_path` y guarda.
- Estado: "Guardado", "Guardando…" o "Sin archivo" si `archivo_path` está vacío.

**Autoguardado:** con `dirty` en verdadero, se guarda 2 segundos después del último cambio, solo si `archivo_path` no está vacío. `Ctrl+S` guarda de inmediato; si no hay archivo, abre "Guardar como".

**Formato:** descrito en el apéndice A. Si el archivo tiene `"version"` distinta de 2, no se carga y se muestra el aviso "Este archivo tiene un formato que esta versión no puede abrir."

**Formato legacy:** si el archivo tiene `"app": "piezas-mvp"`, se importa con el mapeo del apéndice B.

**Implementación:**

- Leer y escribir el archivo con `base_file_read_all` y `base_file_write_all`.
- Parser JSON propio (json.cpp): objeto, array, cadena (con los escapes `\n`, `\t`, `\"`, `\\` y `\uXXXX`), número, `true`, `false` y `null`. El árbol resultante vive en un `Arena`.
- Escritor JSON propio (json.cpp): funciones para abrir y cerrar objetos y arrays, y para escribir claves, cadenas escapadas, números y booleanos.
- Base64 propio (storage.cpp): codificar y decodificar.

### 9.12 Diálogos y avisos (dialogs.cpp)

- **Aviso:** texto abajo a la izquierda de la ventana durante 3 segundos.
- **Confirmación:** ventana modal con el texto, un botón "Cancelar" y un botón "Eliminar" o "Continuar" según el caso.
- **Diálogo de nombre:** ventana modal con un campo de texto y los botones "Cancelar" y "Aceptar". "Aceptar" solo se habilita con texto no vacío.
- **Diálogo de archivo:** `platform_open_file_dialog` y `platform_save_file_dialog`, implementados en `base_win32.cpp` con `GetOpenFileNameW` y `GetSaveFileNameW` de `comdlg32`. `dialogs.cpp` no llama APIs de Windows directamente.

Textos de confirmación:

| Acción | Texto |
|---|---|
| Eliminar edificio | "¿Eliminar <nombre> y todos sus bloques, imágenes y piezas?" |
| Eliminar bloque | "¿Eliminar <nombre> y sus N imágenes y N piezas?" |
| Mover una imagen en un bloque con piezas | "Este bloque ya tiene piezas. Si movés una imagen, las piezas no se mueven con ella. ¿Continuar?" |
| Nuevo proyecto / Abrir con cambios sin guardar | "Hay cambios sin guardar. ¿Reemplazar el proyecto actual?" |

### 9.13 Atajos

| Tecla | Acción | Cuándo |
|---|---|---|
| `V` | Herramienta Seleccionar | Cursor sobre el lienzo |
| `P` | Dibujar en modo Polígono | Cursor sobre el lienzo |
| `B` | Dibujar en modo Caja | Cursor sobre el lienzo |
| `C` | Herramienta Collage | Cursor sobre el lienzo |
| `F` | Ajustar | Cursor sobre el lienzo |
| `Enter` | Cerrar el polígono en curso | Dibujar en modo Polígono |
| `Esc` | Cancelar el dibujo en curso; si no hay dibujo, deseleccionar | Lienzo |
| `Supr` | Eliminar la pieza seleccionada | Pieza seleccionada |
| `Supr` | Quitar la imagen seleccionada | Imagen seleccionada en Collage |
| `Ctrl+S` | Guardar | Siempre |
| Rueda | Zoom | Cursor sobre el lienzo |
| Arrastrar con el botón central | Desplazar | Cursor sobre el lienzo |

Los atajos del lienzo se ignoran cuando `io.WantTextInput` es verdadero (el usuario está escribiendo en un campo) o cuando hay un popup abierto.

---

## 10. Hitos y criterios de aceptación

### Hito 0: base

- Crear `build.bat` como en la sección 4 (sin la línea de `third_party_stb.cpp`, que se agrega en el hito 1) y ejecutarlo. Corregir lo que haga falta.
- `code/base.h` y `code/base_win32.cpp`: lo mínimo que use `main.cpp` de la capa base.
- `code/contador_unity.cpp`: incluye `base_win32.cpp` y `main.cpp`.
- `code/main.cpp`: ventana Win32 de 1400×900 con el título "Contador de piezas", dispositivo y swap chain de DirectX 11 (tomar como modelo `deps/imgui-master/examples/example_win32_directx11/main.cpp`) e ImGui con los backends Win32 y DX11.
- Poner `io.IniFilename = nullptr` para que ImGui no escriba `imgui.ini`.
- Llamar a `DragAcceptFiles(hwnd, TRUE)`.
- Mostrar la ventana de demostración de ImGui para comprobar que todo dibuja. Se quita en el hito 1.

**Terminado cuando:**

- `build.bat` termina sin errores y genera `build\contador.exe`.
- El código propio se compila como un solo TU y las dependencias como unidades apartes.
- Ningún archivo propio incluye cabeceras del CRT. `dumpbin /symbols build\contador_unity.obj` no muestra referencias a funciones del CRT (`malloc`, `free`, `fopen`, `strcpy`, `strlen`, `printf`, etc.); si el compilador emite `memcpy`/`memset` por copias de estructuras, se permite y se anota.
- La app abre una ventana oscura con la ventana de demostración de ImGui.
- Al cerrar la ventana, el proceso termina.

### Hito 1: estructura, imágenes y collage

- `foundation.h`, `model.*`, `images.*`, `geometry.*`, `app.*`, `dialogs.*`, `crop.*`, `structure.*`, `inspector.*`, `view.*` y `canvas.*` (solo lienzo, navegación y herramienta Collage).
- Descargar `stb_image.h` (sección 3) y crear `code/third_party_stb.cpp`; agregarlo a `build.bat`.
- Panel ESTRUCTURA: árbol de dos niveles, altas, renombres y bajas con confirmación (9.2).
- Inspector para edificio, bloque e imagen (9.10). El inspector de pieza se agrega en el hito 2.
- Importación de imágenes: diálogo, modal de recorte, textura y archivos arrastrados (9.4, 9.5).
- Lienzo del bloque: collage, zoom, desplazamiento, "Ajustar" y herramienta Collage (9.3).
- Imágenes de prueba: los PNG de `apps/web-demo/appsy/example_assets/`.

**Terminado cuando:**

- Se pueden crear un edificio y un bloque desde la interfaz; cada uno se renombra y se elimina con confirmación.
- Un bloque acepta dos o más imágenes. Cada una pasa por el modal de recorte y aparece a la derecha de las anteriores.
- Con la herramienta Collage se puede arrastrar una imagen a cualquier posición, incluso superpuesta a otra, y la que se dibuja encima se selecciona con un clic.
- `Supr` quita la imagen seleccionada del bloque, sin pedir confirmación.
- El nombre por defecto de la imagen es el del archivo, y se desambigua con " (2)" si ya existe.
- La rueda hace zoom bajo el cursor, el botón central desplaza y `F` encuadra todas las imágenes.
- Arrastrar un archivo de imagen a la ventana lo agrega al bloque seleccionado. Sin bloque ni pieza seleccionados aparece el aviso.
- Renombrar una imagen desde el inspector actualiza la lista de inmediato.
- Eliminar el bloque seleccionado deja la selección vacía y elimina sus imágenes.
- Eliminar un edificio elimina sus bloques y sus imágenes.

### Hito 2: piezas

- `canvas.*` con la herramienta Dibujar y la herramienta Seleccionar; `tray.*`; inspector de pieza.
- Imágenes de prueba: los PNG de `apps/web-demo/appsy/example_assets/`.

**Terminado cuando:**

- El botón de dibujo muestra "Polígono ▾" al arrancar. La flecha abre un menú con "Polígono" y "Caja"; elegir una activa la herramienta Dibujar con ese modo.
- Con un y con dos vértices colocados, la figura se dibuja roja, con la unión entre el primer y el último vértice.
- Al colocar el tercer vértice, vértices y aristas pasan a azul, sin ninguna acción extra del usuario.
- Varios clics y `Enter` crean una pieza de 3 o más vértices; con menos de 3 vértices se descarta; `Esc` cancela; un clic sobre el primer vértice también cierra la figura.
- En modo Caja, después del primer clic se ve una caja azul claro que sigue al cursor; el segundo clic crea una pieza de 4 vértices con aristas horizontales y verticales.
- La pieza nueva queda seleccionada (contorno cian y círculos en los vértices) y la herramienta vuelve a Seleccionar; el botón de dibujo conserva el último modo.
- Los vértices no se pueden colocar fuera del rectángulo que envuelve las imágenes del bloque.
- Una pieza sin sus dos campos obligatorios se dibuja con contorno rojo y figura como "Incompleta".
- Con la herramienta Seleccionar, un clic selecciona la pieza y arrastrar desde su interior la mueve entera.
- `Supr` elimina la pieza seleccionada.
- El inspector permite editar los 8 campos y muestra "Obligatorio" o "Solo números" cuando corresponde.
- Una pieza nueva recibe los últimos valores válidos de estimación y generador.
- La bandeja lista las piezas del bloque con sus 6 columnas; un clic en una fila selecciona y centra la pieza; el botón pliega y despliega.
- En un bloque con piezas, arrastrar una imagen en Collage muestra la confirmación, y al continuar las piezas quedan en su lugar.
- `V`, `P`, `B`, `C` y `F` funcionan y no se disparan mientras se escribe en un campo de texto.

### Hito 3: persistencia e importación legacy

- `json.*` y `storage.*`; botones de la barra superior, autoguardado y `Ctrl+S` (9.11).

**Terminado cuando:**

- "Guardar como" genera un archivo `.json` con el formato del apéndice A.
- "Abrir" sobre ese archivo reconstruye el proyecto completo, incluida la posición de cada imagen en el collage.
- Guardar, cerrar la app, volver a abrir y cargar deja el proyecto igual.
- Con un archivo elegido, los cambios se autoguardan 2 segundos después de hacerse; `Ctrl+S` guarda al instante.
- "Nuevo proyecto" y "Abrir" piden confirmación cuando hay cambios sin guardar.
- Al importar `apps/web-demo/json_examples/piezas-2026-12-14.json` se obtiene lo que indica el apéndice C.

### Hito 4: edición de forma

**Terminado cuando:**

- Arrastrar un vértice de la pieza seleccionada mueve solo ese vértice.
- Arrastrar la arista vertical de una caja la mueve solo en x; la horizontal, solo en y; la arista inclinada de un polígono se mueve libremente.
- Un clic cerca de un vértice o de una arista no mueve la pieza entera.

### Hito 5: reordenar

- Drag and drop en el árbol con `ImGui::BeginDragDropSource` y `ImGui::BeginDragDropTarget`, sobre el nombre de cada fila.

**Reglas:**

- Solo se puede reordenar dentro del mismo padre: los edificios entre sí; los bloques dentro de su edificio.
- Soltar sobre otra fila del mismo tipo y del mismo padre la usa como referencia: el elemento arrastrado se inserta antes si el cursor está en la mitad superior de esa fila, y después si está en la mitad inferior.
- Soltar en cualquier otro lugar no hace nada.
- Implementación: quitar el handle del array del padre e insertarlo en el índice calculado.

**Terminado cuando:**

- Arrastrar el edificio C por encima del edificio A lo deja en primer lugar, sin perder sus bloques, imágenes ni piezas.
- Lo mismo funciona para bloques dentro de su edificio.
- Soltar un bloque sobre un edificio, o sobre un bloque de otro edificio, no cambia nada.

### Hito 6: cierre

- `help.*` con la guía rápida de la sección 11.
- `ui_icons.h` con la capa `UI_ICON_*` y la icon font de Material Icons fusionada en la fuente base (ver `docs/ui-icons.md`). Los botones usan `UI_ICON_*`, nunca `ICON_MD_*` directamente.
- Revisar que los botones, los atajos y el botón desplegable coincidan con la sección 9, y que todos los textos estén en español.
- Revisar que el código propio siga sin cabeceras ni llamadas al CRT/libc, que las dependencias sigan fuera del unity y que `build.bat` siga compilando un solo TU propio.
- Repasar todas las listas "Terminado cuando" de los hitos 0 a 5.

**Terminado cuando:**

- El botón "Guía rápida" abre el modal con el texto exacto de la sección 11.
- Todas las listas "Terminado cuando" de los hitos anteriores se cumplen.

---

## 11. Guía rápida (texto exacto)

Título del modal: "Guía rápida". Botón: "Entendido".

> **Nota:** esta guía se actualiza junto con la app: si cambiás el flujo, cambiá también este texto.

1. Creá un edificio / cuerpo con "+ Nuevo edificio".
2. Agregá un bloque con "+ Bloque".
3. Agregá imágenes al bloque con "+ Imagen", o arrastrando archivos a la ventana. Recortá cada una para dejar solo el área de dibujo. Un bloque puede tener varias imágenes.
4. Con la herramienta Collage (C) acomodá las imágenes hasta armar el bloque completo. Hacelo antes de dibujar: si después movés una imagen, las piezas no la siguen.
5. Dibujá las piezas con la herramienta de dibujo, en modo Polígono (P) o Caja (B). El dibujo se pone azul cuando ya es un polígono válido y se cierra solo. Con la herramienta Seleccionar (V) podés mover las piezas y ajustar sus vértices o aristas.
6. Completá los campos de cada pieza en el inspector. Núm. de estimación y Núm. de generador son obligatorios.
7. Guardá el proyecto una vez con "Guardar como"; después se autoguarda solo.

Atajos: `V` seleccionar · `P` polígono · `B` caja · `C` collage · `Enter` cerrar polígono · `Esc` cancelar o deseleccionar · `Supr` eliminar pieza o quitar imagen · `F` ajustar · rueda del ratón: zoom · `Ctrl+S` guardar.

En `help.cpp`, justo antes del texto de la guía, va este comentario:

```cpp
// MANTENIMIENTO: esta guía describe el flujo actual de la app.
// Si cambiás el flujo, la barra de herramientas o los atajos, actualizá este texto.
```

---

## Apéndice A: formato JSON del proyecto

```json
{
  "app": "contador-piezas",
  "version": 2,
  "project": {
    "nombre": "Proyecto",
    "lastMeta": { "numEstimacion": "1 rev3", "numGenerador": "1" },
    "edificios": [
      {
        "id": 1,
        "nombre": "Edificio A",
        "bloques": [
          {
            "id": 1,
            "nombre": "Posterior",
            "imagenes": [
              { "id": 1, "nombre": "Posterior", "assetId": 1,
                "crop": { "x": 0, "y": 0, "w": 1135, "h": 640 }, "x": 0, "y": 0 },
              { "id": 2, "nombre": "Posterior (2)", "assetId": 2,
                "crop": { "x": 40, "y": 12, "w": 300, "h": 210 }, "x": 1175, "y": 0 }
            ],
            "piezas": [
              {
                "id": 1,
                "polygon": [ { "x": 8.07, "y": 415.88 }, { "x": 89.15, "y": 416.51 } ],
                "referencia": "", "eje": "", "cara": "", "nota": "",
                "clave": "", "area": "", "numEstimacion": "1 rev3", "numGenerador": "1"
              }
            ]
          }
        ]
      }
    ]
  },
  "assets": [
    { "id": 1, "nombre": "croquis.png", "tipo": "png", "data": "<base64 del archivo, sin prefijo>" }
  ]
}
```

Reglas del formato:

- Los `id` son enteros mayores o iguales a 1, y cada tipo numera por separado.
- `crop` y `x`/`y` de una imagen están en píxeles: `crop` sobre la imagen completa, `x`/`y` sobre el lienzo del bloque.
- `polygon` está en píxeles del lienzo del bloque.
- El orden de los arrays es el orden en que se muestra en el árbol y en que se dibuja.
- `data` es el contenido del archivo de imagen codificado en base64, sin el prefijo `data:...;base64,`.
- `lastMeta` guarda los valores de precarga de estimación y generador.
- Los números se escriben con hasta 4 decimales.

## Apéndice B: mapeo del formato legacy

Archivo con `"app": "piezas-mvp"`. Se leen `project.edificios[]`, `project.lastMeta` y `assets[]`.

**Assets:** cada uno es `{ id, name, dataUrl, width, height }`. `dataUrl` tiene la forma `data:image/<tipo>;base64,<datos>`: el tipo se toma del prefijo (`jpeg`, `png`, …), los bytes son la decodificación del base64 y el nombre es `name`.

| Legacy (pieza) | Nuevo | Nota |
|---|---|---|
| `polygon` | `polygon` | Se suma la posición de su imagen a cada vértice, porque en legacy es relativa al recorte. |
| `referencia` | `referencia` | |
| `numEstimacion` | `numEstimacion` | |
| `numGenerador` | `numGenerador` | |
| `clave` | `clave` | |
| `area` | `area` | Texto. |
| (no existe) | `eje`, `cara`, `nota` | Se importan vacíos. |
| `placed`, `marker`, `status`, `source`, `thumb`, `areaAuto`, `bbox` | — | Se descartan. |

| Legacy (croquis) | Nuevo (imagen) | Nota |
|---|---|---|
| `nombre` | `nombre` | |
| `assetId` | `asset` | Se busca el asset por su id. |
| `crop` | `crop` | Si falta, la imagen completa. |
| (no existe) | `x`, `y` | Se calcula como una colocación nueva (9.3), en el orden en que aparecen los croquis. |

- Edificios y bloques: `nombre`, y sus listas `bloques[]` y `croquis[]` en el mismo orden.
- Cada croquis pasa a ser una imagen de su bloque, en el mismo orden.
- `plantaId` y `cue` se descartan. Los assets que solo usan plantas no se importan.
- `project.lastMeta` se copia a `ultimo_numEstimacion` y `ultimo_numGenerador`.
- Un campo de texto ausente se importa como vacío.

## Apéndice C: prueba del importador legacy

Al importar `apps/web-demo/json_examples/piezas-2026-12-14.json` se espera:

- 3 edificios, 16 bloques, 16 imágenes y 613 piezas (274 en el Edificio A, 315 en el Edificio B y 24 en el Edificio UMCE).
- Cada bloque tiene una imagen, colocada en (0, 0).
- No se importa ninguna planta esquemática.
- Las imágenes se ven derechas, sin voltear.
- Las piezas quedan dibujadas sobre las piezas del croquis.

---

## Apéndice D: qué cambió respecto de la versión 3

| Tema | Versión 3 | Versión 4 |
|---|---|---|
| Clasificación | Edificio → Bloque → Croquis, más Plantas bajo el edificio | Edificio / Cuerpo → Bloque |
| Imágenes | Una por croquis | Una o más por bloque, en un lienzo tipo collage |
| Piezas | Pertenecen al croquis; coordenadas relativas al recorte | Pertenecen al bloque; coordenadas del lienzo del bloque |
| Herramienta de dibujo | Botones "Pieza" y "Caja" | Un botón desplegable: "Polígono" (por defecto) y "Caja" |
| Dibujo en curso | Siempre cian; no se cerraba visualmente | Rojo con menos de 3 vértices, azul con 3 o más; siempre cerrado |
| Caja en curso | Rectángulo cian sin especificar | Caja azul claro que sigue al cursor |
| Ubicar en planta y minimapa | Incluidos (hito 5) | Eliminados |
| Formato del proyecto | `version` 1 | `version` 2 |
| Hitos | 0 a 7 | 0 a 6 |

## Decisiones pendientes

Cada punto incluye la propuesta recomendada; falta confirmar.

1. **Tono de azul.** El dibujo válido usa el azul `(60, 150, 255)`, pero la pieza seleccionada sigue en cian `(0, 220, 255)`: al cerrar un polígono el color salta. ¿Se unifica, usando el mismo azul para la pieza seleccionada?
   Propuesta: unificar en el azul `(60, 150, 255)`, para que azul signifique siempre "válida o seleccionada".
2. **Rojo con dos significados.** El dibujo inválido y la pieza incompleta comparten el rojo, y pueden verse a la vez en el lienzo.
   Propuesta: mantener los dos rojos, como pidió el usuario. Se distinguen porque el dibujo en curso tiene círculos en todos sus vértices.
3. **Modo Collage.** ¿Herramienta propia, tal como está especificado, o arrastrar imágenes directamente desde la herramienta Seleccionar?
   Propuesta: herramienta propia. Arrastrar desde Seleccionar choca con el desplazamiento del lienzo y con el arrastre de piezas.
4. **Mover imágenes con piezas presentes.** Hoy se pregunta una vez por bloque y después se permite mover. La alternativa es impedir el movimiento mientras el bloque tenga piezas.
   Propuesta: preguntar y permitir. El prototipo no tiene deshacer, así que bloquearlo dejaría al usuario sin salida.
5. **Escala de las imágenes.** Todas se colocan a escala 1. Si dos recortes del mismo bloque tienen resoluciones distintas, no van a coincidir en tamaño.
   Propuesta: no agregar escala en esta versión; queda en "Fuera de alcance" hasta ver si el contratista lo necesita.
6. **Relleno del polígono válido.** El dibujo en curso muestra solo vértices y aristas. ¿Se agrega un relleno azul tenue a partir del tercer vértice?
   Propuesta: no agregarlo. El cambio de color ya confirma que el polígono es válido.
7. **Archivos de la versión 3.** Los `.json` con `version` 1 no se abren.
   Propuesta: no migrarlos. Solo los generaron los intentos descartados.
