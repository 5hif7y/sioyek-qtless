# Integración de Sistema, Servicios y Utilidades en Sioyek

**Fecha:** 4 de Septiembre de 2026  
**Proyecto:** Desacople de Qt6 en Sioyek (`sioyek-sin-qt`)  
**Archivos Auditados:**
- `pdf_viewer/checksum.h` y `checksum.cpp` (Líneas 1–78)
- `pdf_viewer/path.h` y `path.cpp` (Líneas 1–147)
- `pdf_viewer/config.h` y `config.cpp` (Líneas 1–100, 1000–1080)
- `pdf_viewer/utils.h` y `utils.cpp` (Líneas 15–45, 260–280, 2090–2130, 4290–4350)
- `pdf_viewer/database.cpp` (Líneas 10–25, 450–520)
- `pdf_viewer/main_widget.cpp` (Líneas 7715–7780, 8250–8290, 12040–12085)

---

## 1. Diagnóstico de los Servicios Auxiliares

Además de la ventana y los controles de interfaz gráfica, Sioyek emplea diversas APIs de conveniencia de **`QtCore`**, **`QtGui`**, **`QtNetwork`** y **`QtTextToSpeech`** para comunicarse con el entorno del sistema operativo.

Estas utilidades no forman parte del motor principal de visualización ni de la algoritmia de documentos. Sin embargo, su dispersión a lo largo del código introduce dependencias secundarias en casi todos los módulos.

En este documento se audita detalladamente cada uno de estos servicios y se define su sustitución limpia mediante **estándares modernos de C++20**, **APIs POSIX directas** y **bibliotecas del sistema ya existentes en Linux / Arch Linux**.

---

## 2. Auditoría y Reemplazo por Subsistema

### 2.1. Portapapeles (*Clipboard*)
- **Uso actual (`utils.cpp:261-275`):**
  ```cpp
  void copy_to_clipboard(const std::wstring& text, bool selection) {
      auto clipboard = QGuiApplication::clipboard();
      QString qtext = QString::fromStdWString(text);
      clipboard->setText(qtext);
      if (selection) {
          clipboard->setText(qtext, QClipboard::Selection); // X11 PRIMARY selection
      }
  }
  ```
- **Problema:** Requiere inicializar la maquinaria de `QGuiApplication`.
- **Solución No-Qt:**
  - **Nivel X11 Nativo:** Gestionar los átomos `CLIPBOARD` y `XA_PRIMARY` mediante `XSetSelectionOwner`. Al recibir el evento `SelectionRequest`, transferir el texto UTF-8 con `XChangeProperty` y enviar `SelectionNotify`.
  - **Nivel CLI de Respaldo (*Fall-through*):** Si se ejecuta bajo Wayland o para simplificar la integración, invocar utilidades estándar del sistema: `wl-copy` si `$WAYLAND_DISPLAY` está presente, o `xclip` / `xsel` mediante `popen()`.

---

### 2.2. Hashing Criptográfico de Documentos (*Checksums*)
- **Uso actual (`checksum.h:10`, `checksum.cpp:5-29`):**
  Utiliza `QCryptographicHash` para calcular el hash MD5 (o SHA256) de cada archivo PDF con el fin de asociar marcadores, notas y portales a través de sesiones y rutas distintas.
  ```cpp
  QCryptographicHash hash(hash_algorithm);
  // Lectura en bloques de 10 KB con QFile...
  return QString(hash.result().toHex()).toStdString();
  ```
- **Problema:** Enlaza innecesariamente con el subsistema criptográfico de `QtCore`.
- **Solución No-Qt:**  
  Sioyek **ya enlaza obligatoriamente con `libmupdf`**, y el encabezado público `<mupdf/fitz.h>` incluye implementaciones nativas de alta velocidad en C puro:
  - `fz_md5` (`fz_md5_init`, `fz_md5_update`, `fz_md5_final`).
  - `fz_sha256` (`fz_sha256_init`, `fz_sha256_update`, `fz_sha256_final`).
  - La sustitución es un cambio directo de 20 líneas en `checksum.cpp` leyendo mediante `std::ifstream` binario y llamando a `fz_md5`. **Cero dependencias externas adicionales.**

---

### 2.3. Sistema de Archivos, Rutas y Directorios XDG
- **Uso actual (`path.cpp`, `config.cpp`, `main.cpp`):**
  - Manipulación de rutas: `QDir`, `QFileInfo`, `QDir::separator()`.
  - Comprobación de existencia: `info.exists()`, `QFile::exists()`.
  - Creación de carpetas: `QDir().mkpath(...)`.
  - Rutas estándar: `QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)`.
- **Problema:** Uso anacrónico de clases de Qt previas a la estandarización de C++17.
- **Solución No-Qt:**
  - Migración completa a **`std::filesystem::path`** (C++20).
  - Comprobaciones y operaciones: `std::filesystem::exists()`, `std::filesystem::create_directories()`, `std::filesystem::canonical()`.
  - Estándar de Rutas XDG en Linux:
    - Configuración: `$XDG_CONFIG_HOME/sioyek` (por defecto `~/.config/sioyek`).
    - Datos / Base de datos: `$XDG_DATA_HOME/sioyek` (por defecto `~/.local/share/sioyek`).
    - Cache: `$XDG_CACHE_HOME/sioyek` (por defecto `~/.cache/sioyek`).
    - Se resuelve con una pequeña función de 15 líneas que consulta `getenv()`.

---

### 2.4. Ejecución de Procesos Externos y Búsqueda Inversa
- **Uso actual (`utils.cpp:1800-1850`):**
  Sioyek lanza comandos configurados por el usuario (extensiones de usuario, scripts Python, o sincronización inversa de SyncTeX hacia editores como `vim`, `gvim`, `emacs` o `code`):
  ```cpp
  QProcess process;
  process.startDetached(program, arguments);
  ```
- **Solución No-Qt:**
  - Llamadas POSIX canónicas: `fork()` y `execvp()` (o `posix_spawnp()` con flags `POSIX_SPAWN_SETSID`).
  - Totalmente no bloqueante, ultraligero y sin intermediarios.

---

### 2.5. Apertura de URLs y Enlaces Web
- **Uso actual (`utils.cpp:2110-2130`):**
  Al hacer clic sobre un enlace web en un PDF (ej. un DOI o enlace HTTP), se invoca `QDesktopServices::openUrl(QUrl(url));`.
- **Solución No-Qt:**
  - En Linux de escritorio, el estándar universal es ejecutar `xdg-open "<url>"`.
  - Se lanza mediante la misma función auxiliar de `fork()` / `execvp()` desarrollada para procesos externos.

---

### 2.6. Descargador de Artículos Académicos (*Paper Downloader*)
- **Uso actual (`main_widget.cpp:7715-7780, 8250-8290`):**
  Sioyek incluye una función para descargar PDFs automáticamente desde URLs (Google Scholar, arXiv, DOI) utilizando `QNetworkAccessManager`, `QNetworkRequest` y `QNetworkReply`.
- **Solución No-Qt:**
  - **Opción A (Recomendada y modular):** Delegar la descarga en un script auxiliar liviano en Python o bash invocando `curl` o `wget`. Sioyek ya tiene soporte maduro para extensiones y scripts externos.
  - **Opción B (Integrada en C++):** Enlazar con `libcurl` (estándar presente en prácticamente todas las instalaciones de Linux).

---

### 2.7. Texto a Voz (*Text-to-Speech*)
- **Uso actual (`utils.cpp:4290-4350`):**
  La clase `TextToSpeechHandler` encapsula `QTextToSpeech` para leer párrafos del documento en voz alta.
- **Solución No-Qt:**
  - En Linux, `QTextToSpeech` utiliza por debajo **Speech Dispatcher** (`speech-dispatcher`).
  - Se puede interactuar directamente con `libspeechd` (la API nativa en C de Speech Dispatcher) o invocar el comando de línea `spd-say "texto"` en segundo plano.
  - El soporte TTS debe aislarse bajo una bandera opcional (`SIOYEK_ENABLE_TTS`) para no forzar la dependencia en compilaciones mínimas.

---

### 2.8. Tipos de Datos y Serialización JSON / UUID
- **Uso actual en base de datos y configuración (`database.cpp`, `main_widget.cpp`):**
  - JSON: `<qjsondocument.h>`, `<qjsonobject.h>`, `<qjsonarray.h>` (utilizado para importar y exportar configuraciones, anotaciones y respuestas de macros).
  - UUIDs: `<quuid.h>` (generación de identificadores únicos para marcas y marcadores).
  - Cadenas y contenedores: `QString`, `QStringList`, `QVector`.
- **Solución No-Qt:**
  - JSON: Integrar `nlohmann/json` (biblioteca de cabecera única C++ ampliamente adoptada) o un parser ultraligero de C.
  - UUIDs: Invocar `uuid_generate` de `libuuid` (parte de `util-linux`, presente en el 100% de sistemas Linux) o un generador PRNG estándar C++20 (`std::mt19937_64`).
  - Cadenas: Reemplazo por `std::string` (UTF-8) y `std::wstring` (UTF-32/wchar_t).

---

## 3. Matriz de Reemplazo de Tipos y APIs

| Tipo / API de Qt | Equivalente Estándar C++20 / POSIX | Biblioteca Necesaria |
| :--- | :--- | :--- |
| `QString` | `std::string` (UTF-8) / `std::wstring` | `<string>` (STL) |
| `QStringList` | `std::vector<std::string>` / `std::vector<std::wstring>` | `<vector>` (STL) |
| `QVector<T>`, `QList<T>` | `std::vector<T>` | `<vector>` (STL) |
| `QPoint`, `QPointF` | `Point<int>`, `Point<float>` | `coordinates.h` (Interno) |
| `QRect`, `QRectF` | `Rect<int>`, `Rect<float>` | `coordinates.h` (Interno) |
| `QColor` | `Color4 { float r, g, b, a; }` | Estructura interna POD |
| `QDateTime` | `std::chrono::system_clock::time_point` | `<chrono>` (STL) |
| `QDir`, `QFileInfo` | `std::filesystem::path`, `std::filesystem::directory_iterator` | `<filesystem>` (STL) |
| `QStandardPaths` | Especificación XDG (`$XDG_CONFIG_HOME`, etc.) | `getenv(3)` |
| `QCryptographicHash` | `fz_md5` / `fz_sha256` | `<mupdf/fitz.h>` (Ya presente) |
| `QProcess` | `fork()` + `execvp()` / `posix_spawnp()` | `<unistd.h>`, `<spawn.h>` |
| `QDesktopServices::openUrl` | `xdg-open` | `<unistd.h>` |
| `QClipboard` | X11 Selections (`CLIPBOARD` atom) o `xclip`/`wl-copy` | `X11/Xlib.h` o subprocess |
| `QJsonDocument` | `nlohmann::json` | Cabecera única |
| `QUuid` | `uuid_generate_random()` | `uuid/uuid.h` (`libuuid`) |
| `QTextToSpeech` | `speech-dispatcher` (`libspeechd`) / `spd-say` | Opcional |
| `QNetworkAccessManager` | `libcurl` o script externo | `curl/curl.h` u opcional |

---

## 4. Pequeño Plan de Porteo 6: Limpieza y Reemplazo de Utilidades

### Hito 6.1: Desacople de `checksum.cpp` mediante MuPDF
- **Objetivo:** Eliminar `QCryptographicHash` y `QFile`.
- **Acción Técnica:**
  1. Reemplazar la lectura de archivos por `std::ifstream` con buffer de 64 KB.
  2. Sustituir `QCryptographicHash` por:
     ```cpp
     fz_md5 hasher;
     fz_md5_init(&hasher);
     while (stream.read(buffer, sizeof(buffer)) || stream.gcount() > 0) {
         fz_md5_update(&hasher, (const unsigned char*)buffer, stream.gcount());
     }
     unsigned char digest[16];
     fz_md5_final(&hasher, digest);
     ```
  3. Formatear el digest en cadena hexadecimal `std::string`.

### Hito 6.2: Desacople de `path.cpp` y Rutas de Configuración
- **Objetivo:** Eliminar `QDir`, `QFileInfo` y `QStandardPaths`.
- **Acción Técnica:**
  1. Reescribir `Path` utilizando internamente `std::filesystem::path`.
  2. Implementar resolución de carpetas XDG estándar:
     ```cpp
     std::filesystem::path get_sioyek_config_dir() {
         const char* xdg_config = getenv("XDG_CONFIG_HOME");
         if (xdg_config && *xdg_config) return std::filesystem::path(xdg_config) / "sioyek";
         const char* home = getenv("HOME");
         return std::filesystem::path(home ? home : ".") / ".config" / "sioyek";
     }
     ```
  3. Adaptar `create_directories()`, `file_exists()`, `dir_exists()` a `std::filesystem`.

### Hito 6.3: Implementación de Ejecución de Procesos y Portapapeles
- **Objetivo:** Eliminar `QProcess` y `QClipboard`.
- **Acción Técnica:**
  1. Crear `system_utils.h` / `system_utils.cpp`:
     - Implementar `launch_detached_process(const std::vector<std::string>& argv)`.
     - Implementar `open_url_in_browser(const std::string& url)` invocando `xdg-open`.
     - Implementar `set_system_clipboard(const std::string& utf8_text)`.

### Hito 6.4: Sustitución de JSON y UUIDs en Base de Datos
- **Objetivo:** Eliminar `<qjsondocument.h>` y `<quuid.h>` de `database.cpp`.
- **Acción Técnica:**
  1. Incluir `nlohmann/json.hpp` (o un serializador JSON mínimo) para la exportación e importación de anotaciones y marcadores en `database.cpp`.
  2. Reemplazar `QUuid::createUuid().toString()` por una llamada a `uuid_generate` de `libuuid`.
