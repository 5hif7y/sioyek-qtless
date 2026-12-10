# IPC, RunGuard, Temporizadores y Bucle de Eventos en Sioyek

**Fecha:** 4 de Septiembre de 2026  
**Proyecto:** Desacople de Qt6 en Sioyek (`sioyek-sin-qt`)  
**Archivos Auditados:**
- `pdf_viewer/RunGuard.h` y `RunGuard.cpp` (Líneas 1–130)
- `pdf_viewer/main.cpp` (Líneas 430–500, 885–920)
- `pdf_viewer/main_widget.h` (Líneas 290–305, 840–850, 900–905)
- `pdf_viewer/main_widget.cpp` (Líneas 1735–1775, 8740–8760, 9820–9850)
- `pdf_viewer/new_file_checker.h` y `new_file_checker.cpp` (Líneas 1–80)
- `pdf_viewer/pdf_renderer.h` y `pdf_renderer.cpp` (Líneas 90–105)

---

## 1. Diagnóstico de los Subsistemas de Sistema Operativo y Concurrencia

Para operar como un visor moderno e integrarse fluidamente con editores de texto (como Vim, Emacs, VSCode a través de SyncTeX) y gestores de referencias (Zotero, Mendeley), Sioyek requiere:
1. **Instancia Única e IPC (*Inter-Process Communication*):** Si Sioyek ya se encuentra en ejecución y el usuario abre otro documento o ejecuta una búsqueda SyncTeX desde su editor (`sioyek --forward-search-file ...`), la nueva llamada no debe crear un proceso huérfano desconectado, sino enviar los parámetros a la instancia existente y terminar.
2. **Temporizadores y Bucle de Eventos (*Event Loop*):** Control del ciclo de refresco gráfico, física de desplazamiento suave (*smooth scrolling*), recolección de basura de texturas OpenGL y guardado periódico de estado en SQLite.
3. **Monitoreo de Carpetas (*File Watching*):** Notificación automática cuando se guardan nuevos archivos PDF en la carpeta de descargas o bibliografía.

Todos estos mecanismos descansan actualmente en módulos de Qt: `QtNetwork` (`QLocalServer`, `QLocalSocket`), `QtCore` (`QSharedMemory`, `QTimer`, `QDateTime`, `QFileSystemWatcher`). A continuación se auditan detalladamente sus algoritmos y su desacople hacia APIs POSIX estándar de Linux.

---

## 2. Auditoría Detallada de `RunGuard` (Instancia Única e IPC)

### 2.1. Estructura y Funcionamiento Actual
En `RunGuard.h` y `RunGuard.cpp`:
```cpp
class RunGuard : public QObject {
    Q_OBJECT
public:
    std::function<void(QLocalSocket*)> on_delete;
    explicit RunGuard(const QString& key);
    bool isPrimary();
    bool isSecondary();
    std::string sendMessage(const QByteArray& message, bool wait=false);
signals:
    void messageReceived(const QByteArray& message, QLocalSocket* socket);
private:
    const QString key;
    QSharedMemory* memory;
    QLocalServer* server = nullptr;
};
```

### 2.2. Protocolo de Comunicación
1. **Detección de Instancia Primaria (`isPrimary()`):**  
   Intenta acoplar un segmento de memoria compartida (`QSharedMemory::create`). Si ya existe, concluye que ya hay una instancia previa en ejecución y asume el rol de instancia secundaria (`isSecondary()`).
2. **Rol de Instancia Primaria:**  
   Crea un servidor de socket local UNIX (`QLocalServer`), vinculándolo a un nombre derivado de la clave de usuario (`/tmp/sioyek_...`). Escucha conexiones entrantes en la señal `QLocalServer::newConnection`.
3. **Rol de Instancia Secundaria:**  
   Se conecta al servidor mediante `QLocalSocket::connectToServer`. Serializa la lista completa de argumentos de la línea de comandos (`main.cpp:438-650`) delimitados por espacios o nulos y los transmite a través del socket. Si se especificó `--wait-for-response`, espera la respuesta del primario antes de cerrarse.
4. **Despacho en la Instancia Primaria (`main.cpp:909-920`):**  
   Al recibir el mensaje, la instancia activa lee los bytes, reconstruye los argumentos mediante `handle_args` y enfoca la ventana correspondiente (`target_window->raise()`).

---

## 3. Auditoría de Temporizadores y Física de Scroll

### 3.1. `validation_interval_timer` (`main_widget.cpp:1735-1775`)
`MainWidget` utiliza un `QTimer` para gobernar las actualizaciones no inmediatas:
```cpp
validation_interval_timer = new QTimer(this);
QObject::connect(validation_interval_timer, &QTimer::timeout, this, &MainWidget::validate_render);
validation_interval_timer->start(INTERVAL_TIME); // 200 ms por defecto
```

En `MainWidget::validate_render()`:
1. **Física de desplazamiento suave (*Smooth Scrolling*):**  
   Calcula el tiempo transcurrido en segundos:
   ```cpp
   float secs = static_cast<float>(-QTime::currentTime().msecsTo(last_speed_update_time)) / 1000.0f;
   if (secs > 0.1f) secs = 0.0f;
   float current_offset = main_document_view->get_offset_y();
   main_document_view->set_offset_y(current_offset + smooth_scroll_speed * secs);
   
   // Fricción / desaceleración
   float accel = SMOOTH_SCROLL_DRAG;
   if (smooth_scroll_speed > 0) {
       smooth_scroll_speed -= secs * accel;
       if (smooth_scroll_speed < 0) smooth_scroll_speed = 0;
   }
   ```
2. **Temporizador dinámico:** Durante el scroll activo o amortiguación de inercia táctil, el intervalo se reduce a 16 ms (~60 FPS). Cuando la velocidad decae a cero, el intervalo regresa a 200 ms para conservar batería y recursos de CPU.

### 3.2. `garbage_collect_timer` (`pdf_renderer.cpp:45-50`)
En `PdfRenderer`:
Un temporizador periódico ejecuta cada ciertos segundos la limpieza de texturas OpenGL antiguas y pixmaps de MuPDF cuya página ya no se encuentra en el rango visible (`num_cached_pages = 5`), liberando memoria VRAM.

---

## 4. Auditoría de `NewFileChecker` (`QFileSystemWatcher`)

En `new_file_checker.h` y `new_file_checker.cpp`:
- Monitorea una carpeta configurada por el usuario (`paper_folder_path`).
- Utiliza `QFileSystemWatcher paper_folder_watcher;`.
- Al detectarse la creación o modificación de un archivo en el directorio (`directoryChanged`), compara la lista actual de archivos con `last_files`.
- Si se detecta un nuevo archivo `.pdf`, notifica a la interfaz para que el usuario pueda saltar directamente a él con un atajo de teclado.

---

## 5. Arquitectura Nativa POSIX Propuesta (Sin Qt)

En sistemas Linux / POSIX, la combinación de `QSharedMemory`, `QLocalServer`, `QTimer` y `QFileSystemWatcher` se reemplaza con un diseño extremadamente compacto, robusto y eficiente basado en el bucle clásico de multiplexación **`poll(2)`** / **`epoll(7)`**:

```
+-------------------------------------------------------------------------------+
|                      BUCLE DE EVENTOS NATIVO (poll / epoll)                   |
+-------------------------------------------------------------------------------+
|                                                                               |
|   Descriptor de Archivo                Evento Disparador                      |
|   ─────────────────────                ─────────────────                      |
|   1. x11_fd (ConnectionNumber)    ───> Eventos de Ventana / Teclado / Ratón   |
|   2. unix_ipc_server_fd           ───> Nueva instancia secundaria conectada   |
|   3. client_ipc_fds [0..N]        ───> Recepción de argumentos CLI / SyncTeX  |
|   4. inotify_fd                   ───> Nuevo PDF descargado en la carpeta     |
|   5. timerfd / monotonic_timeout  ───> Refresco de Scroll Suave / GC Texturas |
|                                                                               |
+-------------------------------------------------------------------------------+
```

---

## 6. Pequeño Plan de Porteo 5: IPC POSIX, Loop Unificado e Inotify

### Hito 5.1: Reemplazo de `RunGuard` por Sockets de Dominio UNIX
- **Objetivo:** Eliminar `QSharedMemory`, `QLocalServer`, `QLocalSocket` y `QtNetwork`.
- **Acción Técnica:**
  1. Crear `ipc_manager.h` / `ipc_manager.cpp`:
     - Determinar ruta del socket: `$XDG_RUNTIME_DIR/sioyek.sock` (o alternativamente `/tmp/sioyek-$USER.sock`).
     - Creación del socket: `int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0)`.
     - Intento de enlace: `bind(fd, (struct sockaddr*)&addr, sizeof(addr))`.
  2. Si `bind()` tiene éxito:
     - Esta es la **instancia primaria**.
     - Poner en escucha: `listen(fd, 5)`.
     - Añadir `fd` al conjunto de descriptores de `poll()`.
  3. Si `bind()` falla con `EADDRINUSE`:
     - Se comprueba si el proceso previo sigue vivo intentando `connect()`.
     - Si la conexión tiene éxito: esta es la **instancia secundaria**.
     - Serializar los argumentos de `argc`/`argv` en un buffer delimitado por caracteres nulos (`\0`).
     - Enviar por el socket con `write()` o `send()`.
     - Si se pidió `--wait-for-response`, bloquear en `read()` hasta recibir acuse de recibo.
     - Finalizar el proceso secundario con `exit(0)`.
  4. En la instancia primaria al activarse el descriptor:
     - `accept()` la conexión entrante.
     - Leer la cadena de argumentos y deserializar.
     - Invocar la función de despacho existente: `handle_args(deserialized_args)`.
     - Devolver respuesta de éxito y cerrar el socket cliente.

### Hito 5.2: Bucle de Eventos Unificado y Temporizadores Monotónicos
- **Objetivo:** Eliminar `QTimer`, `QTime` y la maquinaria de señales/slots para temporización.
- **Acción Técnica:**
  1. Utilizar el reloj monotónico del estándar C++20: `std::chrono::steady_clock` (o `clock_gettime(CLOCK_MONOTONIC)`).
  2. Estructurar el bucle principal:
     ```cpp
     while (!should_quit) {
         int timeout_ms = -1; // Espera indefinida si no hay animaciones
         if (smooth_scroll_mode || render_dirty) {
             timeout_ms = 16; // ~60 FPS para física activa
         } else {
             timeout_ms = 200; // Intervalo pasivo de validación
         }
         
         int ret = poll(poll_fds.data(), poll_fds.size(), timeout_ms);
         
         auto now = std::chrono::steady_clock::now();
         // Procesar eventos de X11 mientras haya eventos pendientes en la cola interna
         while (XPending(display)) {
             XNextEvent(display, &event);
             dispatch_x11_event(&event);
         }
         // Procesar IPC entrante
         check_ipc_events();
         // Procesar inotify
         check_inotify_events();
         // Actualizar física y render si es necesario
         validate_render_monotonic(now);
     }
     ```
  3. Reemplazar `garbage_collect_timer` de `PdfRenderer`:
     - Comprobar la diferencia de tiempo en cada ciclo pasivo; si han transcurrido más de 5 segundos sin actividad, invocar `garbage_collect_cached_pages()`.

### Hito 5.3: Reemplazo de `NewFileChecker` por `inotify(7)` Nativo
- **Objetivo:** Eliminar `QFileSystemWatcher`.
- **Acción Técnica:**
  1. Inicializar inotify: `int notify_fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);`.
  2. Añadir vigilancia sobre la carpeta de documentos:
     `inotify_add_watch(notify_fd, paper_dir_path.c_str(), IN_CREATE | IN_MOVED_TO);`.
  3. Añadir `notify_fd` a la lista de `poll()`.
  4. Al dispararse el descriptor: leer la estructura `struct inotify_event`, comprobar si el nombre termina en `.pdf`, y actualizar el registro de archivo nuevo disponible.
