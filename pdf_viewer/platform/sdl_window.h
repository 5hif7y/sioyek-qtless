#pragma once

#include <string>
#include <SDL2/SDL.h>
#include <epoxy/gl.h>

class SdlWindow {
public:
    SdlWindow();
    ~SdlWindow();

    bool init(const std::string& title, int width = 1024, int height = 768, bool share_context = false);
    void destroy();

    SDL_Window* get_sdl_window() const { return window; }
    SDL_GLContext get_gl_context() const { return gl_context; }
    Uint32 get_window_id() const { return window ? SDL_GetWindowID(window) : 0; }

    int get_width() const { return width; }
    int get_height() const { return height; }
    int get_drawable_width() const { return drawable_width; }
    int get_drawable_height() const { return drawable_height; }
    float get_dpi_scale() const { return dpi_scale; }

    void update_size();
    void swap_buffers();
    void make_current();

    void set_title(const std::string& title);
    void toggle_fullscreen();
    bool is_fullscreen() const { return fullscreen; }

    void set_clipboard_text(const std::string& text);
    std::string get_clipboard_text();

private:
    SDL_Window* window = nullptr;
    SDL_GLContext gl_context = nullptr;
    int width = 1024;
    int height = 768;
    int drawable_width = 1024;
    int drawable_height = 768;
    float dpi_scale = 1.0f;
    bool fullscreen = false;
};
