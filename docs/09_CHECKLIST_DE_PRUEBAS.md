# Checklist de pruebas — porte sin Qt instalado

**Fecha:** 28 de septiembre de 2026
**Contexto:** `sioyek-git 2.0.0.r1158.gd0b2c191-1` instalado desde el paquete propio, sustituyendo al Sioyek con Qt.
**Documento base:** `08_RIESGOS_Y_LIMITACIONES_DEL_PORTE.md`

---

## 0. Antes de empezar

### 0.1 Haz copia de seguridad de tus datos

```bash
cp -a ~/.local/share/sioyek ~/.local/share/sioyek.bak-$(date +%F)
```

**Por qué importa:** hay un fallo detectado (§1.2 de `docs/08`) por el que el porte puede escribir valores corruptos en `auto.config` al cerrarse limpiamente. Tu `auto.config` actual lo escribió la versión con Qt y está bien; si el porte lo sobrescribe mal, querrás poder restaurarlo. Con 4 ficheros, la copia es gratis.

Si no ves nada raro tras las pruebas, puedes borrar la copia.

### 0.2 Usa estas teclas, no las que sugiera la intuición

**Esto me hizo perder una sesión entera de pruebas:** `j`, `k`, `<up>` y `<down>` **no hacen scroll**. En `keys.config` están redefinidas a `move_visual_mark_up`/`move_visual_mark_down`, que **solo funcionan si hay una marca visual puesta** (clic derecho, o el comando `visual_mark_under_cursor`). Si las pulsas sin marca, no pasa nada — y es correcto que no pase nada.

Las teclas reales de scroll son:

| Acción | Tecla |
|---|---|
| Bajar una pantalla | `<espacio>` |
| Subir una pantalla | `<S-espacio>` |
| Igual, alternativas | `<pagedown>` / `<pageup>` |
| Página siguiente/anterior | `<Ctrl-pagedown>` / `<Ctrl-pageup>` |
| Primera página | `gg` |
| Ir a página N | `NNgg` (p. ej. `31gg`) |
| Última página | `<S-g>` o `<End>` |

Otras que usarás aquí:

| Acción | Tecla |
|---|---|
| Abrir documento | `o` |
| Buscar | `/` o `<Ctrl-f>` |
| Índice (TOC) | `t` |
| Añadir marcador | `b` |
| Añadir resaltado | `h` |
| Copiar | `<Ctrl-c>` |
| Paleta de comandos | `:` |
| Modo oscuro | `<f8>` |
| Ajustar a ancho | `<f9>` |
| Zoom | `+` / `-` |

---

## 1. Confirmar los fallos predichos en `docs/08`

Son predicciones **falsables**: si alguna funciona, el análisis se equivocaba y conviene saberlo. Todas deberían fallar.

- [ ] **Diálogos de fichero** — pulsa `o` y elige abrir por diálogo. **Esperado: no ocurre nada**, el comando queda pendiente. (`QFileDialog` devuelve vacío.)
- [ ] **Inverse search** — `<Ctrl>` + clic sobre el texto. **Esperado: no abre el editor.** (`QProcess::startDetached` finge éxito.)
- [ ] **Índice** — pulsa `t`. **Esperado: ventana vacía o nada.** (Los modelos de items devuelven 0 filas.)
- [ ] **Marcadores** — pulsa `b`. **Esperado: no aparece nada visible.** Ojo: puede que *sí* se guarde en SQLite; lo que no se ve es la ventana.
- [ ] **Paleta de comandos** — pulsa `:`. **Esperado: no aparece la lista de comandos.**
- [ ] **Buscar** — pulsa `/`, escribe `the`, `<Enter>`. **Esperado: no encuentra ni resalta nada.** Escribe en la barra y observa si el texto aparece.
- [ ] **Overlays** — abre un PDF con enlaces o añade un marcador. **Esperado: los rectángulos y descripciones de marcador son invisibles**, porque `QPainter` está vacío.
- [ ] **Barra de estado** — mira el borde inferior. **Esperado: no hay barra de estado en ningún momento.**
- [ ] **Copiar imagen** — comando de copiar captura al portapapeles. **Esperado: no copia nada.** (Copiar **texto** con `<Ctrl-c>` sí debería funcionar.)
- [ ] **Tema del sistema** — con `USE_SYSTEM_THEME` activo y el escritorio en oscuro. **Esperado: se fuerza el tema claro.**

## 2. Lo que NO pude verificar — el hueco de verdad

Esto es lo que más valor tiene: es funcionalidad básica que quedó sin comprobar porque bajo Xvfb con renderizado software las respuestas eran inconsistentes.

- [ ] **Scroll** — `<espacio>`, `<S-espacio>`, `<pagedown>`, `<pageup>`, rueda del ratón y touchpad.
- [ ] **Salto de página** — `gg`, `31gg`, `<S-g>`.
- [ ] **Zoom y ajuste** — `+`, `-`, `<f9>`, `<f10>`.
- [ ] **Modo oscuro** — `<f8>` y volver.
- [ ] **Selección de texto con el ratón** y copia con `<Ctrl-c>`, pegando luego en un editor.
- [ ] **Búsqueda** — si tras `<Enter>` funciona, comprueba resaltado y salto entre coincidencias.
- [ ] **Secuencias multi-tecla** — `gg`, `gc` (capítulo siguiente), `NNgg`. Esto ejercita el trie de comandos, que es el corazón de la navegación modal.
- [ ] **Deshacer trazos libres** — dibuja en dos páginas distintas y deshaz varias veces. **Predicción de `docs/08` §2.9: puede borrar el trazo equivocado.**
- [ ] **Título de la ventana** — ¿muestra el nombre del documento? Predicción: no cambia.

## 3. Funciones académicas (prometidas en el roadmap §1)

- [ ] **Marcadores y resaltados persistentes** — añade un marcador (`b`) y un resaltado (`h`) en un PDF, cierra **limpiamente** (`q`, no `kill`), y reabre. ¿Siguen ahí?
  - Si el guardado depende del temporizador periódico, puede que no se persista hasta cerrar. Es justo el fallo §1.1 de `docs/08`.
  - Comprueba después en la base de datos: `sqlite3 ~/.local/share/sioyek/shared.db "select count(*) from bookmarks;"`
- [ ] **Portal** (abrir definición en otro documento).
- [ ] **SyncTeX** — inverse search y forward search. Ojo: la inverse search ya está predicha como rota por `QProcess`; la forward search es otra ruta.
- [ ] **Copiar texto formateado / citas**.
- [ ] **`auto.config`** — tras cerrar limpiamente, comprueba si contiene `%1 %2`:
  ```bash
  cat ~/.local/share/sioyek/auto.config
  ```
  Si ves `single_main_window_size %1 %2` en vez de números, el fallo §1.2 se confirma. **Restaura la copia de seguridad si es así.**

## 4. Empaquetado en el sistema (esto ya lo verifiqué, reconfírmalo)

- [ ] `ldd /usr/bin/sioyek | grep -i qt` → vacío.
- [ ] `pacman -Q sioyek-git` → instalado.
- [ ] Rutas: con `sioyek tutorial.pdf`, el log de arranque debe mostrar `/etc/sioyek/prefs.config` y `/usr/share/sioyek/shaders`.
- [ ] Arranque con el tutorial: `sioyek tutorial.pdf` debe renderizar la página (esto sí lo verifiqué).

## 5. Comparación con el original (opcional)

Sustituiste el Sioyek con Qt, así que ya no está para comparar en vivo. **Pero los 11 paquetes `qt6` siguen instalados**, así que puedes reconstruirlo:

```bash
git -C ~/ANTIGRAVITY-DEV/sioyek-sin-qt/sioyek-git stash   # guarda tu PKGBUILD
# recuperar el PKGBUILD del AUR desde su git y construirlo aparte
```

Si no quieres ese trabajo, probablemente no haga falta: conoces cómo se comportaba antes.

## 6. Rendimiento (punto 3 de la Fase 5, sin hacer)

El roadmap prometía cifras concretas que **nadie ha medido**. Ojo: `/usr/bin/time` **no está instalado** en este sistema; usa el builtin de bash y `/proc`:

```bash
# Pico de memoria (VmHWM), tras arrancar y asentarse
sioyek tutorial.pdf & PID=$!
sleep 5
grep VmHWM /proc/$PID/status      # pico residente
grep VmRSS /proc/$PID/status      # residente actual
kill $PID
```

```bash
# Tiempo de arranque (builtin de bash)
time sioyek tutorial.pdf
```

Prometido en `docs/07` §4: ~35–50 MB en reposo, arranque 40–80 ms, binario 3–5 MB.

Ya comprobado: el binario empaquetado son **3,7 MB**, así que esa parte se cumple de sobra.

---

## 7. Cómo reportar

Para cada fallo, lo útil es: **qué tecla o acción**, **qué esperabas**, **qué pasó**, y si el proceso quedó vivo o se cerró. Si algo escupe un mensaje por consola, cópialo: el porte escribe bastante por `stderr`.

Si algo de la §1 **funciona**, dímelo: significa que el análisis de `docs/08` estaba equivocado en ese punto y hay que revisarlo.
