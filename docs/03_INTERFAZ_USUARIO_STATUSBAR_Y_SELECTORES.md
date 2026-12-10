# Interfaz de Usuario: Status Bar y Selectores Modales en Sioyek

**Fecha:** 4 de Septiembre de 2026  
**Proyecto:** Desacople de Qt6 en Sioyek (`sioyek-sin-qt`)  
**Archivos Auditados:**
- `pdf_viewer/main_widget.h` (Líneas 203–220, 342–360, 429–435)
- `pdf_viewer/main_widget.cpp` (Líneas 505–515, 620–630, 948–968, 1455–1480, 1880–1925, 4038–4075, 5095–5105)
- `pdf_viewer/ui.h` (Líneas 103–250, 505–751)
- `pdf_viewer/ui.cpp` (Líneas 29–88, 1449–1850)
- `pdf_viewer/mysortfilterproxymodel.h` y `.cpp`
- `fzf/fzf.c` y `fzf/fzf.h`
- `pdf_viewer/fts_fuzzy_match.h`
- `pdf_viewer/rapidfuzz_amalgamated.hpp`

---

## 1. Diagnóstico del Subsistema de Interfaz de Usuario

Sioyek prescinde deliberadamente de interfaces barrocas, menús desplegables tradicionales, barras de herramientas con iconos (*toolbars*) o diálogos flotantes pesados. Su interfaz de usuario se compone únicamente de **dos componentes esenciales**:

1. **La barra de estado inferior (*Status Bar*):** Una franja fija en la base de la pantalla que muestra el estado del documento, búsquedas y páginas.
2. **El selector modal flotante (*Omnibar / Command Palette / TOC / Bookmarks*):** Una caja de entrada de texto flotante superpuesta en la parte superior o central de la ventana, acompañada por una lista de resultados filtrada interactivamente con algoritmos difusos (*fuzzy matching*).

Actualmente, ambos elementos están implementados sobre la arquitectura pesada de **Qt Widgets** y el patrón **Model/View de Qt** (`QAbstractItemModel`, `QSortFilterProxyModel`). Esta dependencia es innecesaria y constituye el principal obstáculo para desacoplar Qt.

---

## 2. Auditoría Detallada de la Barra de Estado (*Status Bar*)

### 2.1. Estructura y Código Actual en Qt
En `main_widget.h` (líneas 357–359) y `main_widget.cpp` (líneas 948–968):
```cpp
QLabel* status_label_left = nullptr;
QLabel* status_label_right = nullptr;
QWidget* status_label = nullptr;
```
La inicialización en `MainWidget::MainWidget`:
```cpp
status_label = new QWidget(this);
status_label->setFont(label_font);
status_label->setStyleSheet(get_status_stylesheet());

status_label_left = new QLabel();
status_label_left->setStyleSheet(get_status_stylesheet());
status_label_left->setFont(label_font);

status_label_right = new QLabel();
status_label_right->setStyleSheet(get_status_stylesheet());
status_label_right->setFont(label_font);

QHBoxLayout* status_label_layout = new QHBoxLayout();
status_label_layout->setContentsMargins(0, 0, 0, 0);
status_label_layout->addWidget(status_label_left, 1); // Expande hacia la derecha
status_label_layout->addWidget(status_label_right);   // Alineado a la derecha
status_label->setLayout(status_label_layout);
```

### 2.2. Formateo y Actualización de Cadenas
En `main_widget.cpp` (líneas 1887–1888):
```cpp
status_label_left->setText(QString::fromStdWString(get_status_string(false)));
status_label_right->setText(QString::fromStdWString(get_status_string(true)));
```
- **Cadena izquierda (`is_right = false`):**  
  Muestra el nombre del archivo PDF abierto, el texto de búsqueda actual, el mensaje de estado personalizado (`custom_status_message`), información de portales o si el archivo ha sido modificado en disco.
- **Cadena derecha (`is_right = true`):**  
  Muestra el número de página actual y total (ej. `[42/350]`), el nivel de zoom actual (`125%`) y marcas de sincronización SyncTeX.

### 2.3. Identidad Arquitectónica con `sxiv` (`win_draw_bar`)
Comparemos directamente la implementación de Sioyek con la de `sxiv-sin-xftlib`:

| Aspecto | Sioyek (con Qt) | sxiv (sin libXft / sin Qt) |
| :--- | :--- | :--- |
| **Estructura** | `QWidget` conteniendo dos `QLabel`s y un `QHBoxLayout`. | Franja de píxeles (`barheight`) en la base de la ventana. |
| **Lado Izquierdo** | `status_label_left->setText(...)` | `win_draw_text(win, ..., dstr, len, false)` |
| **Lado Derecho** | `status_label_right->setText(...)` | `win_draw_text(win, ..., rstr, len, true)` |
| **Cálculo de Altura** | `status_bar_height = fontMetrics.height() + padding` | `barheight = font.ascent + font.descent + 2 * V_PAD` |
| **Visibilidad** | `status_label->show()` / `status_label->hide()` | Condicional en `win_draw()` |
| **Impacto en Layout** | Descuenta `status_bar_height` del alto del viewport PDF. | Descuenta `barheight` del alto del viewport de imagen. |

> **Conclusión:** Sioyek no necesita un subsistema de widgets ni hojas de estilo CSS para su barra de estado. Es idéntica en semántica y funcionalidad a la barra de `sxiv` y puede implementarse de la misma manera con FreeType2 directo o mediante un quad de OpenGL.

---

## 3. Auditoría Detallada de Selectores Modales (*Omnibar*)

En Sioyek, cuando el usuario presiona una tecla de comando modal:
- `:` abre la paleta de comandos (`CommandSelector`).
- `o` abre el selector de archivos (`FileSelector`).
- `t` abre la tabla de contenidos / árbol TOC (`FilteredTreeSelect`).
- `b` abre los marcadores de lectura (`FilteredSelectTableWindowClass`).
- `/` abre la búsqueda interactiva en el documento.

Todos estos elementos heredan de una clase base común: **`BaseSelectorWidget`**.

```
                           BaseSelectorWidget (QWidget)
                                        │
        ┌───────────────────────────────┼───────────────────────────────┐
        │                               │                               │
CommandSelector                 FileSelector               FilteredTreeSelect<T>
(Paleta de Comandos ':')     (Navegador 'o')             (Tabla de Contenidos 't')
                                                                        │
                                                           FilteredSelectTableWindowClass<T>
                                                               (Marcadores 'b', Búsquedas)
```

### 3.1. Estructura de `BaseSelectorWidget` (`ui.h:115-174`, `ui.cpp:1449-1530`)
```cpp
BaseSelectorWidget::BaseSelectorWidget(QAbstractItemView* item_view, bool fuzzy,
                                       QStandardItemModel* item_model, MainWidget* parent)
    : QWidget(parent)
{
    is_fuzzy = fuzzy;
    proxy_model = new MySortFilterProxyModel(fuzzy, is_tree);
    if (item_model) {
        proxy_model->setSourceModel(item_model);
    }

    QVBoxLayout* layout = new QVBoxLayout;
    line_edit = new MyLineEdit(parent);           // Entrada de texto superior
    abstract_item_view = item_view;               // QListView, QTableView o QTreeView
    abstract_item_view->setModel(proxy_model);

    layout->addWidget(line_edit);
    layout->addWidget(abstract_item_view);
    setLayout(layout);
}
```

### 3.2. Gestión de Foco y Eventos de Teclado
`BaseSelectorWidget` instala un filtro de eventos (`eventFilter`) sobre el `QLineEdit`:
- Si se presiona `Flecha Abajo` / `Ctrl+J` / `Ctrl+N` -> `simulate_move_down()`.
- Si se presiona `Flecha Arriba` / `Ctrl+K` / `Ctrl+P` -> `simulate_move_up()`.
- Si se presiona `Enter` -> `on_select()` invoca el callback asociado al elemento actual.
- Si se presiona `Escape` -> Cierra el selector y devuelve el foco al canvas del documento.
- Si se escribe texto -> `QLineEdit::textChanged` invoca `on_text_changed(text)`.

### 3.3. Algoritmia de Filtrado y Búsqueda Difusa
`MySortFilterProxyModel` (`mysortfilterproxymodel.cpp`) se encarga de decidir si una fila del modelo debe mostrarse o filtrarse:
1. Extrae el texto del elemento de la fila actual (`sourceModel()->data(source_index)`).
2. Si el patrón de búsqueda está vacío, acepta la fila.
3. Si el modo es no difuso, ejecuta búsqueda por subcadena insensible a mayúsculas.
4. Si el modo es difuso (`is_fuzzy == true`), ejecuta uno de los tres motores ya presentes en el repositorio:
   - **`fzf/fzf.c`:** El motor oficial de fuzzy matching de fzf, escrito en C estándar puro (`fzf_get_score`).
   - **`rapidfuzz_amalgamated.hpp`:** Biblioteca C++ para cálculo de ratios parciales difusos.
   - **`fts_fuzzy_match.h`:** Algoritmo rápido de búsqueda difusa sin dependencias externas.

> **Observación Clave:** Los algoritmos de filtrado difuso (`fzf`, `rapidfuzz`, `fts`) **son completamente independientes de Qt**. Lo único dependiente de Qt es la estructura de puente `QSortFilterProxyModel` que alimenta a la vista `QAbstractItemView`.

---

## 4. Auditoría de la Interfaz Táctil (`touchui/`)

El directorio `pdf_viewer/touchui/` contiene 19 componentes diseñados para pantallas táctiles y Android:
- `TouchMainMenu`, `TouchSlider`, `TouchCheckbox`, `TouchListView`, `TouchPageSelector`, `TouchDrawingControls`, etc.
- Cada clase hereda de `QWidget` y aloja un `QQuickWidget` que carga un archivo `.qml` desde los recursos embebidos (`resources.qrc`).

### Evaluación para el Desacople:
1. En la versión de escritorio habitual (Linux x86_64 en Arch Linux), la bandera `TOUCH_MODE` es `false` de forma predeterminada.
2. Estos componentes táctiles son los responsables directos de las dependencias de **`qt6-declarative`** y **`qt6-quickwidgets`**.
3. Ninguno de estos componentes es necesario para la experiencia de escritorio de teclado/ratón tipo `sxiv`.
4. Por lo tanto, el camino óptimo es condicionar o aislar `touchui` fuera del target de compilación de escritorio (`sioyek-sin-qt`).

---

## 5. Arquitectura Propuesta sin Qt para la UI

La arquitectura de interfaz sin Qt se basa en dos componentes ligeros de renderizado directo:

```
+-------------------------------------------------------------------------------+
|                       VENTANA PRINCIPAL (OPENGL 3.3)                          |
|                                                                               |
|   ┌───────────────────────────────────────────────────────────────────────┐   |
|   │               OMNIBAR MODAL FLOTANTE (Centrado / Arriba)              │   |
|   │  > :goto_beginning                                                    │   |
|   │  -------------------------------------------------------------------  │   |
|   │  * goto_beginning           [gg]  Saltar al inicio del documento      │   |
|   │    goto_bottom_of_page      [G]   Saltar al final de la página        │   |
|   │    goto_next_page           [J]   Página siguiente                    │   |
|   └───────────────────────────────────────────────────────────────────────┘   |
|                                                                               |
|   [Canvas de Documento PDF Renderizado con OpenGL 3.3 y MuPDF]               |
|                                                                               |
|   ┌───────────────────────────────────────────────────────────────────────┐   |
|   │ STATUS BAR NATIVA (Renderizada con FreeType2)                         │   |
|   │ document.pdf [Búsqueda: 'neural']                    [42/350] (120%)  │   |
|   └───────────────────────────────────────────────────────────────────────┘   |
+-------------------------------------------------------------------------------+
```

---

## 6. Pequeño Plan de Porteo 3: Status Bar Nativa y Omnibar Ultraligera

### Hito 3.1: Porteo de la Status Bar Nativa (Estilo `sxiv`)
- **Objetivo:** Eliminar `status_label`, `status_label_left`, `status_label_right`, `QHBoxLayout` y `QLabel`.
- **Acción Técnica:**
  1. Crear la clase `StatusBar` (`status_bar.h` / `status_bar.cpp`):
     - Mantiene las cadenas `left_text` y `right_text` como `std::wstring`.
     - Mantiene colores RGBA para fondo (`bg_color`) y texto (`fg_color`).
     - Calcula la altura de la barra a partir de la fuente cargada en FreeType2 (`font_ascent + font_descent + padding`).
  2. Implementar `StatusBar::render()`:
     - Dibuja un quad rectangular en la parte inferior del viewport OpenGL mediante el shader `simple` o `separator`.
     - Rasteriza los caracteres de `left_text` a partir de la posición `(x = padding, y = baseline)`.
     - Calcula el ancho en píxeles de `right_text` con FreeType2 y dibuja la cadena alineada a la derecha: `(x = window_width - right_width - padding, y = baseline)`.
  3. Reemplazar llamadas a `status_label_left->setText(...)` en `main_widget.cpp` por `status_bar->set_left_text(...)` y marcar `render_dirty = true`.

### Hito 3.2: Reemplazo de Modelos de Datos (`QSortFilterProxyModel` -> Estructura Plana)
- **Objetivo:** Desacoplar la lista de elementos de la maquinaria Model/View de Qt.
- **Acción Técnica:**
  1. Definir una estructura genérica de ítem de menú:
     ```cpp
     struct MenuItem {
         std::wstring primary_text;   // Nombre de comando / título TOC / bookmark
         std::wstring secondary_text; // Atajo de teclado / número de página
         std::wstring description;    // Documentación o detalle
         void* user_data;             // Puntero o ID a la acción
         int indent_level = 0;        // Para jerarquía TOC
     };
     ```
  2. Mantener un vector con la lista completa de elementos (`std::vector<MenuItem> all_items`) y un vector con los índices filtrados (`std::vector<int> filtered_indices`).
  3. Al cambiar el texto de entrada: ejecutar `fzf_get_score` o `rapidfuzz` sobre `all_items` y repoblar `filtered_indices` ordenados por puntuación.

### Hito 3.3: Implementación de la Omnibar / Selector Modal Flotante
- **Objetivo:** Reemplazar `BaseSelectorWidget`, `MyLineEdit`, `QListView`, `QTreeView`, `QTableView`.
- **Acción Técnica:**
  1. Crear `OmnibarWidget`:
     - Almacena el buffer de texto actual de entrada (`std::wstring input_buffer`) y la posición del cursor de edición.
     - Almacena el índice del elemento actualmente seleccionado (`selected_row`) y el desplazamiento de scroll (`scroll_offset`).
     - Procesa eventos de teclado de navegación: `Up`, `Down`, `PageUp`, `PageDown`, `Enter`, `Escape`, `Backspace`, caracteres imprimibles UTF-8.
  2. Renderizado de la Omnibar:
     - Dibuja un cuadro semitransparente redondeado o rectangular con bordes sobre el centro/tope de la ventana.
     - Dibuja la línea de edición con un cursor parpadeante.
     - Dibuja hasta `MAX_VISIBLE_ROWS` filas con los textos de `filtered_indices`.
     - Resalta la fila activa con color de selección configurable.
  3. Soporte para vistas en árbol (TOC):
     - Dibuja sangrías horizontales según `indent_level`.
     - Soporte para expandir/colapsar nodos mediante teclas (`Space` o `Tab`).

### Hito 3.4: Desconexión de Diálogos de Archivos de Qt (`QFileDialog`)
- **Objetivo:** Eliminar `QFileDialog::getOpenFileName`, `getExistingDirectory`, etc. en `ui.cpp`.
- **Acción Técnica:**
  1. Sioyek ya cuenta con un `FileSelector` por teclado integrado dentro del propio selector modal (`ui.cpp:628-750`), el cual lista directorios y realiza autocompletado fuzzy.
  2. Para el selector nativo opcional de sistema: usar comandos CLI estándar (`zenity`, `kdialog`) mediante `popen` o invocar el `FileSelector` interno embebido.
