# Documentación Técnica: Desacople de Qt6 en Sioyek (`sioyek-sin-qt`)

**Proyecto:** Sioyek sin Qt  
**Inspiración:** Subproyecto `sxiv-sin-xftlib`  
**Repositorio upstream:** [sioyek (branch development)](https://github.com/ahrm/sioyek)  
**Paquete AUR de referencia:** [sioyek-git](https://aur.archlinux.org/packages/sioyek-git)

---

## Índice de Documentos de Auditoría y Planes de Porteo

A continuación se indexan los documentos técnicos generados a partir de la auditoría exhaustiva del código fuente de Sioyek, detallando el uso de Qt, su estructura, su algoritmia y sus correspondientes planes de porteo individualizados:

1. [**01_AUDITORIA_Y_ARQUITECTURA_GLOBAL.md**](01_AUDITORIA_Y_ARQUITECTURA_GLOBAL.md)
   - Resumen ejecutivo y diagnóstico general.
   - Inventario exhaustivo de módulos y dependencias de Qt (`Widgets`, `Gui`, `Core`, `OpenGL`, `Network`, `QuickWidgets`, `TextToSpeech`, `Svg`).
   - Mapeo de archivos dependientes y grados de acoplamiento.
   - Comparativa arquitectónica profunda con `sxiv` (`sxiv-sin-xftlib`).
   - **Pequeño Plan de Porteo 1:** Estrategia global de desacople y taxonomía modular.

2. [**02_SISTEMA_DE_VENTANAS_Y_CONTEXTO_OPENGL.md**](02_SISTEMA_DE_VENTANAS_Y_CONTEXTO_OPENGL.md)
   - Auditoría de `MainWidget` (`QMainWindow`) y `PdfViewOpenGLWidget` (`QOpenGLWidget`).
   - Contexto OpenGL 3.3 Core Profile, configuración y carga de shaders GLSL nativos (`LoadShaders`).
   - Tubería de renderizado (`paintGL`, `my_render`) y el problema de `QPainter`.
   - **Pequeño Plan de Porteo 2:** Ventana y contexto OpenGL nativos (X11/GLX/EGL o SDL2/GLFW) y sustitución de `QPainter` con FreeType2 directo + textura atlas.

3. [**03_INTERFAZ_USUARIO_STATUSBAR_Y_SELECTORES.md**](03_INTERFAZ_USUARIO_STATUSBAR_Y_SELECTORES.md)
   - Auditoría de la barra de estado bipartita (`status_label`, `status_label_left`, `status_label_right`, `QHBoxLayout`) e identidad con `win_draw_bar` de `sxiv`.
   - Auditoría de selectores modales y omnibar (`BaseSelectorWidget`, `MyLineEdit`, `CommandSelector`, `FileSelector`, `FilteredTreeSelect`, `FilteredSelectTableWindowClass`).
   - Modelos de datos (`QStandardItemModel`, `QSortFilterProxyModel`) y algoritmos de búsqueda difusa (`fzf`, `rapidfuzz`, `fts_fuzzy_match`).
   - Evaluación y aislamiento de `touchui` (QML / `QQuickWidget`).
   - **Pequeño Plan de Porteo 3:** Status bar nativa directa (estilo `sxiv`) y omnibar flotante autocontenida renderizada en OpenGL.

4. [**04_EVENTOS_DE_ENTRADA_E_INPUT_HANDLER.md**](04_EVENTOS_DE_ENTRADA_E_INPUT_HANDLER.md)
   - Auditoría de eventos de teclado (`QKeyEvent`, modificadores, autorepeat, comandos sostenidos).
   - Algoritmo del árbol de prefijos de comandos (*Input Trie Algorithm*: `InputParseTreeNode`, `InputHandler::handle_key`, acumulador numérico de repetición estilo Vim).
   - Auditoría de eventos de ratón (`mousePressEvent`, selecciones de texto, modo regla, detección de hipervínculos).
   - **Pequeño Plan de Porteo 4:** Normalización agnóstica de eventos (`SioyekKeyEvent`, `SioyekMouseEvent`) y migración del trie a keysyms canónicos.

5. [**05_IPC_RANGUARD_TEMPORIZADORES_Y_EVENTLOOP.md**](05_IPC_RANGUARD_TEMPORIZADORES_Y_EVENTLOOP.md)
   - Auditoría de instancia única e IPC (`RunGuard`, `QSharedMemory`, `QLocalServer`, `QLocalSocket`, serialización de argumentos CLI).
   - Auditoría de temporizadores y física de scroll suave (`validation_interval_timer`, `QTime`, `QDateTime`, `garbage_collect_timer`).
   - Auditoría del monitor de directorio (`NewFileChecker`, `QFileSystemWatcher`).
   - **Pequeño Plan de Porteo 5:** IPC nativo mediante Sockets de Dominio UNIX (`AF_UNIX`), loop unificado con `poll(2)`/`epoll(7)`, temporizadores monotónicos POSIX e `inotify`.

6. [**06_INTEGRACION_DE_SISTEMA_Y_UTILIDADES.md**](06_INTEGRACION_DE_SISTEMA_Y_UTILIDADES.md)
   - Auditoría de portapapeles (`QClipboard`), procesos externos (`QProcess`), URLs web (`xdg-open`), TTS (`QTextToSpeech`) y descarga de artículos (`QNetworkAccessManager`).
   - Hashing criptográfico de documentos (`QCryptographicHash` -> `fz_md5` de MuPDF).
   - Sistema de archivos y rutas XDG (`path.cpp`, `config.cpp` -> `std::filesystem`).
   - Tipos de datos Qt (`QString`, `QVector`, `QPoint`, `QRect`, `QJsonDocument`, `QUuid` -> C++20 STL, `nlohmann/json`, `libuuid`).
   - **Pequeño Plan de Porteo 6:** Capa de utilidades estándar C++20 y reemplazo de dependencias auxiliares.

7. [**07_PLAN_MAESTRO_DE_PORTEO_Y_ROADMAP.md**](07_PLAN_MAESTRO_DE_PORTEO_Y_ROADMAP.md)
   - Síntesis global y hoja de ruta secuenciada en 5 fases de ejecución con criterios de aceptación.
   - Matriz comparativa de métricas: binario, dependencias, tiempo de compilación y memoria RAM.
   - Análisis de riesgos técnicos y estrategias de mitigación.
   - **§7: estado final de la Fase 5**, con lo verificado y lo que no.

8. [**08_RIESGOS_Y_LIMITACIONES_DEL_PORTE.md**](08_RIESGOS_Y_LIMITACIONES_DEL_PORTE.md)
   - Qué puede fallar, qué falta por verificar y qué no está soportado, separado por **nivel de confianza** (verificado / análisis estático / no verificado).
   - Causa raíz común: buena parte de `compat.h` resolvió la compilación con firmas sin implementación.
   - Riesgos de empaquetado y orden de arreglo sugerido.

9. [**09_CHECKLIST_DE_PRUEBAS.md**](09_CHECKLIST_DE_PRUEBAS.md)
   - Lista de comprobaciones a hacer sobre el paquete ya instalado.
   - Incluye la tabla de teclas reales (`j`/`k` **no** hacen scroll) y copia de seguridad previa de datos.
