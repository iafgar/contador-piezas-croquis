# Plan: prototipo de escritorio "contador de piezas" (C++ + ImGui)

Fecha: 2026-12-16. Versión 2 (revisada para implementarla con modelos livianos).

Reemplaza a la demo web (`apps/web-demo`). La demo ya no sirve como referencia de diseño, solo para consultar el flujo.

Las features futuras viven en `features/` y **no** forman parte de este plan.

---

## 0. Reglas para quien implementa

1. Leer este documento entero antes de empezar.
2. Implementar **un hito por vez**, en orden. No avanzar al siguiente hasta cumplir su lista "Terminado cuando".
3. Al terminar cada hito, `build.bat` debe compilar sin errores y la prueba manual del hito debe funcionar.
4. No agregar funcionalidad que no esté en este documento. Si algo no está definido o es ambiguo, preguntar antes de asumir.
5. No modificar nada dentro de `deps/`.
6. Mantener el texto de la interfaz en español, con las palabras exactas de este documento (botones, avisos y guía rápida).

---

## 1. Herramientas (verificadas el 2026-12-16)

| Componente | Ruta / versión |
|---|---|
| Visual Studio Community 2026 | `C:\Program Files\Microsoft Visual Studio\18\Community` |
| Entorno MSVC | `...\VC\Auxiliary\Build\vcvars64.bat` (MSVC 14.52: `cl.exe`, `link.exe`) |
| Windows SDK | 10.0.26100 en `C:\Program Files (x86)\Windows Kits\10` |
| Dear ImGui | 1.93.2 WIP, ya en `apps/contador-desktop/deps/imgui-master` |

`cl` y `link` no están en el PATH: siempre hay que llamar a `vcvars64.bat` primero (lo hace `build.bat`).

Comprobado: MSVC compila y enlaza un programa con DirectX 11, y compila los seis archivos de ImGui que usa este plan sin errores ni advertencias.

No usar el `clang++` que aparece en el PATH: es una compilación para ARM64 y no corresponde a este proyecto.

---

## 2. Tecnología

- **Lenguaje:** C++17 estilo C, en MSVC. **Prohibido en el código propio:** STL, excepciones, RTTI, `new`/`delete` y `std::`. (ImGui se compila con `/EHsc` porque lo necesita; nuestro código no usa excepciones.)
- **Build:** un `build.bat` plano, sin CMake. Ventana Win32 + DirectX 11 + ImGui.
- **Imágenes:** `stb_image.h` (un solo archivo de cabecera).
- **Fuente:** la fuente por defecto de ImGui. Ya incluye los acentos del español; no cargar ninguna otra.
- **Codificación:** todos los `.cpp`/`.h` en UTF-8. El build usa `/utf-8` para que los textos con acentos se vean bien.

### Dependencia que hay que bajar

`stb_image.h` **no está en el repositorio**. En el hito 1, descargarlo de `https://raw.githubusercontent.com/nothings/stb/master/stb_image.h` y guardarlo en `apps/contador-desktop/deps/stb/stb_image.h`.

---

## 3. Estructura de archivos

Todo el código propio va en `apps/contador-desktop/`. `code/` está vacío.

```
apps/contador-desktop/
  build.bat                  (hito 0)
  deps/
    imgui-master/            no tocar
    stb/stb_image.h          se baja en el hito 1
  build/                     salida del build (la crea build.bat)
  code/
    main.cpp                 Win32 + DX11: crea la ventana y el dispositivo,
                              bucle principal, recibe archivos arrastrados
    app.h / app.cpp          estado de la interfaz y app_frame(),
                              que llama al dibujo de todos los paneles
    foundation.h             tipos básicos, Array<T>, Arena, Handle, Pool<T>
    model.h / model.cpp      App global: tablas, altas, bajas en cascada,
                              validación de pieza
    images.h / images.cpp    decodificar imagen, crear y liberar textura DX11
    geometry.h / geometry.cpp punto en polígono, distancia a segmento, centroide
    json.h / json.cpp        parser y escritor JSON
    storage.h / storage.cpp  guardar, cargar, importar formato legacy, base64
    view.h / view.cpp        cámara del lienzo: zoom, desplazamiento,
                              conversión imagen <-> pantalla
    canvas.h / canvas.cpp    lienzo del croquis: dibujo y herramientas
    structure.h / structure.cpp  panel "ESTRUCTURA"
    inspector.h / inspector.cpp  panel del inspector
    tray.h / tray.cpp        bandeja de piezas
    locate.h / locate.cpp    modal "Ubicar en planta" y minimapa
    crop.h / crop.cpp        modal de recorte al importar una imagen
    dialogs.h / dialogs.cpp  avisos, confirmaciones, diálogo de nombre,
                              diálogos de archivo de Windows
    help.h / help.cpp        guía rápida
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
cl /nologo /std:c++17 /EHsc /utf-8 /W3 /Zi /Od ^
  /Icode /Ideps\stb /Ideps\imgui-master ^
  /Fobuild\ /Fdbuild\ /Febuild\contador.exe ^
  code\*.cpp ^
  deps\imgui-master\imgui.cpp ^
  deps\imgui-master\imgui_draw.cpp ^
  deps\imgui-master\imgui_tables.cpp ^
  deps\imgui-master\imgui_widgets.cpp ^
  deps\imgui-master\backends\imgui_impl_win32.cpp ^
  deps\imgui-master\backends\imgui_impl_dx11.cpp ^
  /link user32.lib gdi32.lib comdlg32.lib shell32.lib ole32.lib d3d11.lib dxgi.lib d3dcompiler.lib
```

Resultado: `build\contador.exe`. Este script todavía no se ejecutó tal cual; el hito 0 consiste en ejecutarlo y corregir lo que haga falta.

---

## 4. Alcance

### Se mantiene

- Importar imágenes (PNG, JPEG, BMP, GIF, TGA, PSD, HDR) con diálogo de archivo y arrastrando archivos a la ventana.
- Recortar croquis y planta esquemática al importarlos.
- Panel lateral "ESTRUCTURA": Edificio/Cuerpo → Bloque → Croquis, con las Plantas esquemáticas bajo el edificio.
- Dibujar piezas como polígonos de n vértices.
- La guía rápida, con una nota visible que pida mantenerla al día.

### Se elimina (respecto de la demo)

- Thumbstacks, miniaturas y el estado "colocada / pendiente".
- Escala, calibración y área calculada.
- Detección de piezas.
- La vista "Repetidas".

### Mejoras

- Reordenar edificios, bloques, croquis y plantas con drag and drop en el árbol. Solo cambia el orden en que aparecen.
- Bandeja de piezas colapsable.
- Editar la forma de una pieza arrastrando sus vértices o sus aristas.
- Herramienta de caja: dos clics y queda como polígono de 4 vértices alineado a los ejes.

### Fuera de alcance

Deshacer/rehacer, coloreado de piezas, detección de piezas repetidas, formato corb y reemplazo de imagen del croquis. No se agrega código para anticiparlos.

### Decisiones adoptadas

- **Precarga:** una pieza nueva recibe los últimos valores válidos usados de `numEstimacion` y `numGenerador` (como hacía la demo).
- **Archivos arrastrados a la ventana:** siempre crean croquis. Las plantas solo se crean con el botón "+ Planta".
- **Orden de los hitos:** la persistencia y el importador legacy se implementan justo después de las piezas, para probar el resto con los datos reales.

---

## 5. Conceptos

| Término | Significado |
|---|---|
| **Edificio / Cuerpo** | Nivel superior. Contiene bloques y plantas. |
| **Bloque** | Grupo de croquis dentro de un edificio. |
| **Croquis** | Imagen de una vista o fachada, con su recorte, sus piezas y sus ubicaciones en planta. |
| **Planta** | Planta esquemática (imagen). Se asigna a croquis para marcar dónde está cada vista. |
| **Pieza** | Polígono dibujado sobre un croquis, más sus 8 campos de texto. |
| **Asset** | Archivo de imagen importado. |
| **Ubicación** | Rectángulo sobre la planta que indica dónde está la vista de un croquis. Un croquis puede tener varias. |

---

## 6. Modelo de datos

### 6.1 foundation.h

```cpp
typedef unsigned int  u32;
typedef int           i32;
typedef unsigned char u8;
typedef float         f32;

struct Vec2 { f32 x, y; };
struct Rect { f32 x, y, w, h; };           // esquina superior izquierda + tamaño

struct Handle {                            // referencia generacional
    u32 index;                             // índice dentro del pool
    u32 gen;                               // generación; no coincide si el elemento se borró
};
const Handle HANDLE_NULO = { 0xFFFFFFFFu, 0u };
bool handle_eq(Handle a, Handle b);        // compara index y gen
bool handle_ok(Handle h);                  // distinto de HANDLE_NULO

template<typename T> struct Array {        // array dinámico que crece con realloc
    T*  data;
    i32 count;
    i32 cap;
};
// array_init(a, cap_inicial)     crea el array vacío
// array_push(a, valor)           agrega al final
// array_insert(a, i, valor)      inserta en el índice i
// array_remove_unordered(a, i)   borra el índice i y mueve el último a su lugar
// array_free(a)                  libera la memoria

struct Arena;                              // memoria que se libera toda de una vez
// arena_create(tamaño), arena_alloc(arena, tamaño), arena_destroy(arena)

template<typename T> struct Pool;          // ver 6.2
```

`Array<T>` usa `malloc`/`realloc`/`free` del CRT directamente. El `Arena` se usa únicamente para el árbol del JSON al parsear y para datos temporales de importación; se destruye al terminar.

### 6.2 Pool generacional

```cpp
struct PoolSlot { u32 gen; u32 dense_index; bool vivo; };

template<typename T> struct Pool {
    Array<PoolSlot> slots;      // índice disperso: uno por handle emitido, vivo o muerto
    Array<T>        dense;      // elementos vivos
    Array<u32>      dense_a_slot;
};
```

- `pool_init(pool)` crea el pool vacío.
- `pool_add(pool, valor)` devuelve un `Handle`. Reutiliza un slot muerto si lo hay (sumando 1 a su generación); si no, crea un slot nuevo.
- `pool_get(pool, handle)` devuelve `T*`, o `nullptr` si el handle es `HANDLE_NULO` o su generación no coincide.
- `pool_remove(pool, handle)` hace swap-remove en `dense` y actualiza el `dense_index` del elemento que se movió. Después marca el slot como muerto y suma 1 a su generación.
- Para recorrer los elementos vivos: `for (i32 i = 0; i < pool.dense.count; i++) pool.dense.data[i]`.

### 6.3 model.h

```cpp
struct Planta   { Handle id; char nombre[64];  Handle asset; };

struct Croquis  { Handle id; char nombre[64];  Handle asset;
                  Rect crop;                   // en píxeles de la imagen completa
                  Handle planta;               // HANDLE_NULO si no tiene
                  Array<Rect>   ubicaciones;   // en píxeles de la planta
                  Array<Handle> piezas; };     // orden de dibujo

struct Bloque   { Handle id; char nombre[64];  Array<Handle> croquis; };

struct Edificio { Handle id; char nombre[64];
                  Array<Handle> bloques;
                  Array<Handle> plantas; };

struct Pieza    { Handle id;
                  Array<Vec2> polygon;        // píxeles, relativo al recorte. Máximo 64 vértices.
                  char referencia[64];
                  char eje[64];
                  char cara[64];
                  char nota[128];
                  char clave[32];
                  char area[32];
                  char numEstimacion[64];
                  char numGenerador[16]; };

struct Asset    { Handle id; char nombre[64];  // nombre del archivo
                  u8* bytes; i32 size;         // contenido del archivo
                  char tipo[8];                // "png", "jpeg", "bmp", "gif", "tga", "psd", "hdr"
                  u32 w, h;                    // tamaño original en píxeles
                  u32 tex_w, tex_h;            // tamaño de la textura (menor si se redujo)
                  ID3D11ShaderResourceView* srv; };

struct App {                                  // una única variable global: g_app
    Pool<Edificio> edificios;
    Pool<Bloque>   bloques;
    Pool<Croquis>  croquis;
    Pool<Planta>   plantas;
    Pool<Pieza>    piezas;
    Pool<Asset>    assets;
    char  proyecto_nombre[64];
    char  archivo_path[1024];                 // "" mientras no se haya guardado
    char  ultimo_numEstimacion[64];           // para la precarga
    char  ultimo_numGenerador[16];
    bool  dirty;                              // hay cambios sin guardar
    f32   dirty_timer;                        // segundos desde el último cambio
};

extern App g_app;
```

Los buffers de texto son bytes UTF-8 terminados en `\0`. Los tamaños incluyen el `\0`. Al copiar texto en un buffer, truncar en `tamaño - 1` bytes sin cortar un carácter UTF-8 por la mitad (retroceder mientras el byte siguiente empiece en `10`).

### 6.4 Funciones de model.cpp

```cpp
Edificio* edificio_nuevo(const char* nombre);   // crea además un bloque "Bloque 1"
Bloque*   bloque_nuevo(Handle edificio, const char* nombre);
Croquis*  croquis_nuevo(Handle bloque, const char* nombre, Handle asset, Rect crop);
Planta*   planta_nueva(Handle edificio, const char* nombre, Handle asset);
Pieza*    pieza_nueva(Handle croquis, const Array<Vec2>& polygon);
Asset*    asset_nuevo(const char* nombre, const u8* bytes, i32 size, const char* tipo,
                      u32 w, u32 h);            // también crea la textura

void edificio_eliminar(Handle h);
void bloque_eliminar(Handle h);
void croquis_eliminar(Handle h);
void planta_eliminar(Handle h);
void pieza_eliminar(Handle h);
void asset_eliminar_si_no_usado(Handle h);

bool pieza_completa(const Pieza& p);
bool estimacion_valida(const char* texto);
bool generador_valido(const char* texto);
void app_marcar_dirty();                        // dirty = true; dirty_timer = 0
```

Cada función `*_nuevo` agrega el handle nuevo al final del array correspondiente del padre y llama a `app_marcar_dirty()`.

### 6.5 Reglas de borrado

| Se elimina | También se elimina |
|---|---|
| Edificio | Sus bloques (con todo lo que contienen) y sus plantas. |
| Bloque | Sus croquis. |
| Croquis | Sus piezas. Su asset, si ningún otro croquis lo usa. |
| Planta | Nada más. Los croquis que la usaban quedan con `planta = HANDLE_NULO`. Su asset, si ninguna otra planta lo usa. |
| Pieza | Nada más. |

- Borrar un edificio, bloque, croquis o planta pide confirmación (ver 8.10). Borrar una pieza no.
- Toda baja también limpia la selección (ver 7.2) y llama a `app_marcar_dirty()`.

### 6.6 Validación de pieza

- `numEstimacion`: obligatorio. Válido si tiene al menos un carácter que no sea espacio.
- `numGenerador`: obligatorio. Válido si tiene al menos un carácter y todos son dígitos (`'0'`–`'9'`).
- `referencia`, `eje`, `cara`, `nota`, `clave` y `area`: opcionales, texto libre, sin validación.
- `pieza_completa` es verdadero solo si los dos campos obligatorios son válidos. No se guarda; se calcula.
- Cuando los dos campos obligatorios son válidos, se copian a `ultimo_numEstimacion` y `ultimo_numGenerador`.
- Una pieza nueva copia esos dos valores como valor inicial.

---

## 7. Coordenadas, selección y estado de la interfaz

### 7.1 Coordenadas

- **Imagen:** el origen (0,0) es la esquina superior izquierda; x crece a la derecha y y hacia abajo.
- **Polígono de pieza:** píxeles relativos a la esquina superior izquierda del recorte del croquis. Va de (0,0) a (`crop.w`, `crop.h`).
- **Recorte (`crop`) y ubicaciones:** píxeles de su imagen completa.
- **Pantalla:** píxeles de la ventana de ImGui.

Conversión del lienzo, donde `origen` es la posición en pantalla del punto (0,0) del recorte:

```
pantalla = origen + p * zoom
p        = (pantalla - origen) / zoom
```

`zoom` se limita al rango `[0.05, 20]`.

### 7.2 Selección

```cpp
struct Sel { Handle edificio, bloque, croquis, planta, pieza; };   // HANDLE_NULO si nada
```

- Hay una sola selección en toda la app.
- Al seleccionar un croquis quedan seleccionados también su bloque y su edificio. Al seleccionar un bloque queda seleccionado también su edificio.
- Al cambiar de croquis seleccionado, `pieza` pasa a `HANDLE_NULO`.
- Cuando se elimina un elemento, toda selección de ese elemento o de sus descendientes pasa a `HANDLE_NULO`.

### 7.3 Estado de la interfaz (app.h)

```cpp
enum Herramienta { HERR_SELECCIONAR, HERR_PIEZA, HERR_CAJA };
enum Arrastre    { ARRASTRE_NADA, ARRASTRE_PIEZA, ARRASTRE_VERTICE, ARRASTRE_ARISTA };

struct UiState {
    Sel         sel;
    Herramienta herramienta;      // empieza en HERR_SELECCIONAR
    f32         zoom;             // cámara del lienzo
    Vec2        origen;           // en píxeles de pantalla, relativos al lienzo
    bool        bandeja_plegada;  // empieza en false
    bool        minimapa_visible; // empieza en true
    Array<Vec2> dibujo;           // vértices del polígono en curso
    bool        caja_iniciada;    // herramienta Caja: ya se fijó la primera esquina
    Vec2        caja_a;           // herramienta Caja: primera esquina
    Vec2        caja_b;           // herramienta Caja: esquina actual del cursor
    Arrastre    arrastre;         // empieza en ARRASTRE_NADA
    Handle      arrastre_pieza;   // pieza que se está arrastrando
    i32         arrastre_indice;  // índice del vértice, o de la arista (vértice i a i+1)
};
```

---

## 8. Funcionalidad

### 8.1 Distribución de la ventana

| Zona | Contenido |
|---|---|
| Barra superior | Nombre del proyecto; botones "Nuevo proyecto", "Abrir", "Guardar como" (hito 3); estado de guardado (hito 3). |
| Panel izquierdo (280 px) | Título "ESTRUCTURA", el árbol y, abajo, el botón "Guía rápida". |
| Centro, arriba | Barra de herramientas y lienzo del croquis. El minimapa va abajo a la derecha del lienzo. |
| Centro, abajo | Bandeja de piezas. |
| Panel derecho (340 px) | Inspector. |

Todos los paneles son ventanas de ImGui sin decoración, ancladas a los bordes de la ventana principal.

### 8.2 Estructura (árbol)

```
▼ Edificio A                    [+ Bloque] [+ Planta] [Renombrar] [Eliminar]
    ▼ Posterior                 [+ Croquis] [Renombrar] [Eliminar]
        · Posterior (12)
    Plantas                     [+]
        ▤ Cuerpo A              [Renombrar] [Eliminar]
```

- Cada fila muestra el nombre. Los croquis muestran además su número de piezas entre paréntesis.
- Hacer clic en el nombre selecciona el elemento (7.2).
- Los nodos se expanden y contraen con la flecha y empiezan expandidos.
- "Renombrar" abre el diálogo de nombre (8.10), con el nombre actual como valor inicial.
- "+ Bloque" abre el diálogo de nombre.
- "+ Planta" y "+ Croquis" abren un diálogo de archivo y después el modal de recorte (8.3).
- Al final del panel, el botón "+ Nuevo edificio" abre el diálogo de nombre.
- Sin edificios, el panel muestra "Sin edificios todavía." y el mismo botón.
- El drag and drop para reordenar se agrega en el hito 6 (ver 9).

### 8.3 Importar una imagen

Formatos: PNG, JPEG, BMP, GIF, TGA, PSD, HDR.

1. Diálogo de archivo de Windows con el filtro `Imágenes|*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tga;*.psd;*.hdr|Todos los archivos|*.*`.
2. Se abre el modal de recorte: la imagen completa ajustada a un área máxima de 900×600. Arrastrar dibuja un rectángulo. Botones: "Recortar" (habilitado si el rectángulo mide al menos 8 px de alto y de ancho), "Usar imagen completa" y "Cancelar".
3. Nombre por defecto: el del archivo sin extensión, con `-` y `_` reemplazados por espacios.
4. **Croquis:** se guarda el archivo entero como asset y el rectángulo en `crop`. El lienzo muestra solo el recorte.
5. **Planta:** se crea el asset. La planta se guarda como imagen ya recortada (no tiene campo `crop`).
6. Si el edificio del croquis nuevo tiene exactamente una planta, el croquis se asigna a esa planta.

**Archivo arrastrado a la ventana:** se trata igual que "+ Croquis" del bloque seleccionado (o del bloque del croquis seleccionado). Si no hay bloque ni croquis seleccionado, se muestra el aviso "Seleccioná un bloque o croquis para soltar una imagen." y se ignora el archivo.

### 8.4 Imágenes (images.cpp)

- Decodificar con `stbi_load_from_memory(bytes, size, &w, &h, NULL, 4)` (4 canales). **No voltear** la imagen.
- Si `w` o `h` supera 8192, reducir la imagen a la mitad (filtro de caja) las veces que haga falta. `w`/`h` conservan el tamaño original; `tex_w`/`tex_h`, el reducido.
- Crear un `ID3D11Texture2D` con formato `DXGI_FORMAT_R8G8B8A8_UNORM` y su `ID3D11ShaderResourceView`. `ImTextureID` es el puntero al SRV, como en `deps/imgui-master/examples/example_win32_directx11/main.cpp`.
- Al dibujar, usar coordenadas de la imagen original y escalar las UV con `tex_w / w` y `tex_h / h`.
- `asset_eliminar_si_no_usado` libera el SRV y los bytes.

### 8.5 Lienzo del croquis

**Herramientas** (botones en la barra encima del lienzo; la activa queda resaltada):

| Herramienta | Tecla | Uso |
|---|---|---|
| Seleccionar | `V` | Seleccionar y mover piezas; editar su forma (hito 4). |
| Pieza | `P` | Dibujar un polígono. |
| Caja | `B` | Dibujar una caja alineada a los ejes con dos clics. |
| Ajustar | `F` | Encajar el recorte en el lienzo. |

**Navegación:**

- Rueda del ratón: zoom centrado en el cursor. Cada paso multiplica o divide el zoom por 1,15, manteniendo fijo el punto de la imagen que está bajo el cursor.
- Arrastrar con el botón central, o con el izquierdo sobre una zona sin piezas en la herramienta Seleccionar: desplazar.
- Al seleccionar un croquis se ejecuta "Ajustar".

**Dibujo:**

- La imagen se dibuja solo en el recorte.
- Pieza sin seleccionar: contorno amarillo de 1 px y relleno amarillo con alfa 0,15.
- Pieza seleccionada: contorno cian de 2 px y un círculo en cada vértice.
- Pieza incompleta: el contorno es rojo, esté o no seleccionada.
- Etiqueta sobre el centroide: `referencia`; si está vacía, `eje`; si también está vacía, nada.
- La pieza seleccionada se dibuja la última, encima de las demás.

**Prioridad al hacer clic** (se evalúa en las piezas en orden inverso al de dibujo; la primera que coincide gana):

1. Vértice: el cursor está a 6 px de pantalla o menos de un vértice.
2. Arista: el cursor está a 5 px de pantalla o menos de una arista.
3. Interior: el cursor está dentro del polígono.

Sin croquis seleccionado, el lienzo muestra centrado el texto "Creá un edificio, agregá un bloque y subí un croquis para empezar."

**Herramienta Seleccionar:**

- Clic en el interior de una pieza: la selecciona.
- Arrastrar desde el interior: mueve la pieza entera.
- Arrastrar un vértice: mueve ese vértice (hito 4).
- Arrastrar una arista: mueve sus dos vértices (hito 4). Si la arista es vertical (`|dx| < 0.001`), solo se mueve en x. Si es horizontal (`|dy| < 0.001`), solo en y. En cualquier otro caso se mueve libremente.
- Clic fuera de todas las piezas: deselecciona.
- En el hito 2, antes de existir la edición de forma, un clic sobre un vértice o una arista se trata como interior.

**Herramienta Pieza:**

- Cada clic agrega un vértice, limitado al recorte.
- Se dibuja el polígono en curso y un círculo en cada vértice.
- Se cierra con `Enter`, con doble clic o con un clic a 8 px o menos del primer vértice.
- Al cerrar con 3 o más vértices se crea la pieza, se selecciona y la herramienta vuelve a Seleccionar. Con menos de 3 vértices se descarta.
- `Esc` o clic derecho cancela el dibujo en curso.

**Herramienta Caja:**

- El primer clic fija una esquina; al mover el ratón se ve el rectángulo.
- El segundo clic fija la esquina opuesta. Si el rectángulo mide menos de 2 px de alto o de ancho, se descarta.
- El polígono tiene 4 vértices en este orden: superior izquierda, superior derecha, inferior derecha, inferior izquierda.
- La pieza se selecciona y la herramienta vuelve a Seleccionar.

**Supr** elimina la pieza seleccionada.

### 8.6 Bandeja de piezas

- Barra horizontal bajo el lienzo. Cabecera: "PIEZAS (N)" y un botón para plegar o desplegar ("▲" cuando está desplegada, "▼" cuando está plegada).
- Desplegada mide 160 px de alto. Plegada muestra solo la cabecera.
- Tabla con las columnas #, Referencia, Eje, Cara, Vértices y Estado. Estado: "Registrada" o "Incompleta".
- Un clic en una fila selecciona la pieza y la centra en el lienzo. La fila seleccionada queda resaltada.
- Sin piezas: "Sin piezas. Dibujá una con la herramienta Pieza (P) o Caja (B)."

### 8.7 Inspector

Muestra un solo elemento, según esta prioridad: pieza, croquis, planta, bloque, edificio.

| Selección | Contenido |
|---|---|
| Ninguna | "Seleccioná un elemento." |
| Edificio | Nombre editable; "N bloques · M plantas"; botón "Eliminar edificio". |
| Bloque | Nombre editable; "N croquis"; botón "Eliminar bloque". |
| Croquis | Nombre editable; lista desplegable "Planta" con las plantas del edificio y la opción "— ninguna —"; botón "Ubicar en planta" (hito 5); "N ubicaciones"; "Piezas: N (M incompletas)"; botón "Eliminar croquis". |
| Planta | Nombre editable; "WxH px"; "Usada por N croquis"; botón "Eliminar planta". |

- Cambiar un nombre actualiza el árbol de inmediato.
- Los botones de eliminar piden confirmación (8.10).

**Inspector de pieza:**

- Título: la referencia, o "Sin referencia" si está vacía.
- Línea de estado: "Registrada" (verde) o "Incompleta" (rojo).
- Campos de texto, en este orden: Referencia, Eje, Cara, Nota, Clave, Área, Núm. de estimación `*`, Núm. de generador `*`.
- Los cambios se aplican al modelo directamente, sin botón Guardar, y marcan el proyecto como modificado.
- Debajo de un campo inválido: "Obligatorio" si está vacío; "Solo números" si el generador contiene un carácter que no es un dígito.
- Botón "Eliminar pieza".

### 8.8 Ubicar en planta (hito 5)

**Acceso:** botón "Ubicar en planta" en el inspector del croquis. Está deshabilitado, con el texto "Asigná una planta primero", si el croquis no tiene planta.

**Modal** con título "Ubicación en la planta esquemática — <nombre del croquis>":

- Muestra la planta entera ajustada a un máximo de 900×600, sin zoom.
- Las ubicaciones del croquis actual se dibujan en rojo; la seleccionada, con el contorno más grueso.
- Las ubicaciones de otros croquis que usan la misma planta se dibujan en azul con alfa 0,5 y el nombre de su croquis.
- Arrastrar sobre una zona vacía crea una ubicación nueva. Si queda de menos de 4 px de alto o de ancho, se descarta.
- Un clic sobre una ubicación del croquis actual la selecciona.
- Arrastrar desde dentro de una ubicación la mueve.
- Arrastrar desde una esquina (a 8 px de pantalla o menos) cambia el tamaño desde esa esquina.
- `Supr` elimina la ubicación seleccionada.
- Botones: "Quitar todas" y "Cerrar". Los cambios se aplican de inmediato.

**Minimapa**, abajo a la derecha del lienzo, de 260×150 px:

- Muestra la planta y, en rojo, todas las ubicaciones del croquis actual, cada una con el nombre del croquis.
- Si el croquis no tiene planta: "Sin planta asignada".
- Tiene un botón para ocultarlo o mostrarlo.

### 8.9 Persistencia (hito 3)

El proyecto se guarda en **un único archivo `.json`**, con las imágenes en base64.

**Barra superior:**

- "Nuevo proyecto": pide confirmación y deja un proyecto vacío.
- "Abrir": diálogo de archivo. Si hay cambios sin guardar, pide confirmación antes de reemplazar el proyecto.
- "Guardar como": diálogo de archivo; fija `archivo_path` y guarda.
- Estado: "Guardado", "Guardando…" o "Sin archivo" si `archivo_path` está vacío.

**Autoguardado:** con `dirty` en verdadero, se guarda 2 segundos después del último cambio, solo si `archivo_path` no está vacío. `Ctrl+S` guarda de inmediato; si no hay archivo, abre "Guardar como".

**Formato nuevo:** descrito en el apéndice A.

**Formato legacy:** si el archivo tiene `"app": "piezas-mvp"`, se importa con el mapeo del apéndice B.

**Implementación:**

- Parser JSON propio (json.cpp): objeto, array, cadena (con los escapes `\n`, `\t`, `\"`, `\\` y `\uXXXX`), número, `true`, `false` y `null`. El árbol resultante vive en un `Arena`.
- Escritor JSON propio (json.cpp): funciones para abrir y cerrar objetos y arrays, y para escribir claves, cadenas escapadas, números y booleanos.
- Base64 propio (storage.cpp): codificar y decodificar.

### 8.10 Diálogos y avisos (dialogs.cpp)

- **Aviso:** texto abajo a la izquierda de la ventana durante 3 segundos.
- **Confirmación:** ventana modal con el texto, un botón "Cancelar" y un botón "Eliminar" o "Reemplazar" según el caso.
- **Diálogo de nombre:** ventana modal con un campo de texto y los botones "Cancelar" y "Aceptar". "Aceptar" solo se habilita con texto no vacío.
- **Diálogo de archivo:** `GetOpenFileNameW` y `GetSaveFileNameW` de `comdlg32`.

Textos de confirmación:

| Acción | Texto |
|---|---|
| Eliminar edificio | "¿Eliminar <nombre> y todos sus bloques, croquis, piezas y plantas?" |
| Eliminar bloque | "¿Eliminar <nombre> y todos sus croquis y piezas?" |
| Eliminar croquis | "¿Eliminar <nombre> y sus N piezas?" |
| Eliminar planta | "¿Eliminar <nombre>? Los croquis que la usan quedarán sin planta." |
| Nuevo proyecto / Abrir con cambios sin guardar | "Hay cambios sin guardar. ¿Reemplazar el proyecto actual?" |

### 8.11 Atajos

| Tecla | Acción | Cuándo |
|---|---|---|
| `V` | Herramienta Seleccionar | Cursor sobre el lienzo |
| `P` | Herramienta Pieza | Cursor sobre el lienzo |
| `B` | Herramienta Caja | Cursor sobre el lienzo |
| `F` | Ajustar | Cursor sobre el lienzo |
| `Enter` | Cerrar el polígono en curso | Herramienta Pieza |
| `Esc` | Cancelar el dibujo en curso; si no hay dibujo, deseleccionar la pieza | Lienzo |
| `Supr` | Eliminar la pieza seleccionada | Pieza seleccionada |
| `Supr` | Eliminar la ubicación seleccionada | Modal "Ubicar" abierto |
| `Ctrl+S` | Guardar | Siempre |
| Rueda | Zoom | Cursor sobre el lienzo |
| Arrastrar con el botón central | Desplazar | Cursor sobre el lienzo |

Los atajos del lienzo se ignoran cuando `io.WantTextInput` es verdadero (el usuario está escribiendo en un campo).

---

## 9. Hitos y criterios de aceptación

Los hitos 4, 5 y 6 son independientes entre sí; se pueden hacer en cualquier orden después del 3.

### Hito 0: base

- Crear `build.bat` como en la sección 3 y ejecutarlo. Corregir lo que haga falta.
- `code/main.cpp`: ventana Win32 de 1400×900 con el título "Contador de piezas", dispositivo y swap chain de DirectX 11 (tomar como modelo `deps/imgui-master/examples/example_win32_directx11/main.cpp`) e ImGui con los backends Win32 y DX11.
- Poner `io.IniFilename = nullptr` para que ImGui no escriba `imgui.ini`.
- Llamar a `DragAcceptFiles(hwnd, TRUE)`.
- Mostrar la ventana de demostración de ImGui ("Dear ImGui Demo") para comprobar que todo dibuja. Se quita en el hito 1.

**Terminado cuando:**

- `build.bat` termina sin errores y genera `build\contador.exe`.
- La app abre una ventana oscura con la ventana de demostración de ImGui.
- Al cerrar la ventana, el proceso termina.

### Hito 1: estructura e imágenes

- `foundation.h`, `model.*`, `images.*`, `geometry.*`, `app.*`, `dialogs.*`, `crop.*`, `structure.*`, `inspector.*` y `view.*`.
- Descargar `stb_image.h` (sección 2).
- Panel ESTRUCTURA: árbol, altas, renombres y bajas con confirmación (8.2).
- Inspector para edificio, bloque, croquis y planta (8.7). El botón "Ubicar en planta" se agrega en el hito 5.
- Importación de imágenes: diálogo, modal de recorte, textura y archivos arrastrados (8.3, 8.4).
- Lienzo: muestra el recorte del croquis seleccionado, con zoom, desplazamiento y "Ajustar" (8.5). En este hito el lienzo no tiene piezas.
- Imágenes de prueba: los PNG de `apps/web-demo/appsy/example_assets/`.

**Terminado cuando:**

- Se pueden crear un edificio, un bloque, una planta y un croquis desde la interfaz; cada uno se renombra y se elimina con confirmación.
- El croquis muestra su recorte. La rueda hace zoom bajo el cursor, el botón central desplaza y `F` ajusta.
- El croquis nuevo toma el nombre del archivo.
- Se puede asignar y cambiar la planta de un croquis. Si el edificio tiene una sola planta, el croquis nuevo la recibe automáticamente.
- Arrastrar un archivo de imagen a la ventana crea un croquis en el bloque seleccionado. Sin bloque ni croquis seleccionado aparece el aviso.
- Renombrar cualquier elemento actualiza el árbol de inmediato.
- Eliminar el croquis seleccionado deja la selección vacía y se pueden crear otros.
- Eliminar una planta que usaba un croquis deja ese croquis sin planta.
- Eliminar un edificio elimina sus bloques, croquis y plantas.

### Hito 2: piezas

- `canvas.*` con las tres herramientas, la bandeja (`tray.*`) y el inspector de pieza.
- Archivos de prueba: los PNG de `apps/web-demo/appsy/example_assets/`.

**Terminado cuando:**

- Con la herramienta Pieza, varios clics y `Enter` crean una pieza de 3 o más vértices; con menos de 3 vértices se descarta; `Esc` cancela.
- Con la herramienta Caja, dos clics crean una pieza de 4 vértices con aristas horizontales y verticales.
- La pieza nueva queda seleccionada (contorno cian y círculos en los vértices) y la herramienta vuelve a Seleccionar.
- Una pieza sin sus dos campos obligatorios se dibuja con contorno rojo y figura como "Incompleta".
- Con la herramienta Seleccionar, un clic selecciona la pieza y arrastrar desde su interior la mueve entera.
- `Supr` elimina la pieza seleccionada.
- El inspector permite editar los 8 campos y muestra "Obligatorio" o "Solo números" cuando corresponde.
- Una pieza nueva recibe los últimos valores válidos de estimación y generador.
- La bandeja lista las piezas del croquis con sus 6 columnas; un clic en una fila selecciona y centra la pieza; el botón pliega y despliega.
- `V`, `P`, `B` y `F` funcionan y no se disparan mientras se escribe en un campo de texto.

### Hito 3: persistencia e importación legacy

- `json.*` y `storage.*`; botones de la barra superior, autoguardado y `Ctrl+S` (8.9).

**Terminado cuando:**

- "Guardar como" genera un archivo `.json` con el formato del apéndice A.
- "Abrir" sobre ese archivo reconstruye el proyecto completo: edificios, plantas, croquis, imágenes y piezas.
- Guardar, cerrar la app, volver a abrir y cargar deja el proyecto igual.
- Con un archivo elegido, los cambios se autoguardan 2 segundos después de hacerse; `Ctrl+S` guarda al instante.
- "Nuevo proyecto" y "Abrir" piden confirmación cuando hay cambios sin guardar.
- Al importar `apps/web-demo/json_examples/piezas-2026-12-14.json` se obtiene lo que indica el apéndice C.

### Hito 4: edición de forma

**Terminado cuando:**

- Arrastrar un vértice de la pieza seleccionada mueve solo ese vértice.
- Arrastrar la arista vertical de una caja la mueve solo en x; la horizontal, solo en y; la arista inclinada de un polígono se mueve libremente.
- Un clic cerca de un vértice o de una arista no mueve la pieza entera.

### Hito 5: ubicar

- `locate.*`: modal "Ubicar en planta" y minimapa (8.8).

**Terminado cuando:**

- El botón "Ubicar en planta" está deshabilitado cuando el croquis no tiene planta.
- En el modal se pueden crear varias ubicaciones, moverlas, cambiar su tamaño y borrarlas; "Quitar todas" las elimina.
- Las ubicaciones de otros croquis con la misma planta se ven azules, atenuadas y con el nombre de su croquis.
- El minimapa muestra en rojo todas las ubicaciones del croquis actual y se puede ocultar.

### Hito 6: reordenar

- Drag and drop en el árbol con `ImGui::BeginDragDropSource` y `ImGui::BeginDragDropTarget`, sobre el nombre de cada fila.

**Reglas:**

- Solo se puede reordenar dentro del mismo padre: los edificios entre sí; las plantas y los bloques dentro de su edificio; los croquis dentro de su bloque.
- Soltar sobre otra fila del mismo tipo y del mismo padre la usa como referencia: el elemento arrastrado se inserta antes si el cursor está en la mitad superior de esa fila, y después si está en la mitad inferior.
- Soltar en cualquier otro lugar no hace nada.
- Implementación: quitar el handle del array del padre e insertarlo en el índice calculado.

**Terminado cuando:**

- Arrastrar el edificio C por encima del edificio A lo deja en primer lugar, sin perder sus bloques, croquis ni piezas.
- Lo mismo funciona para bloques, croquis y plantas dentro de su padre.
- Soltar un bloque sobre un edificio, o sobre un bloque de otro edificio, no cambia nada.

### Hito 7: cierre

- `help.*` con la guía rápida de la sección 10.
- Revisar que los botones, los atajos y el minimapa coincidan con la sección 8, y que todos los textos estén en español.
- Repasar todas las listas "Terminado cuando" de los hitos 0 a 6.

**Terminado cuando:**

- El botón "Guía rápida" abre el modal con el texto exacto de la sección 10.
- Todas las listas "Terminado cuando" de los hitos anteriores se cumplen.

---

## 10. Guía rápida (texto exacto)

Título del modal: "Guía rápida". Botón: "Entendido".

> **Nota:** esta guía se actualiza junto con la app: si cambiás el flujo, cambiá también este texto.

1. Creá un edificio / cuerpo con "+ Nuevo edificio".
2. Agregá una planta esquemática con "+ Planta": elegí la imagen y recortala para dejar solo la planta.
3. Agregá un croquis con "+ Croquis" sobre un bloque: elegí la imagen y recortá el área de dibujo, sin título ni leyenda.
4. Seleccioná el croquis, asignale la planta en el inspector y pulsá "Ubicar en planta" para marcar dónde está la vista. Podés marcar varias ubicaciones.
5. Dibujá las piezas con la herramienta Pieza (P) o Caja (B). Con la herramienta Seleccionar (V) podés moverlas y ajustar sus vértices o aristas.
6. Completá los campos de cada pieza en el inspector. Núm. de estimación y Núm. de generador son obligatorios.
7. Guardá el proyecto una vez con "Guardar como"; después se autoguarda solo.

Atajos: `V` seleccionar · `P` polígono · `B` caja · `Enter` cerrar polígono · `Esc` cancelar o deseleccionar · `Supr` eliminar pieza o ubicación · `F` ajustar · rueda del ratón: zoom · `Ctrl+S` guardar.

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
  "version": 1,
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
            "croquis": [
              {
                "id": 1,
                "nombre": "Posterior",
                "assetId": 1,
                "crop": { "x": 0, "y": 0, "w": 1135, "h": 640 },
                "plantaId": 1,
                "ubicaciones": [ { "x": 46, "y": 38, "w": 332, "h": 24 } ],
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
        ],
        "plantas": [ { "id": 1, "nombre": "Cuerpo A", "assetId": 2 } ]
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
- `plantaId` igual a `0` significa que el croquis no tiene planta.
- El orden de los arrays es el orden en que se muestra en el árbol.
- `data` es el contenido del archivo de imagen codificado en base64, sin el prefijo `data:...;base64,`.
- `lastMeta` guarda los valores de precarga de estimación y generador.
- Los números se escriben con hasta 4 decimales.

## Apéndice B: mapeo del formato legacy

Archivo con `"app": "piezas-mvp"`. Se leen `project.edificios[]`, `project.lastMeta` y `assets[]`.

**Assets:** cada uno es `{ id, name, dataUrl, width, height }`. `dataUrl` tiene la forma `data:image/<tipo>;base64,<datos>`: el tipo se toma del prefijo (`jpeg`, `png`, …), los bytes son la decodificación del base64 y el nombre es `name`.

| Legacy (pieza) | Nuevo | Nota |
|---|---|---|
| `polygon` | `polygon` | Ya está en píxeles relativos al recorte; se copia tal cual. |
| `referencia` | `referencia` | |
| `numEstimacion` | `numEstimacion` | |
| `numGenerador` | `numGenerador` | |
| `clave` | `clave` | |
| `area` | `area` | Texto. |
| (no existe) | `eje`, `cara`, `nota` | Se importan vacíos. |
| `placed`, `marker`, `status`, `source`, `thumb`, `areaAuto`, `bbox` | — | Se descartan. |

| Legacy (croquis) | Nuevo | Nota |
|---|---|---|
| `nombre` | `nombre` | |
| `assetId` | `asset` | Se busca el asset por su id (búsqueda lineal por cadena). |
| `crop` | `crop` | Si falta, la imagen completa. |
| `plantaId` | `planta` | `HANDLE_NULO` si no se encuentra. |
| `cue` | `ubicaciones[0]` | Solo si no es nulo. |

- Edificios y bloques: `nombre`, y sus listas `bloques[]` y `croquis[]` en el mismo orden.
- Plantas: `nombre` y el asset por `assetId`. Su campo `crop` se ignora, porque el asset ya está recortado.
- `project.lastMeta` se copia a `ultimo_numEstimacion` y `ultimo_numGenerador`.
- Un campo de texto ausente se importa como vacío.

## Apéndice C: prueba del importador legacy

Al importar `apps/web-demo/json_examples/piezas-2026-12-14.json` se espera:

- 3 edificios, 16 bloques, 16 croquis y 613 piezas (274 en el Edificio A, 315 en el Edificio B y 24 en el Edificio UMCE).
- 3 plantas, una por edificio.
- Cada croquis que tiene `cue` queda con una ubicación en su planta.
- Las imágenes de croquis y de planta se ven derechas, sin voltear.
- Las piezas quedan dibujadas sobre las piezas del croquis.
- Las 613 piezas figuran como "Registrada" o "Incompleta" según sus campos obligatorios.
- Las piezas con `clave` no vacía son 3.

Después, importar los otros tres archivos de `apps/web-demo/json_examples/` sin errores y comprobar que la cantidad de edificios, bloques, croquis y piezas coincide con la del archivo.
