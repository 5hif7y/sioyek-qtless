#include "OpenWithApplication.h"
#include "RunGuard.h"
#include "main_widget.h"
#include "pdf_view_opengl_widget.h"
#include "platform/sdl_window.h"
#include "status_bar.h"
#include "text_renderer.h"
#include "ui.h"
#include "config.h"
#include <algorithm>
#include <iostream>
#include <SDL2/SDL.h>

namespace {
struct FlatSelectorRow {
    QModelIndex index;
    std::wstring left_text;
    std::wstring right_text;
    int depth = 0;
};

void flatten_model_rows(QAbstractItemModel* model, const QModelIndex& parent, int depth, std::vector<FlatSelectorRow>& out, size_t max_rows = 2000) {
    if (!model || out.size() >= max_rows) return;
    int n_rows = model->rowCount(parent);
    int n_cols = std::max(1, model->columnCount(parent));
    for (int r = 0; r < n_rows && out.size() < max_rows; ++r) {
        QModelIndex idx0 = model->index(r, 0, parent);
        if (!idx0.isValid()) continue;
        FlatSelectorRow row;
        row.index = idx0;
        row.depth = depth;
        row.left_text = model->data(idx0, 0).toString().toStdWString();
        if (n_cols > 1) {
            QModelIndex idx_last = model->index(r, n_cols - 1, parent);
            if (idx_last.isValid()) {
                row.right_text = model->data(idx_last, 0).toString().toStdWString();
            }
        }
        out.push_back(std::move(row));
        if (model->rowCount(idx0) > 0) {
            flatten_model_rows(model, idx0, depth + 1, out, max_rows);
        }
    }
}

BaseSelectorWidget* active_selector(MainWidget* mw) {
    if (!mw || mw->current_widget_stack.empty()) return nullptr;
    QWidget* top = mw->current_widget_stack.back();
    if (!top || !top->isVisible()) return nullptr;
    return dynamic_cast<BaseSelectorWidget*>(top);
}

int find_selected_flat_row(const std::vector<FlatSelectorRow>& rows, QAbstractItemView* view) {
    if (rows.empty() || !view) return -1;
    QModelIndex cur = view->currentIndex();
    if (!cur.isValid() && view->selectionModel()) {
        cur = view->selectionModel()->currentIndex();
    }
    if (cur.isValid()) {
        for (size_t i = 0; i < rows.size(); ++i) {
            if (rows[i].index == cur) return static_cast<int>(i);
        }
        // Fallback: match by row number for flat models where initial index came from source model
        if (cur.row() >= 0 && cur.row() < static_cast<int>(rows.size())) {
            return cur.row();
        }
    }
    return 0;
}
} // namespace

extern std::vector<MainWidget*> windows;
extern int MAIN_WINDOW_SIZE[2];
extern int SINGLE_MAIN_WINDOW_SIZE[2];
extern int FONT_SIZE;
extern int STATUS_BAR_FONT_SIZE;
extern float STATUS_BAR_COLOR[3];
extern float STATUS_BAR_TEXT_COLOR[3];

int OpenWithApplication::exec() {
    if (windows.empty() || windows[0] == nullptr) {
        std::cerr << "OpenWithApplication: No windows available to run.\n";
        return 0;
    }

    MainWidget* main_widget = windows[0];
    QMetaObject::set_main_thread();

    // Determine initial window size
    int win_w = 1024;
    int win_h = 768;
    if (SINGLE_MAIN_WINDOW_SIZE[0] > 0 && SINGLE_MAIN_WINDOW_SIZE[1] > 0) {
        win_w = SINGLE_MAIN_WINDOW_SIZE[0];
        win_h = SINGLE_MAIN_WINDOW_SIZE[1];
    } else if (MAIN_WINDOW_SIZE[0] > 0 && MAIN_WINDOW_SIZE[1] > 0) {
        win_w = MAIN_WINDOW_SIZE[0];
        win_h = MAIN_WINDOW_SIZE[1];
    }

    std::cout << "[Sioyek SDL2] Initializing SDL Window (" << win_w << "x" << win_h << ")...\n";
    SdlWindow sdl_win;
    if (!sdl_win.init("Sioyek", win_w, win_h)) {
        std::cerr << "OpenWithApplication: Failed to initialize SDL window.\n";
        return 1;
    }

    // Initialize OpenGL state for the main widget
    sdl_win.make_current();

    PdfViewOpenGLWidget* gl_widget = main_widget->get_opengl_widget();
    if (gl_widget) {
        gl_widget->init_gl();
        gl_widget->resize_gl(sdl_win.get_drawable_width(), sdl_win.get_drawable_height());
    }

    // Initialize native FreeType2 text renderer, QPainter overlay backend, and status bar
    TextRenderer text_renderer;
    int bar_font_size = (STATUS_BAR_FONT_SIZE > 0) ? STATUS_BAR_FONT_SIZE
                        : ((FONT_SIZE > 0) ? FONT_SIZE : 16);
    bool text_ready = text_renderer.init("", bar_font_size);

    struct TextRendererPainterBackend : public QPainterBackend {
        TextRenderer* tr;
        explicit TextRendererPainterBackend(TextRenderer* t) : tr(t) {}
        void draw_rect(float x, float y, float w, float h,
                       float r, float g, float b, float a,
                       int vw, int vh) override {
            tr->draw_rect(x, y, w, h, r, g, b, a, vw, vh);
        }
        void draw_text(const std::wstring& text, float x, float y,
                       float r, float g, float b, float a,
                       int vw, int vh) override {
            tr->draw_text(text, x, y, r, g, b, a, vw, vh);
        }
        float measure_text(const std::wstring& text) override {
            return tr->get_text_width(text);
        }
        int font_height() const override { return tr->get_font_height(); }
        int font_ascent() const override { return tr->get_font_ascent(); }
    } painter_backend(&text_renderer);

    StatusBar status_bar;
    status_bar.set_colors(STATUS_BAR_COLOR[0], STATUS_BAR_COLOR[1], STATUS_BAR_COLOR[2], 0.95f,
                          STATUS_BAR_TEXT_COLOR[0], STATUS_BAR_TEXT_COLOR[1], STATUS_BAR_TEXT_COLOR[2], 1.0f);

    auto render_frame = [&]() {
        if (!gl_widget) return;
        int dw = sdl_win.get_drawable_width();
        int dh = sdl_win.get_drawable_height();
        float dpi = sdl_win.get_dpi_scale();
        main_widget->dpi_scale = dpi;
        gl_widget->dpi_scale = dpi;
        QPainter::set_active_backend(text_ready ? &painter_backend : nullptr, dw, dh, dpi);

        gl_widget->paint_gl();

        if (text_ready) {
            glViewport(0, 0, dw, dh);

            // Render bottom bipartite status bar
            bool show_bar = !main_widget->status_label || main_widget->status_label->isVisible();
            status_bar.set_visible(show_bar);
            if (show_bar) {
                if (main_widget->status_label_left) {
                    status_bar.set_left_text(main_widget->status_label_left->text().toStdWString());
                }
                if (main_widget->status_label_right) {
                    status_bar.set_right_text(main_widget->status_label_right->text().toStdWString());
                }
                status_bar.render(&text_renderer, dw, dh);
            }

            // Render top command input bar when active (e.g. ':', '/', 'f')
            if (main_widget->text_command_line_edit_container &&
                main_widget->text_command_line_edit_container->isVisible()) {
                int cmd_h = text_renderer.get_font_height() + 12;
                text_renderer.draw_rect(0.0f, 0.0f,
                                        static_cast<float>(dw), static_cast<float>(cmd_h),
                                        STATUS_BAR_COLOR[0], STATUS_BAR_COLOR[1], STATUS_BAR_COLOR[2], 0.95f,
                                        dw, dh);
                std::wstring prompt;
                if (main_widget->text_command_line_edit_label) {
                    prompt += main_widget->text_command_line_edit_label->text().toStdWString();
                }
                if (main_widget->text_command_line_edit) {
                    prompt += main_widget->text_command_line_edit->text().toStdWString();
                }
                prompt += L"_";
                float baseline_y = 6.0f + static_cast<float>(text_renderer.get_font_ascent());
                text_renderer.draw_text(prompt, 10.0f, baseline_y,
                                        STATUS_BAR_TEXT_COLOR[0], STATUS_BAR_TEXT_COLOR[1], STATUS_BAR_TEXT_COLOR[2], 1.0f,
                                        dw, dh);
            }

            // Render active modal selector overlay (CommandSelector, TOC, Bookmarks, FileSelector, etc.)
            if (BaseSelectorWidget* sel = active_selector(main_widget)) {
                QAbstractItemView* view = sel->get_view();
                QAbstractItemModel* model = view ? view->model() : nullptr;
                std::vector<FlatSelectorRow> rows;
                if (model) {
                    flatten_model_rows(model, QModelIndex(), 0, rows);
                }
                int sel_idx = find_selected_flat_row(rows, view);

                // Translucent dim backdrop
                text_renderer.draw_rect(0.0f, 0.0f, static_cast<float>(dw), static_cast<float>(dh),
                                        0.0f, 0.0f, 0.0f, 0.45f, dw, dh);

                float pad = 12.0f;
                float box_w = std::max(320.0f, static_cast<float>(dw) * 0.78f);
                float box_h = std::max(220.0f, static_cast<float>(dh) * 0.72f);
                float box_x = (static_cast<float>(dw) - box_w) * 0.5f;
                float box_y = (static_cast<float>(dh) - box_h) * 0.5f;

                // Modal panel + border
                text_renderer.draw_rect(box_x - 2.0f, box_y - 2.0f, box_w + 4.0f, box_h + 4.0f,
                                        0.45f, 0.55f, 0.75f, 0.9f, dw, dh);
                text_renderer.draw_rect(box_x, box_y, box_w, box_h,
                                        0.10f, 0.11f, 0.14f, 0.96f, dw, dh);

                int fh = text_renderer.get_font_height();
                int asc = text_renderer.get_font_ascent();
                float row_h = static_cast<float>(fh + 10);

                // Search input header bar
                text_renderer.draw_rect(box_x, box_y, box_w, row_h + 4.0f,
                                        0.16f, 0.18f, 0.23f, 1.0f, dw, dh);
                std::wstring query = sel->get_line_edit() ? sel->get_line_edit()->text().toStdWString() : L"";
                std::wstring header_left = L"> " + query + L"_";
                std::wstring header_right = L"[" + std::to_wstring(rows.empty() ? 0 : (sel_idx + 1)) +
                                            L"/" + std::to_wstring(rows.size()) + L"]";
                float hdr_baseline = box_y + 6.0f + static_cast<float>(asc);
                text_renderer.draw_text(header_left, box_x + pad, hdr_baseline,
                                        0.95f, 0.97f, 1.0f, 1.0f, dw, dh);
                float hr_w = text_renderer.get_text_width(header_right);
                text_renderer.draw_text(header_right, box_x + box_w - pad - hr_w, hdr_baseline,
                                        0.65f, 0.72f, 0.85f, 1.0f, dw, dh);

                // Visible scrollable rows
                float list_top = box_y + row_h + 8.0f;
                float list_h = std::max(0.0f, box_h - (row_h + 12.0f));
                int max_visible = std::max(1, static_cast<int>(list_h / row_h));
                int start_row = 0;
                if (sel_idx >= max_visible) {
                    start_row = sel_idx - max_visible + 1;
                }
                int end_row = std::min(static_cast<int>(rows.size()), start_row + max_visible);

                for (int i = start_row; i < end_row; ++i) {
                    float ry = list_top + static_cast<float>(i - start_row) * row_h;
                    bool is_sel = (i == sel_idx);
                    if (is_sel) {
                        text_renderer.draw_rect(box_x + 4.0f, ry, box_w - 8.0f, row_h - 1.0f,
                                                0.23f, 0.36f, 0.58f, 0.95f, dw, dh);
                    }
                    float baseline = ry + 4.0f + static_cast<float>(asc);
                    float indent = static_cast<float>(rows[i].depth) * 16.0f;
                    std::wstring left = rows[i].left_text;
                    std::wstring right = rows[i].right_text;
                    float right_w = right.empty() ? 0.0f : text_renderer.get_text_width(right);
                    float avail_left = box_w - 2.0f * pad - indent - (right.empty() ? 0.0f : right_w + 16.0f);
                    if (avail_left > 20.0f && text_renderer.get_text_width(left) > avail_left) {
                        while (left.size() > 3 && text_renderer.get_text_width(left + L"...") > avail_left) {
                            left.pop_back();
                        }
                        left += L"...";
                    }
                    float cr = is_sel ? 1.0f : 0.86f;
                    float cg = is_sel ? 1.0f : 0.88f;
                    float cb = is_sel ? 1.0f : 0.92f;
                    text_renderer.draw_text(left, box_x + pad + indent, baseline, cr, cg, cb, 1.0f, dw, dh);
                    if (!right.empty()) {
                        text_renderer.draw_text(right, box_x + box_w - pad - right_w, baseline,
                                                0.72f, 0.80f, 0.92f, 1.0f, dw, dh);
                    }
                }
            }
        }

        sdl_win.swap_buffers();
    };

    main_widget->resize(win_w, win_h);
    QResizeEvent initial_resize_ev(win_w, win_h);
    main_widget->resizeEvent(&initial_resize_ev);
    main_widget->validate_render();
    render_frame();

    std::cout << "[Sioyek SDL2] Window ready, entering event loop. should_quit="
              << (main_widget->should_quit ? (*main_widget->should_quit) : -1) << "\n";

    bool running = true;
    SDL_Event event;
    std::string last_window_title = "Sioyek";

    while (running) {
        // Check if main_widget has requested exit
        if (main_widget->should_quit && *(main_widget->should_quit)) {
            std::cout << "[Sioyek SDL2] Exiting: main_widget requested should_quit.\n";
            running = false;
            break;
        }

        // Wait for events with a timeout so timers and renders can still run smoothly
        if (SDL_WaitEventTimeout(&event, 16)) {
            do {
                switch (event.type) {
                case SDL_QUIT:
                    std::cout << "[Sioyek SDL2] Exiting: SDL_QUIT received.\n";
                    running = false;
                    break;

                case SDL_WINDOWEVENT: {
                    if (event.window.event == SDL_WINDOWEVENT_RESIZED ||
                        event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                        sdl_win.update_size();
                        int new_w = sdl_win.get_width();
                        int new_h = sdl_win.get_height();
                        main_widget->resize(new_w, new_h);
                        QResizeEvent rev(new_w, new_h);
                        main_widget->resizeEvent(&rev);
                        if (gl_widget) {
                            gl_widget->resize(new_w, new_h);
                            gl_widget->resize_gl(sdl_win.get_drawable_width(), sdl_win.get_drawable_height());
                        }
                        main_widget->validate_render();
                    } else if (event.window.event == SDL_WINDOWEVENT_EXPOSED) {
                        main_widget->invalidate_render();
                    } else if (event.window.event == SDL_WINDOWEVENT_FOCUS_GAINED) {
                        main_widget->focused = true;
                    } else if (event.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                        main_widget->focused = false;
                    } else if (event.window.event == SDL_WINDOWEVENT_CLOSE) {
                        std::cout << "[Sioyek SDL2] Exiting: SDL_WINDOWEVENT_CLOSE received.\n";
                        running = false;
                    }
                    break;
                }

                case SDL_KEYDOWN: {
                    SDL_Keycode sym = event.key.keysym.sym;
                    Uint16 mod = event.key.keysym.mod;
                    bool shift = (mod & KMOD_SHIFT) != 0;
                    bool ctrl  = (mod & KMOD_CTRL)  != 0;
                    bool alt   = (mod & KMOD_ALT)   != 0;
                    bool gui   = (mod & KMOD_GUI)   != 0;

                    // Handle keyboard navigation and fuzzy filtering for active modal selector
                    if (BaseSelectorWidget* sel = active_selector(main_widget)) {
                        QAbstractItemView* view = sel->get_view();
                        QAbstractItemModel* model = view ? view->model() : nullptr;
                        auto move_flat_selection = [&](int delta) {
                            if (!view || !model) return;
                            std::vector<FlatSelectorRow> rows;
                            flatten_model_rows(model, QModelIndex(), 0, rows);
                            if (rows.empty()) return;
                            int cur = find_selected_flat_row(rows, view);
                            int next = cur + delta;
                            int n = static_cast<int>(rows.size());
                            if (next < 0) next = (delta == -1) ? (n - 1) : 0;
                            if (next >= n) next = (delta == 1) ? 0 : (n - 1);
                            view->setCurrentIndex(rows[next].index);
                            main_widget->invalidate_render();
                        };

                        if (sym == SDLK_ESCAPE) {
                            main_widget->handle_escape();
                            main_widget->invalidate_render();
                            break;
                        } else if (sym == SDLK_RETURN || sym == SDLK_KP_ENTER) {
                            if (view && model) {
                                std::vector<FlatSelectorRow> rows;
                                flatten_model_rows(model, QModelIndex(), 0, rows);
                                int cur = find_selected_flat_row(rows, view);
                                if (cur >= 0 && cur < static_cast<int>(rows.size())) {
                                    view->setCurrentIndex(rows[cur].index);
                                }
                            }
                            sel->simulate_select();
                            main_widget->invalidate_render();
                            break;
                        } else if (sym == SDLK_DOWN || (sym == SDLK_TAB && !shift) || (ctrl && (sym == SDLK_n || sym == SDLK_j))) {
                            move_flat_selection(1);
                            break;
                        } else if (sym == SDLK_UP || (sym == SDLK_TAB && shift) || (ctrl && (sym == SDLK_p || sym == SDLK_k))) {
                            move_flat_selection(-1);
                            break;
                        } else if (sym == SDLK_PAGEDOWN) {
                            move_flat_selection(10);
                            break;
                        } else if (sym == SDLK_PAGEUP) {
                            move_flat_selection(-10);
                            break;
                        } else if (sym == SDLK_HOME) {
                            move_flat_selection(-100000);
                            break;
                        } else if (sym == SDLK_END) {
                            move_flat_selection(100000);
                            break;
                        } else if (sym == SDLK_BACKSPACE) {
                            if (QLineEdit* le = sel->get_line_edit()) {
                                QString s = le->text();
                                s.chop(1);
                                sel->apply_filter_text(s);
                                main_widget->invalidate_render();
                            }
                            break;
                        } else if (sym >= 32 && sym < 127 && !ctrl && !alt && !gui) {
                            char ch = static_cast<char>(sym);
                            if (shift) {
                                if (ch >= 'a' && ch <= 'z') ch = ch - 'a' + 'A';
                                else {
                                    switch (ch) {
                                        case '1': ch = '!'; break;
                                        case '2': ch = '@'; break;
                                        case '3': ch = '#'; break;
                                        case '4': ch = '$'; break;
                                        case '5': ch = '%'; break;
                                        case '6': ch = '^'; break;
                                        case '7': ch = '&'; break;
                                        case '8': ch = '*'; break;
                                        case '9': ch = '('; break;
                                        case '0': ch = ')'; break;
                                        case '-': ch = '_'; break;
                                        case '=': ch = '+'; break;
                                        case '[': ch = '{'; break;
                                        case ']': ch = '}'; break;
                                        case '\\': ch = '|'; break;
                                        case ';': ch = ':'; break;
                                        case '\'': ch = '"'; break;
                                        case ',': ch = '<'; break;
                                        case '.': ch = '>'; break;
                                        case '/': ch = '?'; break;
                                        case '`': ch = '~'; break;
                                    }
                                }
                            }
                            if (QLineEdit* le = sel->get_line_edit()) {
                                QString s = le->text();
                                s.push_back(ch);
                                sel->apply_filter_text(s);
                                main_widget->invalidate_render();
                            }
                            break;
                        }
                        break;
                    }

                    // Handle text input for command line edit if visible
                    if (main_widget->text_command_line_edit_container &&
                        main_widget->text_command_line_edit_container->isVisible()) {
                        if (sym == SDLK_ESCAPE) {
                            main_widget->handle_escape();
                            break;
                        } else if (sym == SDLK_RETURN || sym == SDLK_KP_ENTER) {
                            main_widget->text_command_line_edit_container->hide();
                            main_widget->setFocus();
                            main_widget->handle_pending_text_command(main_widget->text_command_line_edit->text().toStdWString());
                            break;
                        } else if (sym == SDLK_BACKSPACE) {
                            QString s = main_widget->text_command_line_edit->text();
                            s.chop(1);
                            main_widget->text_command_line_edit->setText(s);
                            main_widget->handle_command_text_change(s);
                            main_widget->invalidate_render();
                            break;
                        }
                        // Other keys in command mode: if printable, append
                        if (sym >= 32 && sym < 127 && !ctrl && !alt && !gui) {
                            char ch = static_cast<char>(sym);
                            if (shift) {
                                if (ch >= 'a' && ch <= 'z') ch = ch - 'a' + 'A';
                                else {
                                    switch (ch) {
                                        case '1': ch = '!'; break;
                                        case '2': ch = '@'; break;
                                        case '3': ch = '#'; break;
                                        case '4': ch = '$'; break;
                                        case '5': ch = '%'; break;
                                        case '6': ch = '^'; break;
                                        case '7': ch = '&'; break;
                                        case '8': ch = '*'; break;
                                        case '9': ch = '('; break;
                                        case '0': ch = ')'; break;
                                        case '-': ch = '_'; break;
                                        case '=': ch = '+'; break;
                                        case '[': ch = '{'; break;
                                        case ']': ch = '}'; break;
                                        case '\\': ch = '|'; break;
                                        case ';': ch = ':'; break;
                                        case '\'': ch = '"'; break;
                                        case ',': ch = '<'; break;
                                        case '.': ch = '>'; break;
                                        case '/': ch = '?'; break;
                                        case '`': ch = '~'; break;
                                    }
                                }
                            }
                            QString s = main_widget->text_command_line_edit->text();
                            s.push_back(ch);
                            main_widget->text_command_line_edit->setText(s);
                            main_widget->handle_command_text_change(s);
                            main_widget->invalidate_render();
                            break;
                        }
                    }

                    // Map key text
                    std::wstring txt = L"";
                    int key_code = sym;
                    if (sym >= 32 && sym < 127) {
                        char ch = static_cast<char>(sym);
                        if (shift) {
                            if (ch >= 'a' && ch <= 'z') {
                                ch = ch - 'a' + 'A';
                                key_code = ch;
                            } else {
                                switch (ch) {
                                    case '1': ch = '!'; break;
                                    case '2': ch = '@'; break;
                                    case '3': ch = '#'; break;
                                    case '4': ch = '$'; break;
                                    case '5': ch = '%'; break;
                                    case '6': ch = '^'; break;
                                    case '7': ch = '&'; break;
                                    case '8': ch = '*'; break;
                                    case '9': ch = '('; break;
                                    case '0': ch = ')'; break;
                                    case '-': ch = '_'; break;
                                    case '=': ch = '+'; break;
                                    case '[': ch = '{'; break;
                                    case ']': ch = '}'; break;
                                    case '\\': ch = '|'; break;
                                    case ';': ch = ':'; break;
                                    case '\'': ch = '"'; break;
                                    case ',': ch = '<'; break;
                                    case '.': ch = '>'; break;
                                    case '/': ch = '?'; break;
                                    case '`': ch = '~'; break;
                                }
                                key_code = ch;
                            }
                        }
                        txt = std::wstring(1, static_cast<wchar_t>(ch));
                    }

                    QKeyEvent ke(key_code, txt, shift, ctrl, alt, gui);
                    main_widget->keyPressEvent(&ke);
                    break;
                }

                case SDL_KEYUP: {
                    SDL_Keycode sym = event.key.keysym.sym;
                    Uint16 mod = event.key.keysym.mod;
                    bool shift = (mod & KMOD_SHIFT) != 0;
                    bool ctrl  = (mod & KMOD_CTRL)  != 0;
                    bool alt   = (mod & KMOD_ALT)   != 0;
                    bool gui   = (mod & KMOD_GUI)   != 0;

                    QKeyEvent ke(sym, L"", shift, ctrl, alt, gui);
                    main_widget->keyReleaseEvent(&ke);
                    break;
                }

                case SDL_MOUSEBUTTONDOWN: {
                    int btn = Qt::NoButton;
                    if (event.button.button == SDL_BUTTON_LEFT)   btn = Qt::LeftButton;
                    if (event.button.button == SDL_BUTTON_RIGHT)  btn = Qt::RightButton;
                    if (event.button.button == SDL_BUTTON_MIDDLE) btn = Qt::MiddleButton;
                    if (event.button.button == SDL_BUTTON_X1)     btn = Qt::XButton1;
                    if (event.button.button == SDL_BUTTON_X2)     btn = Qt::XButton2;

                    QMouseEvent me(event.button.x, event.button.y, btn,
                                   static_cast<int>(QGuiApplication::mouseButtons()),
                                   QGuiApplication::keyboardModifiers());
                    if (event.button.clicks >= 2) {
                        main_widget->mouseDoubleClickEvent(&me);
                    } else {
                        main_widget->mousePressEvent(&me);
                    }
                    break;
                }

                case SDL_MOUSEBUTTONUP: {
                    int btn = Qt::NoButton;
                    if (event.button.button == SDL_BUTTON_LEFT)   btn = Qt::LeftButton;
                    if (event.button.button == SDL_BUTTON_RIGHT)  btn = Qt::RightButton;
                    if (event.button.button == SDL_BUTTON_MIDDLE) btn = Qt::MiddleButton;
                    if (event.button.button == SDL_BUTTON_X1)     btn = Qt::XButton1;
                    if (event.button.button == SDL_BUTTON_X2)     btn = Qt::XButton2;

                    QMouseEvent me(event.button.x, event.button.y, btn,
                                   static_cast<int>(QGuiApplication::mouseButtons()),
                                   QGuiApplication::keyboardModifiers());
                    main_widget->mouseReleaseEvent(&me);
                    break;
                }

                case SDL_MOUSEMOTION: {
                    QMouseEvent me(event.motion.x, event.motion.y, Qt::NoButton,
                                   static_cast<int>(QGuiApplication::mouseButtons()),
                                   QGuiApplication::keyboardModifiers());
                    main_widget->mouseMoveEvent(&me);
                    break;
                }

                case SDL_MOUSEWHEEL: {
                    int mx = 0, my = 0;
                    SDL_GetMouseState(&mx, &my);
                    int dx = event.wheel.x * 120;
                    int dy = event.wheel.y * 120;
                    if (event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) {
                        dx = -dx;
                        dy = -dy;
                    }
                    QWheelEvent we(dx, dy, mx, my, QGuiApplication::keyboardModifiers());
                    main_widget->wheelEvent(&we);
                    break;
                }

                case SDL_DROPFILE: {
                    char* dropped_file = event.drop.file;
                    if (dropped_file) {
                        QString qpath = QString::fromStdString(dropped_file);
                        if (file_ready) {
                            file_ready(qpath);
                        } else {
                            main_widget->open_document(qpath.toStdWString());
                        }
                        SDL_free(dropped_file);
                    }
                    break;
                }

                default:
                    break;
                }
            } while (SDL_PollEvent(&event));
        }

        // Drain cross-thread QMetaObject::invokeMethod callbacks on main thread
        QMetaObject::process_pending_invocations();

        // Poll single-instance UNIX socket IPC (CLI forwarding, SyncTeX forward search)
        if (run_guard) {
            run_guard->poll_events();
        }

        // Poll inotify file-system watchers (live reload of prefs_user.config / keys_user.config)
        QFileSystemWatcher::poll_all();

        // Propagate document/window title changes to the SDL window
        {
            std::string cur_title = main_widget->windowTitle().toStdString();
            if (!cur_title.empty() && cur_title != last_window_title) {
                sdl_win.set_title(cur_title);
                last_window_title = cur_title;
            }
        }

        // Process periodic timers (validation interval, etc.)
        QTimer::process_all_timers();

        // Render frame if needed (either async invalidation or direct validate_render()/update())
        if (main_widget->is_render_invalidated ||
            main_widget->needs_repaint ||
            (gl_widget && gl_widget->needs_repaint)) {
            if (main_widget->is_render_invalidated) {
                main_widget->validate_render();
            }
            main_widget->needs_repaint = false;
            if (gl_widget) {
                gl_widget->needs_repaint = false;
            }
            render_frame();
        }
        // Drain deferred deleteLater() queues safely after event/render processing
        QObject::process_deferred_deletes();
        QTimer::process_deferred_deletes();
    }

    // Persist reading position, SQLite state, and auto.config before shutting down
    {
        QCloseEvent close_ev;
        main_widget->closeEvent(&close_ev);
    }

    QPainter::set_active_backend(nullptr, 0, 0, 1.0f);
    QObject::process_deferred_deletes();
    QTimer::process_deferred_deletes();
    sdl_win.destroy();
    return 0;
}
