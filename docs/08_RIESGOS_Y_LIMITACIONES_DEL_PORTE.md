# Riesgos, limitaciones y funciones no soportadas del porte sin Qt

**Fecha:** 28 de septiembre de 2026
**Ámbito:** estado del porte `sioyek-sin-qt` tras cerrar la Fase 5
**Documentos relacionados:** `07_PLAN_MAESTRO_DE_PORTEO_Y_ROADMAP.md` §7

---

## 0. Cómo leer este documento

Los hallazgos están separados por **nivel de confianza**, y esa separación importa:

- **§1 — Verificado.** Comprobado por mí en esta sesión, con la evidencia indicada (repro de compilación, lectura del código, o ejecución real).
- **§2 — Análisis estático.** Proviene de un barrido del shim `compat.h` que no he verificado caso por caso. El patrón general está confirmado (los puntos de §1 lo demuestran), pero **cada afirmación concreta de §2 debería confirmarse antes de actuar sobre ella**.
- **§3 — No verificado.** Funcionalidad que no se pudo probar. No se afirma que falle: se afirma que no se sabe.
- **§4 — Riesgos de empaquetado y distribución.** Derivados del trabajo de la Fase 5.

El criterio de éxito de la Fase 5 (compilar sin Qt y empaquetar) **se cumple**. Nada de lo que sigue invalida eso: son limitaciones del porte como aplicación, no del empaquetado.

---

## 1. Verificado en esta sesión

### 1.1 Ningún `QTimer` dispara su callback — **crítico**

`QTimer::timeout` está declarado como dato estático `static inline void* timeout = nullptr;` (`compat.h:894`), así que `&QTimer::timeout` es `void**`, convertible implícitamente a `void*`.

En una llamada como `connect(timer, &QTimer::timeout, this, lambda)` compiten dos sobrecargas:

| Candidato | 4º parámetro | Conversión requerida |
|---|---|---|
| Genérico `connect(T*, void*, R*, Func)` | `Func` deducido = tipo del lambda | **ninguna (coincidencia exacta)** |
| Específico `connect(QTimer*, void*, R*, std::function<void()>)` | `std::function<void()>` | definida por el usuario (lambda → `std::function`) |

Gana el genérico, que **devuelve 1 sin registrar nada**. El específico —el único que asigna `timer->callback`— es inalcanzable desde estos puntos de llamada.

**Verificado con un repro mínimo aislado** (dos sobrecargas equivalentes + la llamada real), que imprime:

```
ELEGIDO: generico (no-op)
```

**Consecuencia:** el bucle SDL sí bombea los temporizadores (`QTimer::process_all_timers()` en `OpenWithApplication.cpp:298`), pero como `callback` nunca se asigna, no hay nada que bombear. Quedan inertes:

- `validation_interval_timer`: persistencia periódica (`PERSISTANCE_PERIOD`), `PERIODIC_COMMANDS` y validación periódica de UI.
- `GenericWaitCommand` (comando de espera; su `is_ready` nunca avanza).

### 1.2 `QString::arg()` no sustituye nada

`compat.h:220-223`:

```cpp
template<typename T, typename... Args>
QString arg(T&& first, Args&&... rest) const { return *this; }
```

Devuelve la cadena intacta en lugar de sustituir `%1..%n`.

**Efecto concreto:** `auto.config`, que se escribe al cerrar la aplicación, queda con líneas literales como `main_window_size %1 %2`. Al reabrir, el parser numérico falla y el valor cae a **0**. Afecta también al comando de inverse search (los `%1 %2 %3` llegan tal cual al editor) y al nombre del fichero de caché de papers.

### 1.3 Todo el dibujado de `QPainter` es invisible

`compat.h:2015-2050`: `drawText`, `drawRect`, `fillRect`, `drawLine`, `drawPixmap`, `drawImage`, `save`, `restore`, `setPen`, `setFont`… **todos con cuerpo vacío**.

Esto está en el camino de render vivo: `paintGL()` construye un `QPainter` y dibuja overlays con él. Las llamadas GL directas intercaladas sí funcionan —por eso se ven las páginas y el PDF renderiza correctamente—, pero todo lo pintado vía `painter->` desaparece: mensajes de ayuda, rectángulos y descripciones de bookmarks, resaltado de tags de palabras, números de enlace, portales e iconos.

### 1.4 `QProcess::startDetached` finge lanzar el proceso

`compat.h:1906-1908`: `return true;` sin lanzar nada.

**Efecto concreto:** el **inverse search** (Ctrl+click para saltar al editor) nunca abre el editor. Nota: el resto de aperturas externas sí funcionan, porque usan `run_command()` de `utils.cpp:1073`, que es real; es solo esta ruta la que no se portó.

### 1.5 `QFileDialog` — todos los diálogos de fichero devuelven vacío

`compat.h:2540-2549`: `getExistingDirectory`, `getOpenFileName`, `getSaveFileName` devuelven `QString()` vacío; `exec()` devuelve `false`; `selectedFiles()` vacío.

**Efecto concreto:** todo comando que pida un fichero o carpeta (abrir documento por diálogo, importar/exportar configuración, importar/exportar de base de datos, guardar config) **no hace nada y deja el comando pendiente**.

### 1.6 Copiar imágenes al portapapeles no funciona

`QClipboard::setPixmap` es un no-op (`compat.h:1043`). El comando de copiar captura al portapapeles no copia nada.

**Matiz importante:** el portapapeles de **texto sí funciona** — `QClipboard::text/setText` usan `SDL_GetClipboardText`/`SDL_SetClipboardText` (`compat.h:1034-1042`).

### 1.7 No existe barra de estado

Ya documentado en `07_...md` §7.3, se repite aquí por ser limitación de usuario: `main_widget.cpp` la dibuja por la ruta `status_label` (`QLabel`), cuyo `setText` en el shim solo almacena la cadena sin pintar. La clase `StatusBar` de `status_bar.cpp`, que sí sabe renderizar mediante `TextRenderer`, **no se instancia desde ningún sitio**: ambos ficheros son código muerto.

### 1.8 `RawPixmap`: dos stubs en `book.h`

```cpp
template<typename RectT> RawPixmap copy(const RectT& r) const { return *this; }   // ignora el rect
template<typename StringT> bool save(const StringT& path) const { return true; }  // finge guardar
```

El primero no recorta: copiar una región devuelve la imagen completa. El segundo miente: las capturas de pantalla y `screenshot`/`framebuffer_screenshot` informan de éxito sin escribir fichero.

### 1.9 El modo táctil es configurable pero su UI no existe

`TOUCH_MODE` vale `false` por defecto en escritorio (`config.cpp:42-46`, bajo `#ifdef SIOYEK_MOBILE`), así que **no rompe nada de serie**. Pero está expuesto al usuario como `touch_mode` en `prefs.config` (`config.cpp:1025`), y los 19 ficheros de `touchui/` no se compilan. Activarlo lleva a rutas cuyo UI no está construido.

---

## 2. Análisis estático (patrón confirmado, casos concretos sin verificar uno a uno)

El shim contiene **más de 350 métodos con cuerpo trivial** (vacío, o `return {}` / `return QString()`), según `grep -cE "\{\s*\}|return \{\};|return QString\(\);" compat.h`. Los siguientes son los que, según el análisis, afectan a funcionalidad de usuario. **Consistente con §1, pero conviene confirmar cada uno antes de actuar.**

### 2.1 `connect` con señales `void*` — silenciosamente no conecta (sistémico)

Mismo mecanismo que §1.1, pero afectando a muchas más señales declaradas como `void*`: `QLineEdit::textEdited` (escritura en barra de comandos), `QListView::clicked/activated` (selección en ventanas de lista), `QFileSystemWatcher::fileChanged`, `QNetworkAccessManager::finished`, `QAction::triggered`, `QColorDialog::colorSelected`…

### 2.2 `QMetaObject::invokeMethod` no invoca — posible cuelgue

Ambas sobrecargas devuelven `true` sin llamar nada. Varios métodos envuelven trabajo en `invokeMethod(...)` y luego esperan con `while (!is_done) sleep(...)`. Si `is_done` nunca se pone, **es un bucle infinito**. Hoy se dice que son inalcanzables, pero es una bomba de relojería.

### 2.3 Red: `QNetworkAccessManager` completo vacío

`get/head/post` devuelven respuestas vacías; combinado con 2.1, ninguna petición HTTP se hace ni se completa. Afecta a descarga de papers, búsqueda de papers y comprobación de actualizaciones.

### 2.4 `QFileSystemWatcher` no vigila — sin recarga en caliente de config

`addPath`/`addPaths`/`removePath` vacíos. Editar `prefs_user.config` o `keys_user.config` con Sioyek abierto no recarga.

### 2.5 `QColorDialog` devuelve el color inicial

El usuario cree elegir un color y no cambia nada.

### 2.6 `QJSEngine` / `QJSValue` inertes — API de scripting muerta

Toda la extensión JavaScript (`$command` de los scripts de usuario) es código muerto.

### 2.7 Modelos de items: 0 filas siempre

`QAbstractItemModel::rowCount` → 0; `create_table_model(...)` descarta los datos y devuelve modelo vacío; `QStandardItemModel` no sobreescribe `rowCount`; `QItemSelectionModel` devuelve selecciones vacías.

**Consecuencia:** las ventanas de TOC, búsqueda de texto, lista de comandos, bookmarks y highlights están construidas pero **sin datos**. La multiselección y el borrado de seleccionados tampoco funcionan.

### 2.8 `QDir::entryInfoList` vacío — escaneo de directorios muerto

La indexación de papers por escaneo de directorio (`BOOK_SCAN_PATH`) no encuentra ficheros nunca.

### 2.9 `QDateTime` con timestamps constantes — `undo` de trazos incorrecto

`toString()` devuelve siempre la misma cadena. Como `Document::undo_freehand_drawing` compara esos valores, **el "deshacer" borra el trazo de la primera página en orden de mapa, no el último dibujado**, cuando hay trazos en varias páginas.

### 2.10 `QFile`: éxito falso en escritura

`QFile::open(WriteOnly)` devuelve `true` sin abrir nada (solo el modo lectura abre de verdad). Las escrituras posteriores fallan en silencio.

### 2.11 Geometría de ventanas no persistida

`saveGeometry()` devuelve vacío y `restoreGeometry()` devuelve `true` sin hacer nada. Se recuperan las pestañas, nunca la posición ni el tamaño.

### 2.12 HiDPI y tamaño de pantalla fijos

`devicePixelRatio()` → 1.0 siempre; `QScreen::geometry()` → 1920×1080 siempre. En pantallas HiDPI o de otra resolución, posiciones y escalas incorrectas.

### 2.13 Tema del sistema: siempre claro

`QStyleHints::colorScheme()` devuelve siempre `Light`, así que con `USE_SYSTEM_THEME` se fuerza el tema claro ignorando el modo oscuro del escritorio.

### 2.14 `QCommandLineParser` cambia la semántica de la CLI

`parse()` asume que toda opción consume el siguiente argumento si no empieza por `-`. Así, `sioyek --new-window paper.pdf` guarda `paper.pdf` como valor de `--new-window` y deja la lista de posicionales vacía → **no abre el fichero**. `--help` y `--version` no imprimen nada.

### 2.15 `QObject::deleteLater()` borra inmediatamente

`virtual void deleteLater() { delete this; }`. Los selectores se borran con `deleteLater()` mientras siguen referenciados por `current_widget_stack`: **riesgo de use-after-free**.

### 2.16 Título de ventana no propagado

`QWidget::setWindowTitle` solo guarda la cadena; `SdlWindow::set_title` nunca se llama, así que la barra de título no muestra el documento.

### 2.17 Voz (TTS) inerte

`QTextToSpeech` no existe en el shim y la rama que la usaría está bajo `#if QT_VERSION >= 6.6.0`, que el shim define como 6.6.0 y por tanto **no se compila**. Se sustituye por `NullTextToSpeechHandler`, con todos los métodos vacíos: leer en voz alta y el resaltado palabra a palabra no funcionan.

---

## 3. No verificado (no se afirma que falle)

| Área | Estado |
|---|---|
| **Uso interactivo** | Bajo Xvfb con renderizado software, `gg` y `:` produjeron cambios pero `j`, `Page_Down`, `t` y la rueda del ratón no, de forma reproducible. El proceso estaba sano (durmiendo en `poll()`), así que no es un cuelgue. **No pude caracterizarlo como bug**: hay que probarlo en una sesión gráfica real. |
| **SyncTeX** | No ejercitado. |
| **Marcadores y resaltados en SQLite** | No ejercitados (y ver §2.7 sobre los modelos de items). |
| **Rendimiento y memoria** | No medidos. El punto 3 de la Fase 5 queda sin hacer. |
| **HiDPI** | No probado en pantalla real. |
| **Wayland** | Probado solo bajo X11 (Xvfb). SDL2 lo soportaría, sin verificar. |
| **Instalación real del paquete** | Verificado **extrayendo** el paquete y ejecutando el binario, no instalándolo con `pacman -U`. |

---

## 4. Riesgos de empaquetado y distribución

1. **El paquete no está instalado.** Se verificó extrayéndolo. Instalarlo reemplazaría tu `sioyek-git` actual (roto por el mismo `libmupdf.so.27.2`), del que es versión superior.
2. **El porte sigue sin commitear.** El `PKGBUILD` construye desde un tarball local (`sioyek-sin-qt.tar.gz`, 3,7 MB) que hay que **regenerar a mano cada vez que cambie el código**, y cuyo `sha256` hay que actualizar en el `PKGBUILD`. Es frágil: es fácil empaquetar código que ya no es el actual. Commitear la rama `sdl2-sin-qt` permitiría `source=("git+file://…")` y eliminaría el problema.
3. **Ubicación de datos: sin cambios reales.** `LINUX_STANDARD_PATHS` hace que configuración y datos se lean de `/etc/sioyek` y `/usr/share/sioyek`, y las bases de datos de `~/.local/share/sioyek/`. Conviene saber que **el Sioyek con Qt ya usaba exactamente esas rutas** (el `standard-path-mupdf-build.patch` del AUR añadía `LINUX_STANDARD_PATHS` a su build), de modo que los datos de usuario no se mueven: el mismo `~/.local/share/sioyek/shared.db` que usaba la versión con Qt es el que lee el porte.

   Lo único que queda obsoleto son los `sioyek/*.db` del árbol de desarrollo (`local.db`, `shared.db`, `test.db`), que el build del `Makefile` usaba antes de definir `LINUX_STANDARD_PATHS`. No se han borrado; simplemente ya no se leen.
4. **El build debe ser serial.** Con 3,7 GB de RAM y sin swap, compilar en paralelo mata el proceso por OOM (`main_widget.cpp` necesita varios GB por unidad). Está fijado como `-j1` en el `PKGBUILD`.
5. **`pkgver` es estático.** El paquete se llama `-git` pero no construye desde un VCS: la versión `2.0.0.r1158.gd0b2c191` es una instantánea, no se recalcula. Si se commitea el porte, conviene pasar a `source=("git+…")` con función `pkgver()`.
6. **`sioyek-git` es también el nombre del paquete del AUR.** Al usar el mismo nombre con `provides`/`conflicts`, instalarlo sustituye el paquete oficial. Es intencionado, pero conviene tenerlo presente.

---

## 5. Orden de arreglo sugerido

Por relación impacto/coste, de mejor a peor:

1. **`connect` + `QTimer` (§1.1, §2.1).** Es la causa raíz común: desbloquea temporizadores, red, watcher y buena parte de la UI. Requiere que las señales `void*` dejen de serlo o que las sobrecargas específicas sean preferibles.
2. **`QString::arg` (§1.2).** Arreglo barato; corrompe `auto.config` y el inverse search.
3. **`QPainter` vacío (§1.3).** Es el que más se ve: sin él no hay overlays ni barra de estado.
4. **`RawPixmap::copy`/`save` y `QClipboard::setPixmap` (§1.6, §1.8).** Stubs que mienten; arreglo localizado.
5. **`QFileDialog`, `QProcess::startDetached`, `QFileSystemWatcher` (§1.4, §1.5, §2.4).** Funciones concretas de usuario.
6. **Modelos de items (§2.7).** Lo más costoso: es reescribir la capa de selectores, y es justo lo que la Fase 4 del roadmap decía haber hecho.

Nótese que **5 de los 6 primeros puntos son `compat.h`**: el shim resolvió la compilación, pero una parte apreciable de sus métodos quedó como firma sin implementación. Eso no se detectó antes porque solo se comprobaba que el proyecto compilara, no que las funciones hicieran algo.

---

## 6. Metodología

- §1: lectura directa del código citado, más un repro de compilación aislado para §1.1 y ejecución real del binario para §1.7.
- §2: barrido del shim por líneas y `grep` de cada API en los `.cpp` del proyecto. No modificado ningún fichero.
- §3 y §4: resultados de la sesión de verificación de la Fase 5.

Las líneas citadas corresponden al estado del árbol en la fecha del documento y pueden desplazarse si el fichero cambia.

---

## 7. Actualización de auditoría y correcciones verificadas (10 de diciembre de 2026)

Una segunda auditoría de flujo vivo (`OpenWithApplication.cpp` ↔ `compat.h` ↔ `main_widget.cpp`) encontró **4 causas raíz adicionales** que explicaban los fallos interactivos observados en §3 y el reporte original de refresco de ventana, y las corrigió en commits atómicos verificados con sondas C++20 aisladas + compilación completa `cmake --build build -j1` (0 errores, 0 librerías Qt, enlazado contra `libmupdf.so.28.5`):

| Problema | Causa raíz verificada | Estado tras fixes (10-dic-2026) |
| :--- | :--- | :--- |
| **Atajos de teclado tragados (§3)** | `QWidget::hide()` era no-op e `isVisible()` devolvía `true` siempre; `OpenWithApplication` creía que `text_command_line_edit_container` estaba abierto y tragaba toda tecla imprimible. Además `hasFocus()` era siempre `false` (mataba scroll suave) y `update()` no marcaba repintado tras `validate_render()`. | ✅ **Resuelto** (`e2f3419e`): estado real `visible`, `focused` (con `SDL_WINDOWEVENT_FOCUS_*`) y `needs_repaint` en `QWidget` + repintado en el loop SDL. |
| **`QTimer::timeout` inerte (§1.1) y refresco asíncrono** | `QTimer::timeout` era `void*` y perdía resolución de sobrecargas frente al fallback genérico. `invalidate_render()` desde el hilo de MuPDF tampoco despertaba a `SDL_WaitEventTimeout`. | ✅ **Resuelto** (`ff804744`): señal tipada `QTimer::TimeoutSignal` + `connect` templado para lambdas y métodos + `SDL_PushEvent(SDL_USEREVENT)` en `invalidate_render()`. |
| **Rueda del ratón y modificadores (§3)** | `QPointingDevice::pointerType()` devolvía `PointerType::Finger` (touchpad) y `QGuiApplication::queryKeyboardModifiers()` devolvía siempre `0`; `QMouseEvent` no recibía botones ni modificadores. | ✅ **Resuelto** (`5fec2036`): `PointerType::Generic`, `SDL_GetModState()` real y propagación de botones/modificadores a `QMouseEvent` y `QWheelEvent`. |
| **`QString::arg()` (§1.2) y `deleteLater()` UAF (§2.15)** | `arg()` devolvía `*this` sin sustituir `%1..%n` (corrompía `auto.config` e inverse search); `deleteLater()` hacía `delete this` inmediato. | ✅ **Resuelto** (`0188f872`): sustitución `%1..%99` encadenada y variádica + colas diferidas deduplicadas (`process_deferred_deletes()`) drenadas al final de cada tick SDL. |
| **IPC `RunGuard` muerto y título de ventana (§2.16)** | `RunGuard::poll_events()` no se invocaba desde ningún sitio y `setWindowTitle()` no llamaba a `SdlWindow::set_title()`. | ✅ **Resuelto** (`79575c2e`): `RunGuard*` inyectado desde `main.cpp`, bombeado en `OpenWithApplication::exec()`, y propagación reactiva del título de ventana. |
| **Barra de estado y entrada de comandos (§1.7)** | `StatusBar` y `TextRenderer` eran código muerto; además `TextRenderer::get_glyph()` desvinculaba `GL_TEXTURE_2D` a mitad de `draw_text()` y solo buscaba fuentes que no existían en Arch actual. | ✅ **Resuelto** (`29ba2588`): preservación de estado GL en `get_glyph()`, descubrimiento de fuentes (`Adwaita`, `Noto`, fallback `/usr/share/fonts`), y renderizado real de barra de estado inferior + barra de comandos superior en cada frame. |

### Segunda tanda de fixes — Bloques A y B (10 de diciembre de 2026)

Se cerraron también los hallazgos de la segunda auditoría (compilado limpio `cmake --build build -j1` en 5m45s, 0 errores, 0 librerías Qt):

| Área | Commit | Qué se implementó |
| :--- | :--- | :--- |
| **Persistencia al cerrar** | `b4a9ca2c` | `MainWidget::closeEvent()` invocado al salir del loop SDL (`SDL_QUIT` / `SDL_WINDOWEVENT_CLOSE`) para guardar posición y `auto.config`. |
| **CLI (`QCommandLineParser`) (§2.14)** | `cb9a8339` | Respeto de aridad de opciones (`takes_value()`), separador `--` y salida real de `--help`/`-h`. |
| **I/O, `QDir`, `QDateTime`, regex, `singleShot` (§2.8–§2.10)** | `7fb9969f` | Flags `QFile::open()`, escritura incremental sin truncado, resolución de `:/data/*.json` (+ `PKGBUILD`), `QDir::entryInfoList()`/`mkpath()`, `QDateTime` ISO-8601 real, `QString::split(regex)` con `<regex.h>` POSIX y `QTimer::singleShot` asíncrono. |
| **OS: `QProcess`, `inotify`, `RawPixmap`, clipboard, `QFileDialog` (§1.4–§1.6, §1.8, §2.4)** | `552e0282`, `f9ce3c8b` | `QProcess::startDetached()` vía double-fork POSIX, `QFileSystemWatcher` con `inotify(7)` bombeado en el loop SDL, recorte y escritura PNG real en `RawPixmap` vía `zlib`, portapapeles de imágenes vía `wl-copy`/`xclip` y `QFileDialog` vía `zenity`/`kdialog`. |
| **Overlays `QPainter` + HiDPI (§1.3, §2.12)** | `1846252b` | `QPainterBackend` sobre `TextRenderer` (pila `save`/`restore`, `fillRect`, `drawRect`, `drawLine`, `drawText` simple/multilínea, `QFontMetrics` real, preservación de estado OpenGL y escala HiDPI). |
| **Modelos y selectores modales (§2.7)** | `941744c8` | `QStandardItem`, `QStandardItemModel`, `create_table_model()`, `QStringListModel`, `QSortFilterProxyModel` (filtrado recursivo en árboles + ordenación fuzzy + `mapToSource`), `QItemSelectionModel`, `QWidget::parentWidget()` real y overlay modal OpenGL/FreeType2 con navegación por teclado para `:` / `t` / `b` / `o` / `g` / `m`. |

### Tercera tanda — Tier 1, Tier 2 y Tier 3 (10 de diciembre de 2026)

Una prueba viva bajo `Xvfb` + `xdotool` expuso un `SIGSEGV` real al abrir la Tabla de Contenidos (`t`), causado por `Document::get_toc_model() { return nullptr; }`. Se cerró toda la brecha de estabilidad, internacionalización, renderizado, red y tests automatizados:

| Área | Commit(s) | Verificación |
| :--- | :--- | :--- |
| **Crash TOC (`t`), data race, proxy OOB y `invokeMethod`** | `9b1aa819`, `5b2131e2` | Restaurado `get_model_from_toc()` + `Document::get_toc_model()`, `std::atomic<bool> async_render_invalidated`, bounds checks en `MySortFilterProxyModel` y cola thread-safe en `QMetaObject::invokeMethod()`. |
| **`fontconfig` Unicode, reset atlas, `drawPixmap`, `QProcess` pipe y `libcurl`** | `f83a5103` | Fallback de fuentes Unicode por codepoint vía `fontconfig`, reset automático del atlas, `QPainter::drawPixmap`/`drawImage`, `pipe2(..., O_CLOEXEC)` en `QProcess::startDetached()` y `QNetworkAccessManager` asíncrono sobre `libcurl` (`http_client.cpp`). |
| **`SDL_TEXTINPUT` i18n, mouse en selectores, hints y multi-ventana SDL** | `17c6f538` | Soporte de layouts no-US (`es`/`latam`, tildes, `ñ`), click/rueda en selectores modales, popup `command_hints_label` y gestión dinámica de múltiples ventanas SDL sincronizadas con `windows`. |
| **Modularidad del shim + Suite `CTest` y E2E en `Xvfb`** | `7d47f2d5`, `7bfa2419`, `0e2bd62a` | Stubs de Android/QML aislados en `compat_touch_stubs.h`; `ctest --test-dir build` ejecuta `compat_unit` (Passed) + `e2e_xvfb` (Passed: 0 Qt, `--help`, `Down`, TOC `t`, `:` + filtro `zoom`, hints `g`, cierre limpio y `auto.config` sin `%1`/`%2`). |

### Limitaciones voluntariamente fuera de alcance
- **Scripting JS (`QJSEngine`, §2.6)** y **TTS (`QTextToSpeech`, §2.17)**: deshabilitados a propósito para mantener el binario libre de motores JS/voz pesados.
- **Modo táctil móvil (`touchui/`)**: aislado fuera del build de escritorio (`compat_touch_stubs.h`).
