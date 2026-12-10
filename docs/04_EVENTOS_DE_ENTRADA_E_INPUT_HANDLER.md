# Eventos de Entrada e InputHandler en Sioyek

**Fecha:** 4 de Septiembre de 2026  
**Proyecto:** Desacople de Qt6 en Sioyek (`sioyek-sin-qt`)  
**Archivos Auditados:**
- `pdf_viewer/main_widget.h` (Líneas 226–275, 415–430)
- `pdf_viewer/main_widget.cpp` (Líneas 1718–1735, 2241–2370, 2670–2850, 3290–3420)
- `pdf_viewer/input.h` (Líneas 19–87, 100–160, 200–222)
- `pdf_viewer/input.cpp` (Líneas 270–400, 8088–8150, 8200–8449)
- `pdf_viewer/utils.h` y `utils.cpp` (Funciones de normalización de modificadores y símbolos)
- `pdf_viewer/keys.config` (Definiciones de mapeo de teclado estándar)

---

## 1. Diagnóstico del Sistema de Entrada

Sioyek es un visor enfocado prioritariamente en la interacción por teclado, con un esquema de navegación modal fuertemente influenciado por **Vim** y emulando la ligereza de visores como **`sxiv`**. 

El sistema de entrada se divide en dos niveles claramente definidos:
1. **El despachador de eventos de bajo nivel:** Captura eventos de ventana (`QKeyEvent`, `QMouseEvent`, `QWheelEvent`).
2. **El analizador gramatical de teclado (*Input Trie*):** Un árbol de prefijos (*trie*) que resuelve secuencias de teclas complejas (por ejemplo `g` seguido de `g` para `goto_top_of_page`, o `z` seguido de `i` para `zoom_in`), admitiendo prefijos numéricos de repetición (ej. `12j` para bajar 12 páginas o líneas).

> **Descubrimiento de la Auditoría:**  
> El algoritmo del árbol de prefijos (`InputParseTreeNode`) y la ejecución de comandos (`Command::run()`) **son casi puramente lógica C++ agnóstica**. La atadura a Qt se encuentra únicamente en el uso de los tipos de evento de Qt (`QKeyEvent*`, `QMouseEvent*`) y las constantes de enumeración de teclas (`Qt::Key_*`, `Qt::ShiftModifier`, etc.) como parámetros de entrada.

---

## 2. Auditoría del Árbol de Comandos (*Input Trie Algorithm*)

### 2.1. Estructura del Nodo del Trie (`InputParseTreeNode`)
En `input.h` e `input.cpp`:
```cpp
class InputParseTreeNode {
public:
    int command = 0;              // Código de tecla esperado
    bool shift_modifier = false;
    bool control_modifier = false;
    bool command_modifier = false; // Meta / Super
    bool alt_modifier = false;
    bool is_final = false;        // ¿Es el final de una secuencia de teclas?
    bool is_root = false;
    std::string name;             // Nombre del comando (ej. "next_page")
    std::optional<std::function<std::unique_ptr<Command>(MainWidget*)>> generator;
    std::vector<InputParseTreeNode*> children;

    bool matches(int key, bool shift, bool control, bool command, bool alt);
    // ...
};
```

### 2.2. Construcción del Trie desde `keys.config`
Al arrancar, Sioyek lee los archivos de configuración (`keys.config` y `keys_user.config`). Por cada línea como:
```
goto_top_of_page   gg
zoom_in            zi
toggle_fullscreen  <f11>
reload             <C-r>
```
La función `InputHandler::add_command` descompone la secuencia de caracteres en una cadena de nodos hijos enlazados desde el nodo raíz (`root`):
1. Parsea modificadores entre corchetes angulares (`<C-...>`, `<A-...>`, `<S-...>`).
2. Genera los nodos intermedios con `is_final = false`.
3. En el último carácter de la secuencia, marca `is_final = true` y asocia el callback del comando.

### 2.3. Algoritmo de Coincidencia y Prefijo Numérico (`InputHandler::handle_key`)
En `input.cpp:8088-8130`:
```cpp
std::unique_ptr<Command> InputHandler::handle_key(
    MainWidget* w, QKeyEvent* key_event,
    bool shift_pressed, bool control_pressed,
    bool command_pressed, bool alt_pressed,
    int* num_repeats)
{
    int key = get_event_key(key_event, &shift_pressed, &control_pressed, &command_pressed, &alt_pressed);

    // 1. Detección de acumulador numérico de repetición estilo Vim (ej. '5' antes de 'j')
    if (current_node == root && is_digit(key)) {
        if (!(key == '0' && (number_stack.size() == 0)) && (!control_pressed) && (!shift_pressed) && (!alt_pressed) && (!command_pressed)) {
            number_stack.push_back('0' + key - Qt::Key::Key_0);
            return nullptr;
        }
    }

    // 2. Búsqueda en los hijos del nodo activo actual
    for (InputParseTreeNode* child : current_node->children) {
        if (child->matches(key, shift_pressed, control_pressed, command_pressed, alt_pressed)) {
            if (child->is_final == true) {
                // Se completó la secuencia: volver a la raíz y resolver repeticiones
                current_node = root;
                *num_repeats = 0;
                if (number_stack.size() > 0) {
                    *num_repeats = atoi(number_stack.c_str());
                    number_stack.clear();
                }
                if (child->generator.has_value()) {
                    return (child->generator.value())(w);
                }
                return nullptr;
            } else {
                // Nodo intermedio: avanzar en el árbol y esperar siguiente tecla
                current_node = child;
                return nullptr;
            }
        }
    }

    // 3. Tecla no válida: reiniciar a la raíz
    number_stack.clear();
    current_node = root;
    return nullptr;
}
```

---

## 3. Auditoría del Flujo de Eventos de Teclado en `MainWidget`

En `main_widget.cpp` (líneas 2241–2370):
1. **Modo de escritura directa (*Typing Mode*):** Si `typing_location.has_value()` está activo (un modo para practicar mecanografía sobre el texto del PDF), las pulsaciones se envían a `typing_location->advance(c)`.
2. **Línea de comando textual pendiente:** Si `text_command_line_edit_container->isVisible()`, `Enter` confirma el texto del comando y `Escape` lo cancela.
3. **Comando en espera de símbolo (*waiting_for_symbol*):** Algunos comandos requieren un símbolo posterior (por ejemplo, crear una marca `m` seguido de la letra `a`). `MainWidget` intercepta la siguiente pulsación con `get_symbol(...)` y completa el comando pendiente.
4. **Despacho estándar:** Si no hay estados modales pendientes, invoca `input_handler->handle_key(...)`.
5. **Comandos sostenidos (*holdable commands*):** Si la tecla se mantiene presionada y no es autorepeat ignorado, se ejecuta `last_performed_command->on_key_hold()` (útil para desplazamientos continuos fluidos).

---

## 4. Auditoría de Eventos de Ratón y Gestos

En `main_widget.cpp` (líneas 2670–2850, 3290–3420):
- **`mousePressEvent`:**
  - Botón izquierdo: inicia selección de texto rectangular o continua (`selection_begin = abs_doc_pos`, `is_selecting = true`).
  - Doble clic izquierdo: activa modo de selección por palabra (`SelectionMode::Word`).
  - Triple clic izquierdo: activa selección por línea (`SelectionMode::Line`).
  - Clic en enlaces: detecta si la posición del ratón intersecta algún hipervínculo del PDF (`find_link_under_point`) e inicia el salto de página o apertura de URI externa.
  - Botón central o arrastre: inicia modo pan/desplazamiento del documento.
- **`mouseMoveEvent`:**
  - Actualiza `selection_end` y calcula el texto seleccionado (`selected_text`).
  - En modo regla (`visual_scroll_mode`): actualiza la posición horizontal/vertical de la barra regla.
- **`wheelEvent`:**
  - Controla el scroll vertical / horizontal continuo y el zoom cuando se combina con la tecla `Ctrl`.

---

## 5. Abstracción No-Qt de Eventos de Entrada

Para desacoplar estos flujos, se introduce una capa de eventos canónicos agnósticos de la plataforma:

```cpp
// platform_events.h

enum class KeyModifier : uint32_t {
    None    = 0,
    Shift   = 1 << 0,
    Control = 1 << 1,
    Alt     = 1 << 2,
    Super   = 1 << 3  // Meta / Command
};

enum class KeyCode : uint32_t {
    Unknown = 0,
    Escape, Return, Backspace, Tab, Space,
    Left, Right, Up, Down,
    PageUp, PageDown, Home, End,
    F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
    // Teclas imprimibles representadas directamente por su punto de código ASCII/Unicode
    A = 'A', B = 'B', /* ... */ Z = 'Z',
    Num0 = '0', /* ... */ Num9 = '9',
    // Símbolos estándar
    Colon = ':', Slash = '/', Question = '?'
};

struct SioyekKeyEvent {
    bool is_press;          // true = press, false = release
    bool is_auto_repeat;
    KeyCode code;
    uint32_t modifiers;     // Máscara de bits de KeyModifier
    uint32_t unicode_char;  // Carácter UTF-32 resultante (para entrada de texto)
};

struct SioyekMouseEvent {
    enum class Type { Press, Release, Move };
    enum class Button { None, Left, Middle, Right };
    Type type;
    Button button;
    int x, y;               // Coordenadas en píxeles de ventana
    uint32_t modifiers;
};

struct SioyekWheelEvent {
    float delta_x;
    float delta_y;
    int x, y;
    uint32_t modifiers;
};
```

---

## 6. Pequeño Plan de Porteo 4: Desacople de Entrada y Normalización de Eventos

### Hito 4.1: Adaptación de `InputParseTreeNode` a Códigos Canónicos
- **Objetivo:** Eliminar dependencias de `QKeyEvent` y `Qt::Key_*` dentro de `input.h` e `input.cpp`.
- **Acción Técnica:**
  1. Modificar la firma de `InputHandler::handle_key`:
     ```cpp
     std::unique_ptr<Command> InputHandler::handle_key(
         MainWidget* w,
         KeyCode key_code,
         uint32_t unicode_char,
         uint32_t modifiers,
         bool is_auto_repeat,
         int* num_repeats);
     ```
  2. Sustituir las comparaciones con `Qt::Key::Key_0` por `KeyCode::Num0` o valores enteros canónicos.
  3. Desvincular el parsing de nombres de teclas en `keys.config` (cadenas como `<C-a>`, `<escape>`, `<backspace>`) para que asignen directamente constantes `KeyCode` en lugar de enums de Qt.

### Hito 4.2: Implementación de la Capa de Traducción de Teclado (X11 / Linux)
- **Objetivo:** Traducir eventos nativos del servidor X11 a `SioyekKeyEvent`.
- **Acción Técnica:**
  1. En el bucle de eventos nativo de X11 (`XNextEvent`):
     - `KeyPress` / `KeyRelease`:
       - Invocar `XLookupString` o `Xutf8LookupString` con el contexto `XIC` (X Input Context) para obtener tanto el `KeySym` como el carácter UTF-8.
       - Extraer la máscara de modificadores del campo `state`:
         - `ShiftMask` -> `KeyModifier::Shift`
         - `ControlMask` -> `KeyModifier::Control`
         - `Mod1Mask` -> `KeyModifier::Alt`
         - `Mod4Mask` -> `KeyModifier::Super`
       - Mapear el `KeySym` de X11 (`XK_Escape`, `XK_Return`, `XK_BackSpace`, `XK_Left`, etc.) a `KeyCode`.
  2. Despachar el evento traducido directamente hacia `MainWidget::on_key_event(event)`.

### Hito 4.3: Desacople de Eventos de Ratón y Rueda
- **Objetivo:** Reemplazar `QMouseEvent` y `QWheelEvent` en `main_widget.cpp`.
- **Acción Técnica:**
  1. Convertir `MainWidget::mousePressEvent(QMouseEvent*)` en `MainWidget::on_mouse_press(const SioyekMouseEvent&)`.
  2. Reemplazar `event->pos().x()` y `event->pos().y()` por las coordenadas nativas `event.x` y `event.y`.
  3. En eventos X11:
     - `ButtonPress` con botones 4 y 5 mapean directamente a `SioyekWheelEvent` con `delta_y = +1.0` o `-1.0`.
     - `MotionNotify` mapea directamente a `SioyekMouseEvent::Type::Move`.
  4. La lógica interna de cálculo de selección de texto, rectángulos y zoom en PDF no cambia en absoluto, ya que opera sobre coordenadas absolutas de documento ya calculadas con MuPDF.
