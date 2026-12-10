# Sistema de Ventanas y Contexto OpenGL en Sioyek

**Fecha:** 4 de Septiembre de 2026  
**Proyecto:** Desacople de Qt6 en Sioyek (`sioyek-sin-qt`)  
**Archivos Auditados:**
- `pdf_viewer/main_widget.h` (Líneas 145–205, 580–600, 915–975)
- `pdf_viewer/main_widget.cpp` (Líneas 892–980, 1315–1350, 1735–1775, 4038–4075)
- `pdf_viewer/pdf_view_opengl_widget.h` (Líneas 1–150, 240–367)
- `pdf_viewer/pdf_view_opengl_widget.cpp` (Líneas 260–340, 740–795, 1315–1420, 2165–2180, 2545–2565)
- `pdf_viewer/shaders/*` (20 archivos GLSL de vertex y fragment shaders)

---

## 1. Diagnóstico del Subsistema de Ventana y OpenGL

El núcleo visual de Sioyek es una aplicación de aceleración por hardware que dibuja páginas de documentos renderizadas por MuPDF en texturas OpenGL 2D, sobre las cuales se superponen rectángulos de resaltado (*highlights*), reglas de lectura (*rulers*), marcas visuales y etiquetas de salto por teclado.

Actualmente, este subsistema está construido sobre dos clases de Qt:
1. **`MainWidget`** (que hereda de `QMainWindow` en escritorio): Es la ventana de primer nivel del sistema operativo. Gestiona el ciclo de vida de la ventana, coordenadas globales, pantalla completa y la jerarquía de widgets superpuestos.
2. **`PdfViewOpenGLWidget`** (que hereda de `QOpenGLWidget` y `protected QOpenGLExtraFunctions`): Proporciona la superficie de dibujo OpenGL 3.3 Core Profile y la integración de la tubería gráfica.

> **Descubrimiento Crítico de la Auditoría:**  
> **El 90% de `PdfViewOpenGLWidget` ya utiliza OpenGL 3.3 estándar puro:** llamadas directas a `glCreateShader`, `glCompileShader`, `glCreateProgram`, `glBindVertexArray`, `glBindBuffer`, `glTexImage2D`, `glDrawElements`, etc.  
> La dependencia de Qt en el renderizado se reduce a solo **dos elementos**:
> 1. El envoltorio de ventana y contexto (`QOpenGLWidget`).
> 2. El uso de **`QPainter`** para dibujar texto sobre el canvas OpenGL (descripciones de marcadores, etiquetas de salto por teclado y mensaje de bienvenida/vacío).

---

## 2. Auditoría Estructural: `MainWidget` (`QMainWindow`)

### 2.1. Definición y Jerarquía de Objetos
En `main_widget.h`:
```cpp
#ifdef SIOYEK_ANDROID
class MainWidget : public QQuickWidget {
#else
class MainWidget : public QMainWindow {
#endif
    Q_OBJECT
public:
    fz_context* mupdf_context = nullptr;
    DatabaseManager* db_manager = nullptr;
    DocumentManager* document_manager = nullptr;
    CommandManager* command_manager = nullptr;
    ConfigManager* config_manager = nullptr;
    PdfRenderer* pdf_renderer = nullptr;
    InputHandler* input_handler = nullptr;
    CachedChecksummer* checksummer = nullptr;
    
    QWidget* central_widget = nullptr;
    PdfViewOpenGLWidget* opengl_widget = nullptr;
    PdfViewOpenGLWidget* helper_opengl_widget_ = nullptr;
    QWidget* status_label = nullptr;               // Barra de estado
    std::vector<QWidget*> current_widget_stack;    // Pila de menús modales
    // ...
```

### 2.2. Inicialización en el Constructor (`main_widget.cpp:896-975`)
```cpp
MainWidget::MainWidget(...) : QMainWindow(parent) {
    setMouseTracking(true);
    setAcceptDrops(true);
    setAttribute(Qt::WA_DeleteOnClose);

    central_widget = new QWidget(this);
    central_widget->setMouseTracking(true);

    main_document_view = new DocumentView(db_manager, document_manager, checksummer);
    opengl_widget = new PdfViewOpenGLWidget(main_document_view, pdf_renderer, config_manager, false, this);

    // Barra de estado
    status_label = new QWidget(this);
    status_label_left = new QLabel();
    status_label_right = new QLabel();
    // Layout horizontal...
    opengl_widget->stackUnder(status_label);
}
```

### 2.3. Jerarquía Visual y Z-Order
Sioyek no utiliza un gestor de layouts complejo para su ventana principal; el layout es absoluto y manejado manualmente en `resizeEvent` (`main_widget.cpp:480-530`):
1. **Fondo / Lienzo:** `opengl_widget` ocupa todo el ancho y el alto de la ventana (`resize(width, height)`).
2. **Barra de estado:** `status_label` se ubica en la parte inferior: `move(0, height - status_bar_height)` y `resize(width, status_bar_height)`.
3. **Pila de widgets modales:** `current_widget_stack.back()` (cuando está activo) flota centrado o alineado arriba ocupando un porcentaje del ancho de ventana (`MENU_SCREEN_WIDTH_RATIO`).
4. **Z-Stacking:** Se garantiza mediante llamadas explícitas a `opengl_widget->stackUnder(status_label)` y `menu_bar->stackUnder(new_widget)`.

---

## 3. Auditoría Estructural: `PdfViewOpenGLWidget` (`QOpenGLWidget`)

### 3.1. Declaración y Contexto
En `pdf_view_opengl_widget.h`:
```cpp
class PdfViewOpenGLWidget : public QOpenGLWidget, protected QOpenGLExtraFunctions {
public:
    enum ColorPalette { Normal, Dark, Custom, None };
    // ...
private:
    static OpenGLSharedResources shared_gl_objects;
    bool is_opengl_initialized = false;
    GLuint vertex_array_object;
    DocumentView* document_view = nullptr;
    PdfRenderer* pdf_renderer = nullptr;
    // ...
};
```

En el constructor (`pdf_view_opengl_widget.cpp:758-778`), se solicita un contexto OpenGL 3.3 Core con 4 muestras de antialiasing (MSAA):
```cpp
QSurfaceFormat format;
format.setVersion(3, 3);
format.setSamples(4);
format.setProfile(QSurfaceFormat::CoreProfile);
this->setFormat(format);
```

### 3.2. Carga y Gestión de Shaders GLSL (`LoadShaders`)
En `pdf_view_opengl_widget.cpp:262-340`:
Sioyek carga 20 shaders desde disco o recursos embebidos (`pdf_viewer/shaders/`):
- `simple.vertex` / `simple.fragment`: Dibujo de quads y texturas básicas.
- `custom_colors.fragment`, `dark_mode.fragment`: Inversión cromática y modo oscuro de páginas.
- `highlight.fragment`: Renderizado con mezcla alfa de resaltados de texto.
- `line.vertex` / `line.fragment`, `dot.vertex` / `dot.fragment`: Dibujo libre vectorial (*freehand drawings*).
- `vertical_bar.fragment`, `separator.fragment`: Líneas divisorias entre páginas y regla de lectura.

La función `LoadShaders` lee el archivo GLSL, añade el encabezado `#version 330 core\n` y utiliza las APIs nativas de OpenGL:
```cpp
GLuint VertexShaderID = glCreateShader(GL_VERTEX_SHADER);
GLuint FragmentShaderID = glCreateShader(GL_FRAGMENT_SHADER);
glShaderSource(VertexShaderID, 1, &VertexSourcePointer, NULL);
glCompileShader(VertexShaderID);
// Comprobación de errores con glGetShaderiv y glGetShaderInfoLog...
GLuint ProgramID = glCreateProgram();
glAttachShader(ProgramID, VertexShaderID);
glAttachShader(ProgramID, FragmentShaderID);
glLinkProgram(ProgramID);
```
> **Nota de Desacople:** Esta rutina es 100% código C++/OpenGL estándar. No tiene ninguna llamada a Qt.

---

## 4. El Ciclo de Renderizado y el Problema de `QPainter`

### 4.1. Algoritmo de Renderizado (`paintGL`)
En `pdf_view_opengl_widget.cpp:741-756`:
```cpp
void PdfViewOpenGLWidget::paintGL() {
    QPainter painter(this);
    if (scratchpad == nullptr) {
        my_render(&painter);
    } else {
        render_scratchpad(&painter);
    }
}
```

Dentro de `my_render(QPainter* painter)` (`líneas 1315-1420`):
1. Se activa el contexto nativo: `painter->beginNativePainting()`.
2. Se configuran estados de OpenGL (`glDisable(GL_CULL_FACE)`, `glDisable(GL_BLEND)`, `glBindVertexArray(...)`).
3. Se limpian los buffers de color y stencil: `glClearColor(...)`, `glClear(...)`.
4. Se calculan las páginas visibles en el viewport: `document_view->get_visible_pages(...)`.
5. Se dibujan las texturas de páginas de MuPDF mediante quads texturizados con shaders.
6. Se dibujan rectángulos de selección, anotaciones y regla visual (`render_highlights`, `render_ruler`).
7. **Interrupción para texto con `QPainter`:**  
   Cuando es necesario dibujar texto sobre el canvas, Sioyek invoca:
   - Marcadores en pantalla: `painter->drawText(window_qrect, flags, QString::fromStdWString(bookmarks[i].description));` (`línea 1791`).
   - Etiquetas de salto por teclado: `painter->drawText(window_x0, (window_y0 + window_y1) / 2, remaining_tag);` (`líneas 1843-1848`).
   - Números de índice de enlaces: `painter->drawText(window_x, window_y, index_string.c_str());` (`línea 1903`).
   - Mensaje de bienvenida cuando no hay documento: `draw_empty_helper_message(painter, "No document");` (`línea 2179`).
8. Se finaliza con `painter->endNativePainting()`.

### 4.2. ¿Por qué es problemático `QPainter`?
`QPainter` sobre `QOpenGLWidget` depende de la infraestructura de fuentes de Qt (`QFont`, `QFontMetrics`, `QFontDatabase`, motor de rasterizado de Qt Gui). Esto obliga a vincular `Qt6Gui` y `Qt6Widgets` solo para dibujar un puñado de cadenas cortas de caracteres.

---

## 5. Solución Arquitectónica Inspirada en `sxiv-sin-xftlib`

En `sxiv-sin-xftlib`, se eliminó la dependencia de capas intermedias utilizando **FreeType2 directamente**:
1. Apertura de la fuente TTF/OTF mediante `FT_New_Face`.
2. Ajuste de tamaño en píxeles con `FT_Set_Pixel_Sizes`.
3. Carga y rasterización del glifo con `FT_Load_Char(face, rune, FT_LOAD_RENDER)`.
4. Extracción de métricas de avance horizontal (`slot->advance.x >> 6`) y dimensiones (`slot->bitmap.width`, `slot->bitmap.rows`).

### Cómo aplicar esto a Sioyek (OpenGL 3.3 Core):
Para un visor OpenGL moderno como Sioyek, el renderizado de texto con FreeType2 es aún más elegante:
1. **Atlas de Glifos (Texture Atlas):** Al arrancar o bajo demanda, se genera una textura OpenGL monocromática (`GL_R8` o `GL_RED`) conteniendo los glifos ASCII y caracteres UTF-8 más comunes.
2. **Shader de Texto Simple:** Un shader de 10 líneas que muestrea el atlas con color configurable (`vec4(textColor.rgb, texture(glyphAtlas, uv).r * textColor.a)`).
3. **Renderizado de Cadenas:** Cada cadena de texto (etiqueta de salto, descripción de bookmark) se convierte en un conjunto de quads indexados en el VBO/IBO que se dibuja en un solo *draw call* (`glDrawElements`).
4. **Cero `QPainter`, cero `Qt6Gui`.**

---

## 6. Pequeño Plan de Porteo 2: Ventana Nativa, Contexto OpenGL y Renderizado de Texto Directo

### Hito 2.1: Abstracción de Ventana y Creación de Contexto OpenGL
- **Objetivo:** Reemplazar `QMainWindow` y `QOpenGLWidget` por un backend de ventana y contexto nativo.
- **Opciones de Implementación:**
  - **Opción A (Ultra-minimalista X11 / EGL, estilo sxiv):** Ventana Xlib creada con `XCreateWindow` y contexto OpenGL 3.3 creado mediante `glXCreateContextAttribsARB` o `eglCreateContext`. (Ideal para mantener paridad estricta con sxiv y cero dependencias externas).
  - **Opción B (Multiplataforma ligera: SDL2 / GLFW):** Permite soporte inmediato de X11, Wayland y Windows con menos de 150 líneas de pegamento para la ventana y el contexto.
- **Entregables:**
  - Archivo `platform_window.h` y `platform_window_x11.cpp` (o `platform_window_sdl.cpp`).
  - Inicialización del contexto OpenGL 3.3 Core Profile.
  - Gestión de swap buffers (`glXSwapBuffers` / `eglSwapBuffers` / `SDL_GL_SwapWindow`).
  - Señales de redibujado (`damage` / `expose` / `resize`).

### Hito 2.2: Sustitución de `QOpenGLExtraFunctions` por un Function Loader Estándar
- **Objetivo:** Desacoplar las declaraciones de funciones OpenGL de la jerarquía de herencia de Qt.
- **Acción:** Integrar `glad` (generador de un solo archivo .c/.h para OpenGL 3.3 Core) o `libepoxy` (ampliamente disponible en Arch Linux sin dependencias adicionales).
- **Modificación:** En `pdf_view_opengl_widget.h`, eliminar `protected QOpenGLExtraFunctions` e incluir `<glad/glad.h>` o `<epoxy/gl.h>`.

### Hito 2.3: Reemplazo de `QPainter` por Motor de Texto FreeType2 + Shaders
- **Objetivo:** Eliminar toda llamada a `QPainter` en `paintGL()` y `my_render()`.
- **Acción:**
  1. Crear `text_renderer.h` / `text_renderer.cpp` que utilice `FT_Library` y `FT_Face` (ya disponibles mediante la dependencia de `libmupdf` / `freetype2`).
  2. Implementar un generador de atlas de texturas dinámico para glifos tipográficos.
  3. Reemplazar `draw_empty_helper_message`: dibujar quad centrado con el mensaje renderizado en el atlas.
  4. Reemplazar etiquetas de salto por teclado (`painter->drawText` en líneas 1843–1848): trazado directo de quads con el shader de texto.
  5. Reemplazar descripciones de bookmarks: trazado en el canvas con el mismo pipeline.

### Hito 2.4: Bucle de Renderizado y Sincronización Vertical
- **Objetivo:** Emular el temporizador `validation_interval_timer` y el método `validate_render()`.
- **Acción:**
  - Implementar bandera `render_dirty`.
  - En el event loop principal: cuando `render_dirty == true`, invocar `my_render()` y swap buffers.
  - Temporizador de suavizado de scroll animado basado en el reloj monotónico del sistema (`std::chrono::steady_clock` / `clock_gettime(CLOCK_MONOTONIC)`).
