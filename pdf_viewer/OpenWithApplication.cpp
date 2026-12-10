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
#include <memory>
#include <SDL2/SDL.h>

extern std::vector<MainWidget*> windows;
extern int MAIN_WINDOW_SIZE[2];
extern int SINGLE_MAIN_WINDOW_SIZE[2];
extern int FONT_SIZE;
extern int STATUS_BAR_FONT_SIZE;
extern float STATUS_BAR_COLOR[3];
extern float STATUS_BAR_TEXT_COLOR[3];

namespace {
struct FlatSelectorRow {
    QModelIndex index;
    std::wstring left_text;
    std::wstring right_text;
    int depth = 0;
};

struct SelectorLayout {
    bool active = false;
    float box_x = 0, box_y = 0, box_w = 0, box_h = 0;
    float list_top = 0, row_h = 24;
    int start_row = 0;
    int visible_count = 0;
};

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
    void draw_rgba(const uint8_t* rgba, int img_w, int img_h,
                   float x, float y, float w, float h, float alpha,
                   int vw, int vh) override {
        tr->draw_rgba(rgba, img_w, img_h, x, y, w, h, alpha, vw, vh);
    }
    float measure_text(const std::wstring& text) override {
        return tr->get_text_width(text);
    }
    int font_height() const override { return tr->get_font_height(); }
    int font_ascent() const override { return tr->get_font_ascent(); }
};

struct WindowHost {
    MainWidget* widget = nullptr;
    SdlWindow sdl_win;
    TextRenderer text_renderer;
    std::unique_ptr<TextRendererPainterBackend> painter_backend;
    StatusBar status_bar;
    bool text_ready = false;
    std::string last_window_title = "Sioyek";
    SelectorLayout selector_layout;
};

void flatten_model_rows(QAbstractItemModel* model, const QModelIndex& parent, int depth,
                        std::vector<FlatSelectorRow>& out, size_t max_rows = 2000) {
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
        if (cur.row() >= 0 && cur.row() < static_cast<int>(rows.size())) {
            return cur.row();
        }
    }
    return 0;
}

void move_flat_selection(MainWidget* mw, BaseSelectorWidget* sel, int delta) {
    QAbstractItemView* view = sel ? sel->get_view() : nullptr;
    QAbstractItemModel* model = view ? view->model() : nullptr;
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
    mw->invalidate_render();
}

void render_window_host(WindowHost& host) {
    MainWidget* mw = host.widget;
    if (!mw) return;
    PdfViewOpenGLWidget* gl_widget = mw->get_opengl_widget();
    if (!gl_widget) return;

    host.sdl_win.make_current();
    int dw = host.sdl_win.get_drawable_width();
    int dh = host.sdl_win.get_drawable_height();
    float dpi = host.sdl_win.get_dpi_scale();
    mw->dpi_scale = dpi;
    gl_widget->dpi_scale = dpi;
    QPainter::set_active_backend(host.text_ready ? host.painter_backend.get() : nullptr, dw, dh, dpi);

    gl_widget->paint_gl();
    host.selector_layout.active = false;

    if (host.text_ready) {
        glViewport(0, 0, dw, dh);

        // 1. Bottom bipartite status bar
        bool show_bar = !mw->status_label || mw->status_label->isVisible();
        host.status_bar.set_visible(show_bar);
        int bar_h = show_bar ? host.status_bar.get_height(&host.text_renderer) : 0;
        if (show_bar) {
            if (mw->status_label_left) {
                host.status_bar.set_left_text(mw->status_label_left->text().toStdWString());
            }
            if (mw->status_label_right) {
                host.status_bar.set_right_text(mw->status_label_right->text().toStdWString());
            }
            host.status_bar.render(&host.text_renderer, dw, dh);
        }

        // 2. Vim chord command hints popup (bottom-right, above status bar)
        if (mw->command_hints_label && mw->command_hints_label->isVisible()) {
            std::wstring hint_text = mw->command_hints_label->text().toStdWString();
            if (!hint_text.empty()) {
                std::vector<std::wstring> lines;
                size_t pos = 0;
                while (pos <= hint_text.size()) {
                    size_t nl = hint_text.find(L'\n', pos);
                    if (nl == std::wstring::npos) {
                        lines.push_back(hint_text.substr(pos));
                        break;
                    }
                    lines.push_back(hint_text.substr(pos, nl - pos));
                    pos = nl + 1;
                }
                int fh = host.text_renderer.get_font_height();
                int asc = host.text_renderer.get_font_ascent();
                float line_step = static_cast<float>(fh + 4);
                float max_w = 0.0f;
                for (const auto& l : lines) {
                    max_w = std::max(max_w, host.text_renderer.get_text_width(l));
                }
                float pad = 10.0f;
                float box_w = std::min(static_cast<float>(dw) - 20.0f, max_w + 2.0f * pad);
                float box_h = static_cast<float>(lines.size()) * line_step + 2.0f * pad;
                float bx = static_cast<float>(dw) - box_w - 10.0f;
                float by = static_cast<float>(dh - bar_h) - box_h - 8.0f;
                if (by < 8.0f) by = 8.0f;
                host.text_renderer.draw_rect(bx - 1.0f, by - 1.0f, box_w + 2.0f, box_h + 2.0f,
                                             0.45f, 0.55f, 0.75f, 0.85f, dw, dh);
                host.text_renderer.draw_rect(bx, by, box_w, box_h,
                                             0.10f, 0.11f, 0.14f, 0.94f, dw, dh);
                for (size_t i = 0; i < lines.size(); ++i) {
                    float ly = by + pad + static_cast<float>(asc) + static_cast<float>(i) * line_step;
                    host.text_renderer.draw_text(lines[i], bx + pad, ly,
                                                 0.92f, 0.94f, 0.98f, 1.0f, dw, dh);
                }
            }
        }

        // 3. Top command input bar when active (':', '/', 'f', etc.)
        if (mw->text_command_line_edit_container &&
            mw->text_command_line_edit_container->isVisible()) {
            int cmd_h = host.text_renderer.get_font_height() + 12;
            host.text_renderer.draw_rect(0.0f, 0.0f,
                                         static_cast<float>(dw), static_cast<float>(cmd_h),
                                         STATUS_BAR_COLOR[0], STATUS_BAR_COLOR[1], STATUS_BAR_COLOR[2], 0.95f,
                                         dw, dh);
            std::wstring prompt;
            if (mw->text_command_line_edit_label) {
                prompt += mw->text_command_line_edit_label->text().toStdWString();
            }
            if (mw->text_command_line_edit) {
                prompt += mw->text_command_line_edit->text().toStdWString();
            }
            prompt += L"_";
            float baseline_y = 6.0f + static_cast<float>(host.text_renderer.get_font_ascent());
            host.text_renderer.draw_text(prompt, 10.0f, baseline_y,
                                         STATUS_BAR_TEXT_COLOR[0], STATUS_BAR_TEXT_COLOR[1], STATUS_BAR_TEXT_COLOR[2], 1.0f,
                                         dw, dh);
        }

        // 4. Floating modal selector overlay (CommandSelector, TOC, Bookmarks, FileSelector, etc.)
        if (BaseSelectorWidget* sel = active_selector(mw)) {
            QAbstractItemView* view = sel->get_view();
            QAbstractItemModel* model = view ? view->model() : nullptr;
            std::vector<FlatSelectorRow> rows;
            if (model) {
                flatten_model_rows(model, QModelIndex(), 0, rows);
            }
            int sel_idx = find_selected_flat_row(rows, view);

            host.text_renderer.draw_rect(0.0f, 0.0f, static_cast<float>(dw), static_cast<float>(dh),
                                         0.0f, 0.0f, 0.0f, 0.45f, dw, dh);

            float pad = 12.0f;
            float box_w = std::max(320.0f, static_cast<float>(dw) * 0.78f);
            float box_h = std::max(220.0f, static_cast<float>(dh) * 0.72f);
            float box_x = (static_cast<float>(dw) - box_w) * 0.5f;
            float box_y = (static_cast<float>(dh) - box_h) * 0.5f;

            host.text_renderer.draw_rect(box_x - 2.0f, box_y - 2.0f, box_w + 4.0f, box_h + 4.0f,
                                         0.45f, 0.55f, 0.75f, 0.9f, dw, dh);
            host.text_renderer.draw_rect(box_x, box_y, box_w, box_h,
                                         0.10f, 0.11f, 0.14f, 0.96f, dw, dh);

            int fh = host.text_renderer.get_font_height();
            int asc = host.text_renderer.get_font_ascent();
            float row_h = static_cast<float>(fh + 10);

            host.text_renderer.draw_rect(box_x, box_y, box_w, row_h + 4.0f,
                                         0.16f, 0.18f, 0.23f, 1.0f, dw, dh);
            std::wstring query = sel->get_line_edit() ? sel->get_line_edit()->text().toStdWString() : L"";
            std::wstring header_left = L"> " + query + L"_";
            std::wstring header_right = L"[" + std::to_wstring(rows.empty() ? 0 : (sel_idx + 1)) +
                                        L"/" + std::to_wstring(rows.size()) + L"]";
            float hdr_baseline = box_y + 6.0f + static_cast<float>(asc);
            host.text_renderer.draw_text(header_left, box_x + pad, hdr_baseline,
                                         0.95f, 0.97f, 1.0f, 1.0f, dw, dh);
            float hr_w = host.text_renderer.get_text_width(header_right);
            host.text_renderer.draw_text(header_right, box_x + box_w - pad - hr_w, hdr_baseline,
                                         0.65f, 0.72f, 0.85f, 1.0f, dw, dh);

            float list_top = box_y + row_h + 8.0f;
            float list_h = std::max(0.0f, box_h - (row_h + 12.0f));
            int max_visible = std::max(1, static_cast<int>(list_h / row_h));
            int start_row = 0;
            if (sel_idx >= max_visible) {
                start_row = sel_idx - max_visible + 1;
            }
            int end_row = std::min(static_cast<int>(rows.size()), start_row + max_visible);

            host.selector_layout = { true, box_x, box_y, box_w, box_h, list_top, row_h, start_row, end_row - start_row };

            for (int i = start_row; i < end_row; ++i) {
                float ry = list_top + static_cast<float>(i - start_row) * row_h;
                bool is_sel = (i == sel_idx);
                if (is_sel) {
                    host.text_renderer.draw_rect(box_x + 4.0f, ry, box_w - 8.0f, row_h - 1.0f,
                                                 0.23f, 0.36f, 0.58f, 0.95f, dw, dh);
                }
                float baseline = ry + 4.0f + static_cast<float>(asc);
                float indent = static_cast<float>(rows[i].depth) * 16.0f;
                std::wstring left = rows[i].left_text;
                std::wstring right = rows[i].right_text;
                float right_w = right.empty() ? 0.0f : host.text_renderer.get_text_width(right);
                float avail_left = box_w - 2.0f * pad - indent - (right.empty() ? 0.0f : right_w + 16.0f);
                if (avail_left > 20.0f && host.text_renderer.get_text_width(left) > avail_left) {
                    while (left.size() > 3 && host.text_renderer.get_text_width(left + L"...") > avail_left) {
                        left.pop_back();
                    }
                    left += L"...";
                }
                float cr = is_sel ? 1.0f : 0.86f;
                float cg = is_sel ? 1.0f : 0.88f;
                float cb = is_sel ? 1.0f : 0.92f;
                host.text_renderer.draw_text(left, box_x + pad + indent, baseline, cr, cg, cb, 1.0f, dw, dh);
                if (!right.empty()) {
                    host.text_renderer.draw_text(right, box_x + box_w - pad - right_w, baseline,
                                                 0.72f, 0.80f, 0.92f, 1.0f, dw, dh);
                }
            }
        }
    }

    host.sdl_win.swap_buffers();
}

std::unique_ptr<WindowHost> create_window_host(MainWidget* mw, bool share_gl) {
    auto host = std::make_unique<WindowHost>();
    host->widget = mw;

    int win_w = 1024;
    int win_h = 768;
    if (SINGLE_MAIN_WINDOW_SIZE[0] > 0 && SINGLE_MAIN_WINDOW_SIZE[1] > 0) {
        win_w = SINGLE_MAIN_WINDOW_SIZE[0];
        win_h = SINGLE_MAIN_WINDOW_SIZE[1];
    } else if (MAIN_WINDOW_SIZE[0] > 0 && MAIN_WINDOW_SIZE[1] > 0) {
        win_w = MAIN_WINDOW_SIZE[0];
        win_h = MAIN_WINDOW_SIZE[1];
    }

    if (!host->sdl_win.init("Sioyek", win_w, win_h, share_gl)) {
        return nullptr;
    }

    host->sdl_win.make_current();
    PdfViewOpenGLWidget* gl_widget = mw->get_opengl_widget();
    if (gl_widget) {
        gl_widget->init_gl();
        gl_widget->resize_gl(host->sdl_win.get_drawable_width(), host->sdl_win.get_drawable_height());
    }

    int bar_font_size = (STATUS_BAR_FONT_SIZE > 0) ? STATUS_BAR_FONT_SIZE
                        : ((FONT_SIZE > 0) ? FONT_SIZE : 16);
    host->text_ready = host->text_renderer.init("", bar_font_size);
    host->painter_backend = std::make_unique<TextRendererPainterBackend>(&host->text_renderer);
    host->status_bar.set_colors(STATUS_BAR_COLOR[0], STATUS_BAR_COLOR[1], STATUS_BAR_COLOR[2], 0.95f,
                                STATUS_BAR_TEXT_COLOR[0], STATUS_BAR_TEXT_COLOR[1], STATUS_BAR_TEXT_COLOR[2], 1.0f);

    mw->resize(win_w, win_h);
    QResizeEvent initial_resize_ev(win_w, win_h);
    mw->resizeEvent(&initial_resize_ev);
    mw->validate_render();
    render_window_host(*host);
    return host;
}
} // namespace

int OpenWithApplication::exec() {
    if (windows.empty() || windows[0] == nullptr) {
        std::cerr << "OpenWithApplication: No windows available to run.\n";
        return 0;
    }

    QMetaObject::set_main_thread();

    std::vector<std::unique_ptr<WindowHost>> hosts;
    auto primary = create_window_host(windows[0], false);
    if (!primary) {
        std::cerr << "OpenWithApplication: Failed to initialize primary SDL window.\n";
        return 1;
    }
    hosts.push_back(std::move(primary));

    // Enable OS keyboard layout + UTF-8 text input (supports non-US layouts, accents, ñ, symbols)
    SDL_StartTextInput();

    auto find_host_by_id = [&](Uint32 id) -> WindowHost* {
        for (auto& h : hosts) {
            if (h && h->sdl_win.get_window_id() == id) return h.get();
        }
        return hosts.empty() ? nullptr : hosts[0].get();
    };

    auto sync_new_windows = [&]() {
        for (MainWidget* mw : windows) {
            if (!mw) continue;
            bool exists = false;
            for (auto& h : hosts) {
                if (h && h->widget == mw) { exists = true; break; }
            }
            if (!exists && !hosts.empty()) {
                hosts[0]->sdl_win.make_current();
                if (auto nh = create_window_host(mw, true)) {
                    hosts.push_back(std::move(nh));
                }
            }
        }
    };

    bool running = true;
    SDL_Event event;

    while (running && !hosts.empty()) {
        sync_new_windows();

        // Check if any window requested global quit
        for (auto& h : hosts) {
            if (h && h->widget && h->widget->should_quit && *(h->widget->should_quit)) {
                running = false;
                break;
            }
        }
        if (!running) break;

        if (SDL_WaitEventTimeout(&event, 16)) {
            do {
                switch (event.type) {
                case SDL_QUIT:
                    running = false;
                    break;

                case SDL_WINDOWEVENT: {
                    WindowHost* host = find_host_by_id(event.window.windowID);
                    if (!host || !host->widget) break;
                    MainWidget* mw = host->widget;
                    PdfViewOpenGLWidget* gl_widget = mw->get_opengl_widget();

                    if (event.window.event == SDL_WINDOWEVENT_RESIZED ||
                        event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                        host->sdl_win.make_current();
                        host->sdl_win.update_size();
                        int new_w = host->sdl_win.get_width();
                        int new_h = host->sdl_win.get_height();
                        mw->resize(new_w, new_h);
                        QResizeEvent rev(new_w, new_h);
                        mw->resizeEvent(&rev);
                        if (gl_widget) {
                            gl_widget->resize(new_w, new_h);
                            gl_widget->resize_gl(host->sdl_win.get_drawable_width(), host->sdl_win.get_drawable_height());
                        }
                        mw->validate_render();
                    } else if (event.window.event == SDL_WINDOWEVENT_EXPOSED) {
                        mw->invalidate_render();
                    } else if (event.window.event == SDL_WINDOWEVENT_FOCUS_GAINED) {
                        mw->focused = true;
                    } else if (event.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                        mw->focused = false;
                    } else if (event.window.event == SDL_WINDOWEVENT_CLOSE) {
                        if (hosts.size() <= 1) {
                            running = false;
                        } else {
                            QCloseEvent ce;
                            mw->closeEvent(&ce);
                            host->sdl_win.destroy();
                            windows.erase(std::remove(windows.begin(), windows.end(), mw), windows.end());
                            hosts.erase(std::remove_if(hosts.begin(), hosts.end(),
                                [&](const std::unique_ptr<WindowHost>& h) { return h.get() == host; }),
                                hosts.end());
                        }
                    }
                    break;
                }

                case SDL_TEXTINPUT: {
                    WindowHost* host = find_host_by_id(event.text.windowID);
                    if (!host || !host->widget) break;
                    MainWidget* mw = host->widget;
                    QString qtxt = QString::fromUtf8(event.text.text);
                    if (qtxt.isEmpty()) break;

                    if (BaseSelectorWidget* sel = active_selector(mw)) {
                        if (QLineEdit* le = sel->get_line_edit()) {
                            sel->apply_filter_text(le->text() + qtxt);
                            mw->invalidate_render();
                        }
                        break;
                    }
                    if (mw->text_command_line_edit_container &&
                        mw->text_command_line_edit_container->isVisible()) {
                        QString s = mw->text_command_line_edit->text() + qtxt;
                        mw->text_command_line_edit->setText(s);
                        mw->handle_command_text_change(s);
                        mw->invalidate_render();
                        break;
                    }
                    // Normal mode: forward OS-layout UTF-8 character to MainWidget::keyPressEvent
                    SDL_Keymod mod = SDL_GetModState();
                    bool ctrl = (mod & KMOD_CTRL) != 0;
                    bool alt  = (mod & KMOD_ALT)  != 0;
                    bool gui  = (mod & KMOD_GUI)  != 0;
                    if (!ctrl && !alt && !gui) {
                        std::wstring ws = qtxt.toStdWString();
                        for (wchar_t wc : ws) {
                            bool shift = (mod & KMOD_SHIFT) != 0 || (wc >= L'A' && wc <= L'Z');
                            QKeyEvent ke(static_cast<int>(wc), std::wstring(1, wc), shift, false, false, false);
                            mw->keyPressEvent(&ke);
                        }
                    }
                    break;
                }

                case SDL_KEYDOWN: {
                    WindowHost* host = find_host_by_id(event.key.windowID);
                    if (!host || !host->widget) break;
                    MainWidget* mw = host->widget;
                    SDL_Keycode sym = event.key.keysym.sym;
                    Uint16 mod = event.key.keysym.mod;
                    bool shift = (mod & KMOD_SHIFT) != 0;
                    bool ctrl  = (mod & KMOD_CTRL)  != 0;
                    bool alt   = (mod & KMOD_ALT)   != 0;
                    bool gui   = (mod & KMOD_GUI)   != 0;

                    // 1. Active modal selector navigation / control keys
                    if (BaseSelectorWidget* sel = active_selector(mw)) {
                        QAbstractItemView* view = sel->get_view();
                        QAbstractItemModel* model = view ? view->model() : nullptr;
                        if (sym == SDLK_ESCAPE) {
                            mw->handle_escape();
                            mw->invalidate_render();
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
                            mw->invalidate_render();
                        } else if (sym == SDLK_DOWN || (sym == SDLK_TAB && !shift) || (ctrl && (sym == SDLK_n || sym == SDLK_j))) {
                            move_flat_selection(mw, sel, 1);
                        } else if (sym == SDLK_UP || (sym == SDLK_TAB && shift) || (ctrl && (sym == SDLK_p || sym == SDLK_k))) {
                            move_flat_selection(mw, sel, -1);
                        } else if (sym == SDLK_PAGEDOWN) {
                            move_flat_selection(mw, sel, 10);
                        } else if (sym == SDLK_PAGEUP) {
                            move_flat_selection(mw, sel, -10);
                        } else if (sym == SDLK_HOME) {
                            move_flat_selection(mw, sel, -100000);
                        } else if (sym == SDLK_END) {
                            move_flat_selection(mw, sel, 100000);
                        } else if (sym == SDLK_BACKSPACE) {
                            if (QLineEdit* le = sel->get_line_edit()) {
                                QString s = le->text();
                                s.chop(1);
                                sel->apply_filter_text(s);
                                mw->invalidate_render();
                            }
                        } else if (sym == SDLK_DELETE) {
                            sel->handle_delete();
                            mw->invalidate_render();
                        }
                        break;
                    }

                    // 2. Top command-line edit control keys (printable text arrives via SDL_TEXTINPUT)
                    if (mw->text_command_line_edit_container &&
                        mw->text_command_line_edit_container->isVisible()) {
                        if (sym == SDLK_ESCAPE) {
                            mw->handle_escape();
                            mw->invalidate_render();
                        } else if (sym == SDLK_RETURN || sym == SDLK_KP_ENTER) {
                            mw->text_command_line_edit_container->hide();
                            mw->setFocus();
                            mw->handle_pending_text_command(mw->text_command_line_edit->text().toStdWString());
                            mw->invalidate_render();
                        } else if (sym == SDLK_BACKSPACE) {
                            QString s = mw->text_command_line_edit->text();
                            s.chop(1);
                            mw->text_command_line_edit->setText(s);
                            mw->handle_command_text_change(s);
                            mw->invalidate_render();
                        }
                        break;
                    }

                    // 3. Normal mode: handle non-printable/special keys and Ctrl/Alt/Gui chords here;
                    //    plain printable keys arrive layout-correctly via SDL_TEXTINPUT.
                    bool is_plain_printable = (!ctrl && !alt && !gui && sym >= 32 && sym < 127 && sym != SDLK_SPACE);
                    if (!is_plain_printable) {
                        std::wstring txt;
                        int key_code = sym;
                        if (sym == SDLK_SPACE && !ctrl && !alt && !gui) {
                            txt = L" ";
                        } else if (sym >= 'a' && sym <= 'z' && shift) {
                            key_code = sym - 'a' + 'A';
                        }
                        QKeyEvent ke(key_code, txt, shift, ctrl, alt, gui);
                        mw->keyPressEvent(&ke);
                    }
                    break;
                }

                case SDL_KEYUP: {
                    WindowHost* host = find_host_by_id(event.key.windowID);
                    if (!host || !host->widget) break;
                    SDL_Keycode sym = event.key.keysym.sym;
                    Uint16 mod = event.key.keysym.mod;
                    QKeyEvent ke(sym, L"", (mod & KMOD_SHIFT) != 0, (mod & KMOD_CTRL) != 0,
                                 (mod & KMOD_ALT) != 0, (mod & KMOD_GUI) != 0);
                    host->widget->keyReleaseEvent(&ke);
                    break;
                }

                case SDL_MOUSEBUTTONDOWN: {
                    WindowHost* host = find_host_by_id(event.button.windowID);
                    if (!host || !host->widget) break;
                    MainWidget* mw = host->widget;

                    // Click inside or outside active modal selector
                    if (BaseSelectorWidget* sel = active_selector(mw)) {
                        if (host->selector_layout.active && event.button.button == SDL_BUTTON_LEFT) {
                            float dpi = host->sdl_win.get_dpi_scale();
                            float mx = event.button.x * dpi;
                            float my = event.button.y * dpi;
                            const auto& sl = host->selector_layout;
                            bool in_box = (mx >= sl.box_x && mx <= sl.box_x + sl.box_w &&
                                           my >= sl.box_y && my <= sl.box_y + sl.box_h);
                            if (!in_box) {
                                mw->handle_escape();
                                mw->invalidate_render();
                            } else if (my >= sl.list_top && sl.row_h > 0.0f) {
                                int clicked_row = sl.start_row + static_cast<int>((my - sl.list_top) / sl.row_h);
                                QAbstractItemView* view = sel->get_view();
                                QAbstractItemModel* model = view ? view->model() : nullptr;
                                if (view && model) {
                                    std::vector<FlatSelectorRow> rows;
                                    flatten_model_rows(model, QModelIndex(), 0, rows);
                                    if (clicked_row >= 0 && clicked_row < static_cast<int>(rows.size())) {
                                        view->setCurrentIndex(rows[clicked_row].index);
                                        sel->simulate_select();
                                        mw->invalidate_render();
                                    }
                                }
                            }
                        }
                        break;
                    }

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
                        mw->mouseDoubleClickEvent(&me);
                    } else {
                        mw->mousePressEvent(&me);
                    }
                    break;
                }

                case SDL_MOUSEBUTTONUP: {
                    WindowHost* host = find_host_by_id(event.button.windowID);
                    if (!host || !host->widget) break;
                    if (active_selector(host->widget)) break;

                    int btn = Qt::NoButton;
                    if (event.button.button == SDL_BUTTON_LEFT)   btn = Qt::LeftButton;
                    if (event.button.button == SDL_BUTTON_RIGHT)  btn = Qt::RightButton;
                    if (event.button.button == SDL_BUTTON_MIDDLE) btn = Qt::MiddleButton;
                    if (event.button.button == SDL_BUTTON_X1)     btn = Qt::XButton1;
                    if (event.button.button == SDL_BUTTON_X2)     btn = Qt::XButton2;

                    QMouseEvent me(event.button.x, event.button.y, btn,
                                   static_cast<int>(QGuiApplication::mouseButtons()),
                                   QGuiApplication::keyboardModifiers());
                    host->widget->mouseReleaseEvent(&me);
                    break;
                }

                case SDL_MOUSEMOTION: {
                    WindowHost* host = find_host_by_id(event.motion.windowID);
                    if (!host || !host->widget) break;
                    if (active_selector(host->widget)) break;

                    QMouseEvent me(event.motion.x, event.motion.y, Qt::NoButton,
                                   static_cast<int>(QGuiApplication::mouseButtons()),
                                   QGuiApplication::keyboardModifiers());
                    host->widget->mouseMoveEvent(&me);
                    break;
                }

                case SDL_MOUSEWHEEL: {
                    WindowHost* host = find_host_by_id(event.wheel.windowID);
                    if (!host || !host->widget) break;
                    MainWidget* mw = host->widget;
                    int dx = event.wheel.x * 120;
                    int dy = event.wheel.y * 120;
                    if (event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) {
                        dx = -dx;
                        dy = -dy;
                    }
                    if (BaseSelectorWidget* sel = active_selector(mw)) {
                        if (dy != 0) move_flat_selection(mw, sel, dy > 0 ? -1 : 1);
                        break;
                    }
                    int mx = 0, my = 0;
                    SDL_GetMouseState(&mx, &my);
                    QWheelEvent we(dx, dy, mx, my, QGuiApplication::keyboardModifiers());
                    mw->wheelEvent(&we);
                    break;
                }

                case SDL_DROPFILE: {
                    WindowHost* host = find_host_by_id(event.drop.windowID);
                    char* dropped_file = event.drop.file;
                    if (dropped_file) {
                        QString qpath = QString::fromStdString(dropped_file);
                        if (file_ready) {
                            file_ready(qpath);
                        } else if (host && host->widget) {
                            host->widget->open_document(qpath.toStdWString());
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

        QMetaObject::process_pending_invocations();
        if (run_guard) {
            run_guard->poll_events();
        }
        QFileSystemWatcher::poll_all();
        QNetworkAccessManager::poll_all();
        QTimer::process_all_timers();

        sync_new_windows();

        for (auto& h : hosts) {
            if (!h || !h->widget) continue;
            MainWidget* mw = h->widget;
            PdfViewOpenGLWidget* gl_widget = mw->get_opengl_widget();

            std::string cur_title = mw->windowTitle().toStdString();
            if (!cur_title.empty() && cur_title != h->last_window_title) {
                h->sdl_win.set_title(cur_title);
                h->last_window_title = cur_title;
            }

            if (mw->async_render_invalidated.exchange(false, std::memory_order_acquire)) {
                mw->invalidate_render();
            }

            if (mw->is_render_invalidated ||
                mw->needs_repaint ||
                (gl_widget && gl_widget->needs_repaint)) {
                if (mw->is_render_invalidated) {
                    mw->validate_render();
                }
                mw->needs_repaint = false;
                if (gl_widget) {
                    gl_widget->needs_repaint = false;
                }
                render_window_host(*h);
            }
        }

        QObject::process_deferred_deletes();
        QTimer::process_deferred_deletes();
    }

    SDL_StopTextInput();

    for (auto& h : hosts) {
        if (h && h->widget) {
            QCloseEvent close_ev;
            h->widget->closeEvent(&close_ev);
        }
    }

    QPainter::set_active_backend(nullptr, 0, 0, 1.0f);
    QObject::process_deferred_deletes();
    QTimer::process_deferred_deletes();

    for (auto& h : hosts) {
        if (h) h->sdl_win.destroy();
    }
    hosts.clear();
    SDL_Quit();
    return 0;
}
