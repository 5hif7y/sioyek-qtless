#include "status_bar.h"

StatusBar::StatusBar() {
}

StatusBar::~StatusBar() {
}

void StatusBar::set_left_text(const std::wstring& text) {
    left_text = text;
}

void StatusBar::set_right_text(const std::wstring& text) {
    right_text = text;
}

void StatusBar::set_visible(bool v) {
    visible = v;
}

int StatusBar::get_height(TextRenderer* tr) const {
    if (!visible || !tr) return 0;
    return tr->get_font_height() + 2 * vertical_padding;
}

void StatusBar::set_colors(float bg_r, float bg_g, float bg_b, float bg_a,
                           float fg_r, float fg_g, float fg_b, float fg_a) {
    bg_color[0] = bg_r;
    bg_color[1] = bg_g;
    bg_color[2] = bg_b;
    bg_color[3] = bg_a;

    fg_color[0] = fg_r;
    fg_color[1] = fg_g;
    fg_color[2] = fg_b;
    fg_color[3] = fg_a;
}

void StatusBar::render(TextRenderer* tr, int window_width, int window_height) {
    if (!visible || !tr || window_width <= 0 || window_height <= 0) return;

    int bar_h = get_height(tr);
    float bar_y = static_cast<float>(window_height - bar_h);

    // 1. Dibujar fondo de la barra
    tr->draw_rect(0.0f, bar_y,
                  static_cast<float>(window_width), static_cast<float>(bar_h),
                  bg_color[0], bg_color[1], bg_color[2], bg_color[3],
                  window_width, window_height);

    // Línea base del texto (baseline)
    float baseline_y = bar_y + vertical_padding + tr->get_font_ascent();

    // 2. Dibujar texto izquierdo
    if (!left_text.empty()) {
        tr->draw_text(left_text,
                      static_cast<float>(horizontal_padding), baseline_y,
                      fg_color[0], fg_color[1], fg_color[2], fg_color[3],
                      window_width, window_height);
    }

    // 3. Dibujar texto derecho alineado a la derecha
    if (!right_text.empty()) {
        float right_width = tr->get_text_width(right_text);
        float right_x = static_cast<float>(window_width) - right_width - static_cast<float>(horizontal_padding);
        if (right_x > 0.0f) {
            tr->draw_text(right_text,
                          right_x, baseline_y,
                          fg_color[0], fg_color[1], fg_color[2], fg_color[3],
                          window_width, window_height);
        }
    }
}
