#include "text_renderer.h"
#include "utf8.h"
#include <filesystem>
#include <iostream>
#include <vector>
#include <cmath>

static const char* vertex_shader_source = R"(
#version 330 core
layout (location = 0) in vec4 vertex; // <vec2 pos, vec2 texCoords>
out vec2 TexCoords;
uniform mat4 projection;
void main() {
    gl_Position = projection * vec4(vertex.xy, 0.0, 1.0);
    TexCoords = vertex.zw;
}
)";

static const char* text_fragment_shader_source = R"(
#version 330 core
in vec2 TexCoords;
out vec4 color;
uniform sampler2D textTexture;
uniform vec4 textColor;
void main() {
    float sampled = texture(textTexture, TexCoords).r;
    color = vec4(textColor.rgb, textColor.a * sampled);
}
)";

static const char* rect_fragment_shader_source = R"(
#version 330 core
out vec4 color;
uniform vec4 rectColor;
void main() {
    color = rectColor;
}
)";

static GLuint compile_shader(GLenum type, const char* source) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint success;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        char info_log[512];
        glGetShaderInfoLog(shader, 512, nullptr, info_log);
        std::cerr << "TextRenderer Shader compilation error: " << info_log << "\n";
    }
    return shader;
}

TextRenderer::TextRenderer() {
}

TextRenderer::~TextRenderer() {
    if (atlas_texture) {
        glDeleteTextures(1, &atlas_texture);
    }
    if (vao) {
        glDeleteVertexArrays(1, &vao);
    }
    if (vbo) {
        glDeleteBuffers(1, &vbo);
    }
    if (text_program) {
        glDeleteProgram(text_program);
    }
    if (rect_program) {
        glDeleteProgram(rect_program);
    }
    if (ft_face) {
        FT_Done_Face(ft_face);
    }
    if (ft_library) {
        FT_Done_FreeType(ft_library);
    }
}

void TextRenderer::setup_shaders() {
    GLuint vs = compile_shader(GL_VERTEX_SHADER, vertex_shader_source);
    GLuint text_fs = compile_shader(GL_FRAGMENT_SHADER, text_fragment_shader_source);
    GLuint rect_fs = compile_shader(GL_FRAGMENT_SHADER, rect_fragment_shader_source);

    text_program = glCreateProgram();
    glAttachShader(text_program, vs);
    glAttachShader(text_program, text_fs);
    glLinkProgram(text_program);

    rect_program = glCreateProgram();
    glAttachShader(rect_program, vs);
    glAttachShader(rect_program, rect_fs);
    glLinkProgram(rect_program);

    glDeleteShader(vs);
    glDeleteShader(text_fs);
    glDeleteShader(rect_fs);

    // Setup VAO & dynamic VBO
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 6 * 4, nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(float), 0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    // Setup Texture Atlas
    glGenTextures(1, &atlas_texture);
    glBindTexture(GL_TEXTURE_2D, atlas_texture);
    std::vector<unsigned char> empty_atlas(atlas_width * atlas_height, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, atlas_width, atlas_height, 0, GL_RED, GL_UNSIGNED_BYTE, empty_atlas.data());
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);
}

bool TextRenderer::init(const std::string& font_path, int font_size) {
    if (FT_Init_FreeType(&ft_library)) {
        std::cerr << "TextRenderer: Failed to initialize FreeType\n";
        return false;
    }

    std::vector<std::string> candidate_paths = {
        font_path,
        "pdf_viewer/fonts/monaco.ttf",
        "/usr/share/fonts/Adwaita/AdwaitaMono-Regular.ttf",
        "/usr/share/fonts/Adwaita/AdwaitaSans-Regular.ttf",
        "/usr/share/fonts/TTF/DejaVuSansMono.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf",
        "/usr/share/fonts/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc"
    };

    bool face_loaded = false;
    for (const auto& path : candidate_paths) {
        if (path.empty()) continue;
        if (FT_New_Face(ft_library, path.c_str(), 0, &ft_face) == 0) {
            face_loaded = true;
            break;
        }
    }

    if (!face_loaded) {
        std::error_code ec;
        if (std::filesystem::exists("/usr/share/fonts", ec)) {
            for (const auto& entry : std::filesystem::recursive_directory_iterator(
                     "/usr/share/fonts", std::filesystem::directory_options::skip_permission_denied, ec)) {
                if (ec) break;
                if (!entry.is_regular_file(ec)) continue;
                auto ext = entry.path().extension().string();
                if (ext == ".ttf" || ext == ".otf" || ext == ".ttc") {
                    if (FT_New_Face(ft_library, entry.path().c_str(), 0, &ft_face) == 0) {
                        face_loaded = true;
                        break;
                    }
                }
            }
        }
    }

    if (!face_loaded) {
        std::cerr << "TextRenderer: Failed to load any font face\n";
        return false;
    }

    setup_shaders();
    set_font_size(font_size);
    return true;
}

void TextRenderer::set_font_size(int font_size) {
    current_font_size = font_size;
    FT_Set_Pixel_Sizes(ft_face, 0, font_size);

    font_ascent = static_cast<int>(ft_face->size->metrics.ascender >> 6);
    font_descent = static_cast<int>(-(ft_face->size->metrics.descender >> 6));
    font_height = font_ascent + font_descent;

    glyph_cache.clear();
    atlas_offset_x = 1;
    atlas_offset_y = 1;
    atlas_row_height = 0;

    // Clear texture atlas
    glBindTexture(GL_TEXTURE_2D, atlas_texture);
    std::vector<unsigned char> empty_atlas(atlas_width * atlas_height, 0);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, atlas_width, atlas_height, GL_RED, GL_UNSIGNED_BYTE, empty_atlas.data());
    glBindTexture(GL_TEXTURE_2D, 0);
}

const GlyphInfo* TextRenderer::get_glyph(uint32_t char_code) {
    auto it = glyph_cache.find(char_code);
    if (it != glyph_cache.end()) {
        return &it->second;
    }

    if (FT_Load_Char(ft_face, char_code, FT_LOAD_RENDER)) {
        return nullptr;
    }

    FT_GlyphSlot slot = ft_face->glyph;
    int gw = slot->bitmap.width;
    int gh = slot->bitmap.rows;

    // Check if we need to advance to the next line in the atlas
    if (atlas_offset_x + gw + 1 >= atlas_width) {
        atlas_offset_x = 1;
        atlas_offset_y += atlas_row_height + 1;
        atlas_row_height = 0;
    }

    if (atlas_offset_y + gh + 1 >= atlas_height) {
        std::cerr << "TextRenderer: Atlas texture full!\n";
        return nullptr;
    }

    // Upload glyph bitmap to atlas without disturbing caller's texture binding or unpack alignment
    if (gw > 0 && gh > 0) {
        GLint prev_tex = 0;
        GLint prev_align = 4;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &prev_tex);
        glGetIntegerv(GL_UNPACK_ALIGNMENT, &prev_align);
        glBindTexture(GL_TEXTURE_2D, atlas_texture);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexSubImage2D(GL_TEXTURE_2D, 0, atlas_offset_x, atlas_offset_y,
                       gw, gh, GL_RED, GL_UNSIGNED_BYTE, slot->bitmap.buffer);
        glPixelStorei(GL_UNPACK_ALIGNMENT, prev_align);
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(prev_tex));
    }

    GlyphInfo info;
    info.texture_id = atlas_texture;
    info.uv_x0 = static_cast<float>(atlas_offset_x) / atlas_width;
    info.uv_y0 = static_cast<float>(atlas_offset_y) / atlas_height;
    info.uv_x1 = static_cast<float>(atlas_offset_x + gw) / atlas_width;
    info.uv_y1 = static_cast<float>(atlas_offset_y + gh) / atlas_height;
    info.width = gw;
    info.height = gh;
    info.bearing_x = slot->bitmap_left;
    info.bearing_y = slot->bitmap_top;
    info.advance = static_cast<int>(slot->advance.x >> 6);

    atlas_offset_x += gw + 1;
    if (gh > atlas_row_height) {
        atlas_row_height = gh;
    }

    auto inserted = glyph_cache.emplace(char_code, info);
    return &inserted.first->second;
}

float TextRenderer::get_text_width(const std::wstring& text) {
    float width = 0.0f;
    for (wchar_t c : text) {
        const GlyphInfo* g = get_glyph(static_cast<uint32_t>(c));
        if (g) {
            width += g->advance;
        }
    }
    return width;
}

float TextRenderer::get_text_width_utf8(const std::string& text) {
    return get_text_width(utf8_decode(text));
}

static void make_ortho_matrix(float* m, float w, float h) {
    // Orthographic projection mapping [0, w] -> [-1, 1] and [0, h] -> [1, -1]
    m[0]  = 2.0f / w;  m[1]  = 0.0f;       m[2]  = 0.0f;  m[3]  = 0.0f;
    m[4]  = 0.0f;      m[5]  = -2.0f / h;  m[6]  = 0.0f;  m[7]  = 0.0f;
    m[8]  = 0.0f;      m[9]  = 0.0f;       m[10] = -1.0f; m[11] = 0.0f;
    m[12] = -1.0f;     m[13] = 1.0f;       m[14] = 0.0f;  m[15] = 1.0f;
}

void TextRenderer::draw_text(const std::wstring& text, float x, float y,
                             float r, float g, float b, float a,
                             int viewport_width, int viewport_height) {
    if (text.empty() || viewport_width <= 0 || viewport_height <= 0) return;

    GLboolean was_blend = glIsEnabled(GL_BLEND);
    GLboolean was_depth = glIsEnabled(GL_DEPTH_TEST);
    GLboolean was_cull = glIsEnabled(GL_CULL_FACE);
    GLint prev_prog = 0;
    GLint prev_vao = 0;
    GLint prev_tex = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &prev_prog);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &prev_vao);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prev_tex);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);

    glUseProgram(text_program);

    float ortho[16];
    make_ortho_matrix(ortho, static_cast<float>(viewport_width), static_cast<float>(viewport_height));
    GLint proj_loc = glGetUniformLocation(text_program, "projection");
    glUniformMatrix4fv(proj_loc, 1, GL_FALSE, ortho);

    GLint color_loc = glGetUniformLocation(text_program, "textColor");
    glUniform4f(color_loc, r, g, b, a);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, atlas_texture);
    GLint tex_loc = glGetUniformLocation(text_program, "textTexture");
    glUniform1i(tex_loc, 0);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);

    float cur_x = x;
    for (wchar_t c : text) {
        const GlyphInfo* g = get_glyph(static_cast<uint32_t>(c));
        if (!g) continue;

        float xpos = cur_x + g->bearing_x;
        float ypos = y - g->bearing_y; // Baseline y
        float w = static_cast<float>(g->width);
        float h = static_cast<float>(g->height);

        if (w > 0 && h > 0) {
            float vertices[6][4] = {
                { xpos,     ypos + h, g->uv_x0, g->uv_y1 },
                { xpos,     ypos,     g->uv_x0, g->uv_y0 },
                { xpos + w, ypos,     g->uv_x1, g->uv_y0 },

                { xpos,     ypos + h, g->uv_x0, g->uv_y1 },
                { xpos + w, ypos,     g->uv_x1, g->uv_y0 },
                { xpos + w, ypos + h, g->uv_x1, g->uv_y1 }
            };

            glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(vertices), vertices);
            glDrawArrays(GL_TRIANGLES, 0, 6);
        }

        cur_x += g->advance;
    }

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(static_cast<GLuint>(prev_vao));
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(prev_tex));
    glUseProgram(static_cast<GLuint>(prev_prog));
    if (!was_blend) glDisable(GL_BLEND);
    if (was_depth) glEnable(GL_DEPTH_TEST);
    if (was_cull) glEnable(GL_CULL_FACE);
}

void TextRenderer::draw_text_utf8(const std::string& text, float x, float y,
                                  float r, float g, float b, float a,
                                  int viewport_width, int viewport_height) {
    draw_text(utf8_decode(text), x, y, r, g, b, a, viewport_width, viewport_height);
}

void TextRenderer::draw_rect(float x, float y, float w, float h,
                             float r, float g, float b, float a,
                             int viewport_width, int viewport_height) {
    if (viewport_width <= 0 || viewport_height <= 0) return;

    GLboolean was_blend = glIsEnabled(GL_BLEND);
    GLboolean was_depth = glIsEnabled(GL_DEPTH_TEST);
    GLboolean was_cull = glIsEnabled(GL_CULL_FACE);
    GLint prev_prog = 0;
    GLint prev_vao = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &prev_prog);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &prev_vao);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);

    glUseProgram(rect_program);

    float ortho[16];
    make_ortho_matrix(ortho, static_cast<float>(viewport_width), static_cast<float>(viewport_height));
    GLint proj_loc = glGetUniformLocation(rect_program, "projection");
    glUniformMatrix4fv(proj_loc, 1, GL_FALSE, ortho);

    GLint color_loc = glGetUniformLocation(rect_program, "rectColor");
    glUniform4f(color_loc, r, g, b, a);

    float vertices[6][4] = {
        { x,     y + h, 0.0f, 0.0f },
        { x,     y,     0.0f, 0.0f },
        { x + w, y,     0.0f, 0.0f },

        { x,     y + h, 0.0f, 0.0f },
        { x + w, y,     0.0f, 0.0f },
        { x + w, y + h, 0.0f, 0.0f }
    };

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(vertices), vertices);
    glDrawArrays(GL_TRIANGLES, 0, 6);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(static_cast<GLuint>(prev_vao));
    glUseProgram(static_cast<GLuint>(prev_prog));
    if (!was_blend) glDisable(GL_BLEND);
    if (was_depth) glEnable(GL_DEPTH_TEST);
    if (was_cull) glEnable(GL_CULL_FACE);
}
