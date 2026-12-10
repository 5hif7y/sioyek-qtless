#pragma once

#include <string>
#include "text_renderer.h"

class StatusBar {
public:
    StatusBar();
    ~StatusBar();

    void set_left_text(const std::wstring& text);
    void set_right_text(const std::wstring& text);
    void set_visible(bool visible);
    bool is_visible() const { return visible; }

    int get_height(TextRenderer* tr) const;

    void set_colors(float bg_r, float bg_g, float bg_b, float bg_a,
                    float fg_r, float fg_g, float fg_b, float fg_a);

    void render(TextRenderer* tr, int window_width, int window_height);

private:
    std::wstring left_text = L"";
    std::wstring right_text = L"";
    bool visible = true;
    int vertical_padding = 4;
    int horizontal_padding = 8;

    float bg_color[4] = { 0.1f, 0.1f, 0.1f, 0.95f }; // Dark gray/black
    float fg_color[4] = { 0.9f, 0.9f, 0.9f, 1.0f };  // Light gray/white
};
