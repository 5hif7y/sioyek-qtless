#include "sdl_window.h"
#include <iostream>

SdlWindow::SdlWindow() {
}

SdlWindow::~SdlWindow() {
    destroy();
}

bool SdlWindow::init(const std::string& title, int w, int h, bool share_context) {
    width = w;
    height = h;

    if ((SDL_WasInit(SDL_INIT_VIDEO) == 0) && SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        std::cerr << "SdlWindow: Failed to initialize SDL: " << SDL_GetError() << "\n";
        return false;
    }

    // Configure OpenGL 3.3 Core Profile
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 4);
    SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT, share_context ? 1 : 0);

    Uint32 window_flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | SDL_WINDOW_SHOWN;
    window = SDL_CreateWindow(
        title.c_str(),
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        width, height,
        window_flags
    );

    if (!window) {
        std::cerr << "SdlWindow: Failed to create window: " << SDL_GetError() << "\n";
        return false;
    }

    gl_context = SDL_GL_CreateContext(window);
    if (!gl_context) {
        std::cerr << "SdlWindow: Failed to create GL context: " << SDL_GetError() << "\n";
        return false;
    }

    make_current();

    // Enable VSync
    if (SDL_GL_SetSwapInterval(1) != 0) {
        SDL_GL_SetSwapInterval(0); // Fallback to immediate updates
    }

    update_size();
    return true;
}

void SdlWindow::destroy() {
    if (gl_context) {
        SDL_GL_DeleteContext(gl_context);
        gl_context = nullptr;
    }
    if (window) {
        SDL_DestroyWindow(window);
        window = nullptr;
    }
}

void SdlWindow::update_size() {
    if (!window) return;
    SDL_GetWindowSize(window, &width, &height);
    SDL_GL_GetDrawableSize(window, &drawable_width, &drawable_height);
    if (width > 0) {
        dpi_scale = static_cast<float>(drawable_width) / static_cast<float>(width);
    }
}

void SdlWindow::swap_buffers() {
    if (window) {
        SDL_GL_SwapWindow(window);
    }
}

void SdlWindow::make_current() {
    if (window && gl_context) {
        SDL_GL_MakeCurrent(window, gl_context);
    }
}

void SdlWindow::set_title(const std::string& title) {
    if (window) {
        SDL_SetWindowTitle(window, title.c_str());
    }
}

void SdlWindow::toggle_fullscreen() {
    if (!window) return;
    fullscreen = !fullscreen;
    SDL_SetWindowFullscreen(window, fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
    update_size();
}

void SdlWindow::set_clipboard_text(const std::string& text) {
    SDL_SetClipboardText(text.c_str());
}

std::string SdlWindow::get_clipboard_text() {
    char* clip = SDL_GetClipboardText();
    if (clip) {
        std::string result(clip);
        SDL_free(clip);
        return result;
    }
    return "";
}
