# Sioyek Qt-less (`sioyek-qtless`)

Fork experimental de [ahrm/sioyek](https://github.com/ahrm/sioyek) desacoplado de **Qt6** mediante una capa de compatibilidad (`pdf_viewer/compat.h`) sobre **SDL2 + OpenGL (libepoxy) + FreeType2 + SQLite3 + MuPDF**.

## Qué cambia respecto al Sioyek original

- **0 librerías Qt enlazadas** (`ldd sioyek | grep -i qt` vacío; frente a ~15 librerías Qt en upstream).
- **Dependencias de runtime mínimas:** `libmupdf`, `sdl2`, `libepoxy`, `freetype2`, `sqlite3`, `zlib`.
- **Capa de compatibilidad y plataforma:**
  - `pdf_viewer/compat.h` — emulación de superficie de API Qt6 sobre STL/SDL2 (`-DSIOYEK_QT6` selecciona este shim, **no** enlaza Qt).
  - `pdf_viewer/platform/sdl_window.{h,cpp}` — ventana nativa SDL2 y contexto OpenGL 3.3 Core.
  - `pdf_viewer/simple_json.h`, `pdf_viewer/generic_value.h`, `pdf_viewer/utf8.h` — reemplazos de `QJsonDocument` y utilidades.
  - `pdf_viewer/text_renderer.{h,cpp}`, `pdf_viewer/status_bar.{h,cpp}` — motor FreeType2 y barra de estado nativa (en proceso de cableado).
- **Sistema de build sin `AUTOMOC`/`AUTORCC`/`AUTOUIC`:** tanto `CMakeLists.txt` como `Makefile` compilan 22 fuentes C++ y 3 fuentes C sin ninguna dependencia de Qt.

## Compilación

### Dependencias (Arch Linux)
```bash
sudo pacman -S cmake sdl2 libepoxy freetype2 libmupdf sqlite zlib pkgconf
```

### Con CMake
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j1
```
*(Se recomienda `-j1` en equipos con poca RAM porque `main_widget.cpp` tiene ~12k líneas).*

### Con Make
```bash
make -j1
```

### Paquete de Arch Linux
Ver [packaging/arch/PKGBUILD](packaging/arch/PKGBUILD).

## Estado actual y limitaciones conocidas

Este porte compila limpiamente y renderiza PDFs sin Qt, pero varios subsistemas de `compat.h` siguen siendo stubs o requieren corrección (por ejemplo, `connect()` con señales `void*`, `QString::arg()`, `QPainter` y cableado de `StatusBar`).

Antes de usarlo o contribuir, revisá la auditoría y hoja de ruta en [docs/](docs/README.md):
- [docs/07_PLAN_MAESTRO_DE_PORTEO_Y_ROADMAP.md](docs/07_PLAN_MAESTRO_DE_PORTEO_Y_ROADMAP.md) — estado verificado de las 5 fases.
- [docs/08_RIESGOS_Y_LIMITACIONES_DEL_PORTE.md](docs/08_RIESGOS_Y_LIMITACIONES_DEL_PORTE.md) — limitaciones verificadas y orden de arreglo sugerido.
- [docs/09_CHECKLIST_DE_PRUEBAS.md](docs/09_CHECKLIST_DE_PRUEBAS.md) — pruebas funcionales recomendadas.
