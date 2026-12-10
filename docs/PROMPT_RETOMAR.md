# Prompt de trabajo — Recuperar, auditar y retomar `sioyek-sin-qt`

> **Cómo usar este archivo:** cópialo a `/home/shifty/ANTIGRAVITY-DEV/sioyek-sin-qt/`
> y pide en una sesión nueva algo como *"lee PROMPT-RETOMAR-sioyek-sin-qt.md y
> ejecuta la Fase A"*. Está escrito como prompt para el agente, no como informe.

---

## 0. Encargo

Este directorio contiene un **porte ya escrito pero sin cerrar**: desacoplar Qt6 de
Sioyek y reemplazarlo por SDL2 + OpenGL + FreeType2, para dejarlo autónomo y
empaquetable en Arch Linux.

El trabajo se interrumpió el **9 de septiembre de 2026** cuando la sesión de
Antigravity murió, al final, por cortes de stream. El código está en disco y produce
un binario sin Qt, pero **el sistema de build nunca se migró**, así que hoy no es
reproducible ni empaquetable. Objetivo: recuperar el estado, auditarlo y cerrar lo
que falta.

**Regla primero:** no reescribas nada del porte antes de completar la Fase A. El
código ya funciona; el problema es el empaquetado.

---

## 1. Contexto: qué se pidió y qué se hizo

`TAREA.md` (raíz del directorio) pedía textualmente:

1. Documentar dónde y cómo se usa Qt, incluyendo estructura y algoritmia, en markdown.
2. Con base en esa documentación, crear pequeños planes de porteo por documento.

Eso se entregó (`docs/01..07`). Pero el agente **fue mucho más allá e implementó el
porte**. Esta sesión continúa desde ahí, no desde la tarea original.

### 1.1 La estrategia del porte (léela antes de tocar nada)

No se reescribieron las ~12.000 líneas de `main_widget.cpp`. En su lugar se construyó
**una capa que emula la API de Qt sobre SDL2/STL**, de modo que las llamadas
existentes compilan sin cambios:

| Fichero | Tamaño | Reemplaza a |
|---|---|---|
| `pdf_viewer/compat.h` | 95 KB, 2.713 líneas | Núcleo de Qt: `QString` (314 usos), `QVector`, `QMouseEvent`, `QWheelEvent`, `QApplication`, `QObject`, `signals/slots/emit`… |
| `pdf_viewer/simple_json.h` | 13,8 KB | `QJsonDocument` y familia |
| `pdf_viewer/generic_value.h` | 4,7 KB | Tipos valor de configuración |
| `pdf_viewer/utf8.h` | 2,0 KB | Manejo UTF-8 |

> ⚠️ **Por esto `SIOYEK_QT6` NO es un resto que haya que borrar.** Ese macro
> significa *"superficie de API compatible con Qt6"* — que en este porte es el
> **shim**, no Qt real. `compat.h` lo define por sí mismo:
> ```c
> #ifndef SIOYEK_QT6
> #define SIOYEK_QT6 1
> #endif
> ```
> Y los 18 bloques `#ifdef SIOYEK_QT6` de `main_widget.cpp` compilan contra el shim.
> Si los "limpias" o quitas el `-DSIOYEK_QT6` del Makefile, **rompes el build**.

---

## 2. Estado verificado (auditado el 28-sep-2026)

Todo lo de esta sección se comprobó en disco. La Fase A sirve para reconfirmarlo.

### 2.1 Lo que ya está hecho

| Fase del roadmap | Estado | Evidencia |
|---|---|---|
| 1 — Fundamentos (paths, checksum, JSON/UUID, IPC) | ✅ | `path.cpp`, `checksum.cpp`, `database.cpp`, `RunGuard.cpp` con **0** includes de Qt |
| 2 — Ventana nativa + OpenGL + event loop | ✅ | `pdf_viewer/platform/sdl_window.cpp/.h` (4-sep) |
| 3 — FreeType2 + status bar | ✅ | el binario enlaza `libfreetype.so.6`; `status_bar.cpp` sin Qt |
| 4 — Omnibar / selectores | ✅ (aparente) | `ui.cpp`, `input.cpp`, `mysortfilterproxymodel.cpp` sin Qt directo |
| 5 — Build, PKGBUILD, verificación | ❌ **PENDIENTE** | ver 2.2 |

Módulos clave sin Qt directo: `pdf_renderer.cpp`, `document.cpp`, `document_view.cpp`,
`input.cpp`, `status_bar.cpp`, `ui.cpp`, `config.cpp`, `book.cpp`, `utils.cpp`,
`coordinates.cpp`, `OpenWithApplication.cpp`.

Solo quedan **dos** includes reales de Qt, ambos exclusivos de Android y por tanto
inocuos en escritorio (el binario se construyó sin Qt, lo que lo prueba):

- `pdf_viewer/main.cpp:11` → `#include <QtCore/private/qandroidextras_p.h>`
- `pdf_viewer/main_widget.cpp:50` → `#include <QtCore/private/qandroidextras_p.h>`

**Existe un binario Qt-free**, construido el 9-sep 09:23:

```
sioyek/sioyek   ->  ldd: libSDL2, libepoxy, libfreetype, libsqlite3,
                        libmupdf.so.27.2, libmujs, libgumbo, libopenjp2,
                        libjbig2dec, libjpeg, libz, libbz2, libpng16,
                        libbrotlidec   —   CERO librerías Qt
```

Para comparar: el `/usr/bin/sioyek` instalado enlaza **15** librerías Qt. El porte
es real, no un experimento a medias.

Cronología del trabajo:

| Fecha | Hito |
|---|---|
| 4 sep 09:19–09:26 | `docs/01..07` + `README.md` |
| 4 sep 12:18–12:36 | `utf8.h`, `platform/sdl_window.cpp` (Fase 2) |
| 5 sep 11:10–22:00 | `generic_value.h`, `simple_json.h`, `compat.h` (la capa de emulación) |
| 6 sep 06:56 | `sioyek-sinqt.diff` (255 KB) |
| 9 sep 04:11 | `Makefile` artesanal |
| 9 sep 09:23 | binario sin Qt |
| 9 sep 09:44 | fin de la sesión (2º corte de stream) |

### 2.2 Lo que falta — y por qué no cierra

**a) `CMakeLists.txt` sigue siendo 100 % Qt.** Es el bloqueo principal.

```
CMakeLists.txt:9      # Qt Stuff
CMakeLists.txt:10-12  set(CMAKE_AUTOMOC/AUTORCC/AUTOUIC ON)
CMakeLists.txt:14     find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Core)
CMakeLists.txt:16-19  find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network
                                    OpenGL QuickWidgets Svg TextToSpeech OpenGLWidgets)
CMakeLists.txt:31     qt_standard_project_setup()
CMakeLists.txt:33     qt_add_executable(sioyek WIN32 MACOSX_BUNDLE ...)
CMakeLists.txt:34     resources.qrc
CMakeLists.txt:54-57  pdf_viewer/touchui/*.cpp  (aún listados)
```

Hoy compila **solo** por el `Makefile` escrito a mano (`sioyek/Makefile`,
9-sep 04:11). Ese Makefile es la **receta que funciona** y debe ser el modelo de la
migración — ver §4.1.

**b) `PKGBUILD` sin actualizar.** `sioyek-git/PKGBUILD` sigue declarando:

```bash
depends=(libmupdf qt6-speech qt6-declarative qt6-svg)
makedepends=(git qt6-3d)
```

Sin esto no hay paquete Arch, que era el objetivo final (`TAREA.md` enlazaba el AUR
`sioyek-git`).

**c) El binario no arranca.** Falla al cargar:

```
error while loading shared libraries: libmupdf.so.27.2: cannot open shared object file
```

Quedó enlazado contra una versión de MuPDF que ya no está. Hay que decidir si enlazar
contra la `libmupdf` del sistema o empaquetar la dependencia.

---

## 3. Fase A — Auditar (antes de tocar nada)

Ejecuta y **reporta los resultados reales**, contrastando con §2. Si algo no cuadra,
dilo: esto es la auditoría de un estado concreto y puede haber quedado desactualizado.

```bash
cd /home/shifty/ANTIGRAVITY-DEV/sioyek-sin-qt

# A1. ¿Qué módulos siguen con includes directos de Qt?
#     Esperado: solo los dos qandroidextras de Android.
grep -rn "#include <Q\|#include <q" sioyek/pdf_viewer/*.cpp sioyek/pdf_viewer/*.h \
  | grep -v qandroidextras

# A2. ¿El binario sigue sin Qt?
ldd sioyek/sioyek | grep -i qt        # esperado: sin salida
ldd /usr/bin/sioyek | grep -ci qt     # esperado: 15 (el original)

# A3. ¿Qué le falta para arrancar?
ldd sioyek/sioyek | grep "not found"

# A4. La receta que funciona
cat sioyek/Makefile
pkg-config --exists sdl2 epoxy freetype2 mupdf sqlite3 && echo "deps OK" || echo "falta alguna"

# A5. Estado del build system
grep -n "Qt\|qt_" sioyek/CMakeLists.txt
cat sioyek-git/PKGBUILD

# A6. La capa de emulación (clave para entender el porte)
wc -l sioyek/pdf_viewer/compat.h sioyek/pdf_viewer/simple_json.h \
      sioyek/pdf_viewer/generic_value.h sioyek/pdf_viewer/utf8.h
grep -n "SIOYEK_QT6" sioyek/pdf_viewer/compat.h | head

# A7. El artefacto del trabajo
ls -la sioyek-sinqt.diff     # 255 KB, 6-sep
```

Lee además `docs/07_PLAN_MAESTRO_DE_PORTEO_Y_ROADMAP.md` §3 (Fase 5): define los
**criterios de aceptación** a cumplir. `docs/README.md` indexa los 6 planes de porteo.

---

## 4. Fase B — Retomar: cerrar la Fase 5

### 4.1 Migrar `CMakeLists.txt` de Qt a SDL2/epoxy/FreeType

El `Makefile` **ya define la receta correcta**. Úsalo como fuente de verdad:

```make
CXXFLAGS = -std=c++20 -O0 -g -DSIOYEK_QT6     # <- SIOYEK_QT6 se queda (ver §1.1)
INCLUDES = -I. -Ipdf_viewer -Ipdf_viewer/synctex -Ifzf \
           $(shell pkg-config --cflags sdl2 epoxy freetype2 mupdf sqlite3)
LIBS     = -lSDL2 -lepoxy -lfreetype -lsqlite3 \
           $(shell pkg-config --libs --static mupdf) \
           -lpthread -lz -lm
```

Compila **22 `.cpp` + 3 `.c`**. Ese es el conjunto real de fuentes del porte; todo lo
que esté en `CMakeLists.txt` y no aparezca ahí, sobra.

Cambios concretos:

1. Borrar el bloque Qt: `CMAKE_AUTOMOC/AUTORCC/AUTOUIC`, ambos `find_package(Qt*)`,
   `qt_standard_project_setup()` y cualquier `qt_*`.
2. `qt_add_executable(...)` → `add_executable(sioyek ...)`.
3. `find_package`/`pkg_check_modules` de `SDL2`, `Epoxy`, `Freetype`, `SQLite3`,
   `ZLIB` y MuPDF. Ojo: MuPDF puede no traer config de CMake — usa
   `pkg_check_modules(MUPDF REQUIRED mupdf)`.
4. `target_link_libraries(sioyek PRIVATE ...)` con las mismas libs del Makefile.
5. Quitar `resources.qrc` del listado (era para `AUTORCC`); resolver iconos/recursos
   como lo haga el porte.
6. Quitar `pdf_viewer/touchui/*` del listado de fuentes (la Fase 1 del roadmap pedía
   desactivarlo, y el Makefile ya no los compila).
7. **Mantener la definición de `SIOYEK_QT6`.** No es opcional: selecciona la capa de
   compatibilidad. Si el CMake no la define, `compat.h` la define igualmente, pero
   déjala explícita para que quede documentada.

### 4.2 Resolver la dependencia de MuPDF

El binario pide `libmupdf.so.27.2` y no la encuentra. Decide y documenta:

- Enlazar dinámicamente contra la `libmupdf` del sistema (`pkg-config --libs mupdf`), o
- Empaquetarla (que es lo que espera el PKGBUILD con `depends=(libmupdf)`).

Verifica que la versión disponible expone los símbolos que usa el porte — el Makefile
usa `pkg-config --libs --static mupdf`, señal de que hubo problemas de enlazado antes.

### 4.3 Actualizar el `PKGBUILD`

En `sioyek-git/PKGBUILD`: quitar `qt6-speech`, `qt6-declarative`, `qt6-svg`,
`qt6-3d`, `qt6-wayland`; añadir `sdl2`, `epoxy`, `freetype2`, `libmupdf`, `sqlite` y
lo que exija el enlazado final. Ajustar `makedepends`. Regenerar `.SRCINFO`.

### 4.4 Verificación (no la declares sin ejecutarla)

1. **Build limpio desde cero**, por las dos vías:
   ```bash
   cd sioyek && make clean && make
   cmake -B build && cmake --build build
   ```
2. **Sin Qt:** `ldd sioyek/sioyek | grep -i qt` → vacío.
3. **Arranca y es usable:** abre un PDF real; comprueba barra de estado, scroll,
   búsqueda y atajos modales contra las prestaciones de §1 del roadmap.
4. **Caso académico:** marcadores en SQLite, SyncTeX, portales.
5. **`makepkg`** produce un `.pkg.tar.zst` que instala y ejecuta.
6. Reporta qué se verificó y qué no. Si algo no se pudo probar, dilo explícitamente.

---

## 5. Referencias

| Ruta | Qué es |
|---|---|
| `TAREA.md` | El encargo original |
| `docs/README.md` | Índice de los 6 planes de porteo |
| `docs/01..06_*.md` | Auditoría de Qt + plan de porteo por área |
| `docs/07_PLAN_MAESTRO_DE_PORTEO_Y_ROADMAP.md` | **Las 5 fases y sus criterios de aceptación** |
| `sioyek/pdf_viewer/compat.h` | La emulación de Qt — **el corazón del porte** |
| `sioyek/pdf_viewer/simple_json.h` | Reemplazo de QJsonDocument |
| `sioyek/Makefile` | La receta de build que funciona |
| `sioyek-sinqt.diff` | 255 KB — todo el porte en un diff (6-sep) |
| `sioyek/pdf_viewer/platform/sdl_window.{cpp,h}` | Capa de ventana nueva (Fase 2) |
| `sioyek-git/PKGBUILD` | AUR de referencia, sin actualizar |
| `/usr/bin/sioyek` | El original con Qt, para comparar comportamiento |

Contexto histórico: la sesión fue la de Antigravity
`696d854a-5b48-4aa1-b810-a73435784c90`. Su transcripción está en
`~/AI-DEV/AI-chats/gemini/antigravity-cli/brain/696d854a-.../logs/transcript_full.jsonl`
y es consultable con el visor de chats, por si hay que reconstruir una decisión.

---

## 6. Advertencias

- **El porte ya funciona.** El riesgo real de esta sesión es "arreglar" código que no
  está roto. Cambia el build system, no la lógica, salvo que la verificación demuestre
  un fallo.
- **No toques `compat.h` ni los bloques `#ifdef SIOYEK_QT6`.** Son la arquitectura del
  porte, no deuda técnica (ver §1.1). Si te tienta "limpiar Qt" de ahí, entiende
  primero por qué está.
- **`main_widget.cpp` tiene 12.099 líneas.** Es el fichero grande; trátalo con cuidado.
- **No borres `sioyek-sinqt.diff` ni `docs/`.** Son el respaldo del trabajo y la
  justificación de las decisiones de diseño.
- Si el CMakeLists migrado no compila, **no lo fuerces**: compara con el Makefile, que
  sí compila, y ajusta hasta que ambos produzcan lo mismo.

---

## 7. Entregable esperado

1. `CMakeLists.txt` migrado, que construye sin Qt.
2. `PKGBUILD` actualizado + `.SRCINFO`.
3. El binario arrancando (dependencia de MuPDF resuelta).
4. Un `.pkg.tar.zst` que instala y funciona.
5. Un párrafo en `docs/07_PLAN_MAESTRO...` marcando la Fase 5 como completada, con lo
   que se verificó y lo que no.
