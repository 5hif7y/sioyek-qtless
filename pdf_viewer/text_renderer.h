#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include <epoxy/gl.h>
#include <ft2build.h>
#include FT_FREETYPE_H

struct GlyphInfo {
    GLuint texture_id = 0; // Or UV coordinates in atlas
    float uv_x0 = 0.0f;
    float uv_y0 = 0.0f;
    float uv_x1 = 0.0f;
    float uv_y1 = 0.0f;
    int width = 0;
    int height = 0;
    int bearing_x = 0;
    int bearing_y = 0;
    int advance = 0; // in pixels
};

class TextRenderer {
public:
    TextRenderer();
    ~TextRenderer();

    bool init(const std::string& font_path, int font_size = 14);
    void set_font_size(int font_size);

    float get_text_width(const std::wstring& text);
    float get_text_width_utf8(const std::string& text);
    int get_font_height() const { return font_height; }
    int get_font_ascent() const { return font_ascent; }
    int get_font_descent() const { return font_descent; }

    void draw_text(const std::wstring& text, float x, float y,
                   float r, float g, float b, float a,
                   int viewport_width, int viewport_height);

    void draw_text_utf8(const std::string& text, float x, float y,
                        float r, float g, float b, float a,
                        int viewport_width, int viewport_height);

    void draw_rect(float x, float y, float w, float h,
                   float r, float g, float b, float a,
                   int viewport_width, int viewport_height);

    void draw_rgba(const uint8_t* rgba, int img_w, int img_h,
                   float x, float y, float w, float h, float alpha,
                   int viewport_width, int viewport_height);

private:
    FT_Library ft_library = nullptr;
    FT_Face ft_face = nullptr;
    std::vector<FT_Face> fallback_faces;
    std::vector<std::string> fallback_paths;
    int current_font_size = 14;
    int font_height = 16;
    int font_ascent = 12;
    int font_descent = 4;

    // OpenGL objects
    GLuint text_program = 0;
    GLuint rect_program = 0;
    GLuint rgba_program = 0;
    GLuint vao = 0;
    GLuint vbo = 0;

    // Atlas
    GLuint atlas_texture = 0;
    int atlas_width = 1024;
    int atlas_height = 1024;
    int atlas_offset_x = 1;
    int atlas_offset_y = 1;
    int atlas_row_height = 0;

    std::unordered_map<uint32_t, GlyphInfo> glyph_cache;

    FT_Face resolve_face_for_char(uint32_t char_code);
    void reset_atlas();
    const GlyphInfo* get_glyph(uint32_t char_code);
    void setup_shaders();
};
