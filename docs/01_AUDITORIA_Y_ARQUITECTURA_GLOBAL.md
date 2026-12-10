# Auditoría y Arquitectura Global de Qt en Sioyek

**Fecha:** 4 de Septiembre de 2026  
**Proyecto:** Desacople de Qt6 en Sioyek (`sioyek-sin-qt`)  
**Referencia de inspiración:** Subproyecto `sxiv-sin-xftlib`  
**Objetivo del documento:** Presentar la auditoría exhaustiva de la presencia de Qt en el árbol de código de Sioyek, mapear los módulos y dependencias de la biblioteca, comparar su arquitectura con el modelo minimalista de `sxiv`, y definir la estrategia arquitectónica global de desacople hacia una versión ligera sin dependencias de Qt.

---

## 1. Resumen Ejecutivo y Diagnóstico Arquitectónico

Sioyek es un visor de documentos PDF enfocado en libros técnicos y artículos de investigación. Visualmente y a nivel de flujo de trabajo (*workflow*), **la interfaz de Sioyek es minimalista y fuertemente inspirada en visores como `sxiv` y editores como Vim**:
1. Una ventana centrada en el contenido con navegación modal por teclado.
2. Un canvas principal acelerado por hardware para visualizar páginas.
3. Una **barra de estado (*status bar*) inferior** bipartita (información contextual a la izquierda, estado/progreso a la derecha).
4. Un selector de comandos, tabla de contenidos (TOC), marcadores y selector de archivos interactivo tipo *omnibar* flotante con búsqueda difusa (*fuzzy search*).

A pesar de esta apariencia austera y minimalista, el proyecto aguas arriba (*upstream*) se encuentra **atado a un conjunto masivo de módulos de Qt6** (y legacy Qt5). Esta atadura no se debe al motor de procesamiento o renderizado de documentos (el cual ya descansa en **MuPDF**, **OpenGL 3.3 Core**, **SQLite3** y **fzf**), sino al uso de Qt como un "megatoolkit" para tareas dispares:
- Creación de ventana de primer nivel y contexto OpenGL (`QMainWindow`, `QOpenGLWidget`).
- Barra de estado (`QWidget`, `QLabel`, `QHBoxLayout`).
- Selector modal / omnibar (`QLineEdit`, `QListView`, `QTableView`, `QTreeView`, `QSortFilterProxyModel`).
- Dibujo de texto y etiquetas superpuestas en el canvas (`QPainter`, `QFont`, `QFontMetrics`).
- Interfaz táctil alternativa (`QQuickWidget`, QML/Declarative).
- Servicios del sistema operativo: Single-instance IPC (`QLocalServer`, `QLocalSocket`, `QSharedMemory`), portapapeles (`QClipboard`), ejecución de procesos (`QProcess`), lectura de texto a voz (`QTextToSpeech`), descargas HTTP (`QNetworkAccessManager`), rutas (`QDir`, `QFileInfo`, `QStandardPaths`), hashes criptográficos (`QCryptographicHash`) y monitor de carpetas (`QFileSystemWatcher`).

> **Conclusión del Diagnóstico:**  
> **El núcleo de cálculo, indexación y visualización de Sioyek es 100% independiente de Qt.** Qt actúa únicamente como capa de envoltorio (*shell* GUI) y biblioteca de utilidades de sistema. Es completamente viable desacoplar Qt6 de Sioyek y reemplazarlo por componentes ligeros nativos (X11/EGL/GLX o SDL2, FreeType2 directo y llamadas POSIX estándar), reproduciendo la misma arquitectura esbelta observada en `sxiv-sin-xftlib`.

---

## 2. Inventario Completo de Módulos Qt

En los archivos de compilación de Sioyek (`pdf_viewer_build_config.pro` y `CMakeLists.txt`), se declaran los siguientes módulos de Qt:

```cmake
# CMakeLists.txt (líneas 16-19)
find_package(Qt6 REQUIRED COMPONENTS
    Core
    Gui
    Widgets
    Network
    OpenGL
    QuickWidgets
    Svg
    TextToSpeech
    OpenGLWidgets
)
```

En Arch Linux (`sioyek-git/PKGBUILD`), esto se traduce en pesadas dependencias de tiempo de ejecución y construcción:
```bash
depends=(libmupdf qt6-speech qt6-declarative qt6-svg)
makedepends=(git qt6-3d)
```

### Tabla de Desglose por Módulo Qt y su Propósito en Sioyek

| Módulo Qt | Clases Principales Utilizadas | Archivos de Sioyek Afectados | Propósito en Sioyek | Alternativa No-Qt Propuesta |
| :--- | :--- | :--- | :--- | :--- |
| **Qt Widgets** | `QMainWindow`, `QWidget`, `QLabel`, `QLineEdit`, `QListView`, `QTableView`, `QTreeView`, `QHBoxLayout`, `QVBoxLayout`, `QScrollBar` | `main_widget.h/.cpp`, `ui.h/.cpp` | Ventana principal, barra de estado inferior, layouts y ventanas modales de selección (comandos, TOC, bookmarks). | Ventana nativa X11 / backend de superficie, barra de estado estilo `sxiv` con FreeType2, omnibar flotante directa. |
| **Qt OpenGLWidgets** | `QOpenGLWidget`, `QOpenGLExtraFunctions` | `pdf_view_opengl_widget.h/.cpp` | Superficie de dibujo OpenGL 3.3 Core para texturas de páginas de documentos. | Contexto OpenGL directo (GLX / EGL / SDL_GLContext / GLFW). |
| **Qt Gui** | `QPainter`, `QFont`, `QFontMetrics`, `QIcon`, `QPixmap`, `QColor`, `QKeyEvent`, `QMouseEvent`, `QWheelEvent`, `QClipboard`, `QScreen` | `pdf_view_opengl_widget.cpp`, `main_widget.cpp`, `utils.cpp`, `ui.cpp` | Renderizado 2D superpuesto de textos (jump tags, bookmarks), gestión de eventos de entrada y portapapeles. | FreeType2 directo (técnica `sxiv`), traducción directa de eventos X11/entrada, X11 clipboard atoms (`CLIPBOARD`, `XA_PRIMARY`). |
| **Qt Core** | `QString`, `QStringList`, `QVector`, `QPoint`, `QRect`, `QDateTime`, `QTimer`, `QDir`, `QFileInfo`, `QStandardPaths`, `QProcess`, `QCryptographicHash`, `QJsonDocument`, `QUuid`, `QFileSystemWatcher` | Casi todo `pdf_viewer/` | Manipulación de strings, temporizadores de animación/scroll, detección de cambios de archivos, paths del sistema, hashing MD5. | `std::string`, `std::wstring`, `std::filesystem` (C++20), `inotify`, `timerfd` / clock monotónico, `fz_md5` (MuPDF), `fork`/`execvp`. |
| **Qt Network** | `QNetworkAccessManager`, `QNetworkRequest`, `QNetworkReply`, `QLocalServer`, `QLocalSocket` | `main_widget.cpp`, `RunGuard.cpp/.h`, `input.cpp` | IPC entre instancias de Sioyek y descarga de artículos académicos (arXiv, DOI, Scholar). | Sockets de Dominio UNIX POSIX (`AF_UNIX`) para IPC; `libcurl` o script externo para descargas HTTP. |
| **Qt QuickWidgets & Declarative** | `QQuickWidget`, `QQmlEngine`, `QQmlContext`, `QQuickItem` | `pdf_viewer/touchui/*`, `ui.h/.cpp` | Interfaz táctil experimental para tablets y Android (`TOUCH_MODE`). | Opcional / Deshabilitado en compilación de escritorio (o reimplementación ultraligera si se requiere modo táctil). |
| **Qt Svg** | Renderizado de `QIcon(":/icons/*.svg")` | `pdf_view_opengl_widget.cpp`, `resources.qrc` | Iconos de interfaz (marcador 'B', portal 'P', flechas). | Renderizado directo de glifos vectoriales con FreeType2 / MuPDF o texturas pre-rasterizadas embebidas. |
| **Qt TextToSpeech** | `QTextToSpeech` | `utils.cpp/.h`, `main_widget.cpp` | Lectura de párrafos de documentos en voz alta. | Backend modular opcional vía `speech-dispatcher` (`libspeechd`) o comando CLI `spd-say`. |

---

## 3. Censo Detallado de Inclusiones y Uso por Archivo

A continuación se audita el árbol de fuentes de Sioyek (`pdf_viewer/`), clasificando cada archivo según su grado de acoplamiento con Qt:

```
pdf_viewer/
├── book.h / book.cpp                      -> BAJO    (Solo referencias periféricas a QString)
├── checksum.h / checksum.cpp              -> MEDIO   (QCryptographicHash, QFile -> fz_md5 / std::ifstream)
├── config.h / config.cpp                  -> MEDIO   (QDir, QWidget* para menú config -> std::filesystem)
├── coordinates.h / coordinates.cpp        -> BAJO    (QPoint conversion helper)
├── database.h                             -> CERO    (Puro SQLite3, C++ STL)
├── database.cpp                           -> BAJO    (QDebug, QJsonDocument, QUuid -> nlohmann/json, libuuid)
├── document.h / document.cpp              -> BAJO    (QStandardItemModel en TOC, QDateTime -> estructura C++)
├── document_view.h / document_view.cpp    -> BAJO    (TOUCH_MODE checks, zoom math)
├── fts_fuzzy_match.h                      -> CERO    (Algoritmo C puro de fuzzy search)
├── input.h / input.cpp                    -> MEDIO   (QKeyEvent, QLocalSocket, QDateTime, árbol trie)
├── main.cpp                               -> ALTO    (QApplication, CommandLineParser, RunGuard, loop)
├── main_widget.h / main_widget.cpp        -> CRÍTICO (QMainWindow, status_label, hierarchy, layout)
├── mysortfilterproxymodel.h/.cpp          -> ALTO    (Subclase de QSortFilterProxyModel)
├── new_file_checker.h / new_file_checker.cpp -> MEDIO(QFileSystemWatcher -> inotify)
├── OpenWithApplication.h / .cpp           -> BAJO    (Subclase de QApplication específica para macOS)
├── path.h / path.cpp                      -> MEDIO   (QDir, QFileInfo -> std::filesystem::path)
├── pdf_renderer.h / pdf_renderer.cpp      -> BAJO    (QObject, QTimer -> std::thread, MuPDF)
├── pdf_view_opengl_widget.h / .cpp        -> CRÍTICO (QOpenGLWidget, QOpenGLExtraFunctions, QPainter)
├── RunGuard.h / RunGuard.cpp              -> ALTO    (QLocalServer, QLocalSocket, QSharedMemory -> UNIX sockets)
├── touchui/* (19 archivos .h / .cpp)      -> AISLADO (QQuickWidget, QML -> exclusivo de modo táctil)
├── ui.h / ui.cpp                          -> CRÍTICO (BaseSelectorWidget, QLineEdit, QListView, Table, Tree)
└── utils.h / utils.cpp                    -> ALTO    (QClipboard, QProcess, QDesktopServices, QTextToSpeech)
```

---

## 4. Comparativa Arquitectónica: Sioyek vs. sxiv (`sxiv-sin-xftlib`)

En el subproyecto hermano `sxiv-sin-xftlib`, se desacopló `libXft` para depender directamente de `FreeType2`, logrando una arquitectura limpia, transparente y sin intermediarios pesados. Comparar el diseño de `sxiv` con el de `sioyek` revela una coincidencia asombrosa de objetivos funcionales:

```
+-------------------------------------------------------------------------------+
|                             ARQUITECTURA DE SXIV                              |
+-------------------------------------------------------------------------------+
|  [X11 Window / Event Loop (XNextEvent)]                                       |
|     │                                                                         |
|     ├── [Área de Visualización de Imágenes] -> Imlib2 / XImage / Pixmap       |
|     │                                                                         |
|     └── [Barra de Estado Inferior]          -> FreeType2 directo              |
|           ├── Izquierda: Archivo / Modo / Info                                |
|           └── Derecha:   Índice / Zoom / Dimensiones                          |
+-------------------------------------------------------------------------------+

+-------------------------------------------------------------------------------+
|                        ARQUITECTURA ACTUAL DE SIOYEK (QT6)                    |
+-------------------------------------------------------------------------------+
|  [QMainWindow / QApplication Event Loop]                                      |
|     │                                                                         |
|     ├── [PdfViewOpenGLWidget] (QOpenGLWidget)                                 |
|     │     ├── Shaders GLSL + MuPDF fz_pixmap cargado a GL_TEXTURE_2D          |
|     │     └── Overlays 2D dibujados con QPainter (Bookmarks, Link Hints)      |
|     │                                                                         |
|     ├── [Status Bar] (QWidget + 2x QLabel en QHBoxLayout + Qt StyleSheet)    |
|     │     ├── status_label_left:  Archivo, estado de búsqueda, mensajes       |
|     │     └── status_label_right: Página actual / total, zoom, progreso       |
|     │                                                                         |
|     └── [Modal Selectors] (BaseSelectorWidget: QLineEdit + QListView/Tree)   |
|           └── Omnibar flotante para Comandos (:), TOC (t), Marcadores (b)     |
+-------------------------------------------------------------------------------+
```

### Lecciones clave de `sxiv-sin-xftlib` aplicables a Sioyek:
1. **La barra de estado no requiere un subsistema de widgets:** `sxiv` dibuja su barra calculando `ascent + descent` con FreeType2 y trazando los glifos UTF-8 directamente en una franja de la ventana. Sioyek utiliza dos `QLabel`s y un layout de Qt para hacer exactamente lo mismo.
2. **El renderizado de fuentes con FreeType2 directo es simple y eficiente:** Sioyek ya enlaza con `libmupdf` (la cual a su vez incluye y enlaza con `freetype2`). Toda la infraestructura de fuentes de alta fidelidad está presente sin necesidad de Qt Gui.
3. **El bucle de eventos es lineal:** Sioyek no depende de la maquinaria de señales/slots de Qt para el 95% de su lógica; los comandos se despachan mediante el trie de `InputHandler` invocando métodos virtuales de `Command`.

---

## 5. Arquitectura Objetivo sin Qt (`sioyek-sin-qt`)

La nueva arquitectura propuesta desacopla totalmente Sioyek de Qt dividiendo el sistema en tres capas limpias:

```mermaid
graph TD
    subgraph Capa_Presentacion ["Capa de Ventana y Presentación (HAL Ligero)"]
        WND[Backend de Ventana: X11 / Wayland / SDL2]
        GLCTX[Contexto OpenGL 3.3 Core GLX / EGL / SDL_GL]
        EVLOOP[Event Loop Nativo poll / epoll + Dispatcher]
    end

    subgraph Capa_UI ["Capa de Interfaz de Usuario (Inspirada en sxiv)"]
        STATUS[Status Bar Nativa FreeType2 Left/Right]
        OMNI[Omnibar / Selector Modal Flotante FreeType2 + OpenGL Quad]
        OVERLAY[Overlays 2D Text Hints / Bookmarks via FreeType2 Atlas]
    end

    subgraph Capa_Motor ["Motor de Documentos y Lógica (Agnóstico de Toolkit)"]
        MUPDF[MuPDF Engine fitz.h: Rasterización, TOC, Búsqueda, Links]
        RENDER[PdfRenderer: Worker Threads std::thread + GL Textures]
        INPUT[InputHandler: Trie de Comandos y Teclas keys.config]
        DB[DatabaseManager: SQLite3 Marcadores, Historial, Portales]
        FUZZY[Fuzzy Matcher: fzf C engine + rapidfuzz]
    end

    subgraph Capa_OS ["Servicios de Sistema Operativo (POSIX / C++20)"]
        IPC[Single Instance & IPC: UNIX Domain Sockets AF_UNIX]
        FS[Filesystem & Paths: std::filesystem]
        CLIP[Clipboard: X11 Selections / xclip / wl-copy]
        PROC[Procesos: fork + execvp / posix_spawnp]
        HASH[Checksum: fz_md5 MuPDF]
    end

    WND --> STATUS
    WND --> OMNI
    GLCTX --> OVERLAY
    GLCTX --> MUPDF
    EVLOOP --> INPUT
    INPUT --> Capa_Motor
    Capa_Motor --> Capa_OS
```

---

## 6. Pequeño Plan de Porteo 1: Desacople Global y Estrategia de Modularización

Este primer sub-plan establece las bases para ejecutar la des-Qtificación de forma ordenada y verificable:

### Hito 1.1: Aislamiento del subsistema táctil (`touchui`)
- **Acción:** `touchui/` representa 19 archivos basados exclusivamente en `QQuickWidget` y QML para teléfonos/tablets Android.
- **Paso:** Establecer `#ifdef ENABLE_TOUCH_UI` o remover completamente `touchui` del build de escritorio de Arch Linux. El escritorio tradicional (`TOUCH_MODE = false`) no requiere ninguna de estas clases.
- **Resultado:** Eliminación inmediata de la dependencia de `qt6-declarative` y `qt6-quickwidgets`.

### Hito 1.2: Clasificación de reemplazos directos (C++20 STL & POSIX)
- Reemplazar tipos contenedores y utilidades base:
  - `QString` -> `std::string` / `std::wstring`.
  - `QVector`, `QList` -> `std::vector`.
  - `QPoint`, `QRect` -> `Point<T>`, `Rect<T>` (Sioyek ya tiene estructuras equivalentes en `coordinates.h`).
  - `QDateTime` -> `std::chrono::system_clock`.
  - `QDir`, `QFileInfo`, `QStandardPaths` -> `std::filesystem::path` y directivas XDG estándar (`$XDG_CONFIG_HOME`, `$XDG_DATA_HOME`).

### Hito 1.3: Definición de la Capa de Abstracción de Plataforma (HAL)
- Crear una interfaz limpia en C++ (`platform_window.h`, `platform_events.h`) que abstraiga:
  - Creación y destrucción de ventana.
  - Creación del contexto OpenGL 3.3.
  - Bucle de eventos de teclado, ratón y ventana.
  - Portapapeles y llamadas a comandos del sistema.

Con esta estrategia global delimitada, los siguientes documentos detallan la algoritmia, estructura y sub-planes de porteo para cada subsistema individual.
