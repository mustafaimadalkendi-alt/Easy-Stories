/*
 * Umfeld
 *
 * This file is part of the *Umfeld* library (https://codeberg.org/Umfeld/umfeld).
 * Copyright (c) 2025 Dennis P Paul.
 *
 * This library is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, version 3.
 *
 * This library is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 */

// ES2: This file is the OpenGL ES 2.0 adaptation of SubsystemGraphicsOpenGL_ES_3_0.cpp.
// ES2: Key differences:
// ES2: - GL context version is 2.0 instead of 3.0
// ES2: - blit_framebuffer_object_to_screenbuffer is always false (no glBlitFramebuffer in ES 2.0)
// ES2: - Creates PGraphicsOpenGL_ES_2_0 instead of PGraphicsOpenGL_3

#ifndef DISABLE_OPENGL

#include "SubsystemGraphicsOpenGL.h"
#include "PGraphicsOpenGL_ES_2_0.h"

namespace umfeld::subsystem {
    static SDL_Window*   window                                  = nullptr;
    static SDL_GLContext gl_context                              = nullptr;
    // ES2: always false -- glBlitFramebuffer is not available in ES 2.0
    // ES2: framebuffer is rendered to screen via fullscreen textured quad instead
    static bool          blit_framebuffer_object_to_screenbuffer = false;

    static void draw_pre();
    static void draw_post();

    static bool init() {
        OpenGLGraphicsInfo info;
        // ES2: request OpenGL ES 2.0 context
        info.major_version        = 2;
        info.minor_version        = 0;
        info.profile              = SDL_GL_CONTEXT_PROFILE_ES;
        info.width                = width;
        info.height               = height;
        info.depth_buffer_depth   = depth_buffer_depth;
        info.stencil_buffer_depth = stencil_buffer_depth;
        info.double_buffered      = double_buffered;
        return OGL_init(window, gl_context, info);
    }

    static void setup_pre() {
        PGraphicsOpenGL::OGL_check_error("SUBSYSTEM_GRAPHICS_OPENGL_ES_2_0::setup_pre(begin)");
        OGL_setup_pre(window);
        PGraphicsOpenGL::OGL_check_error("SUBSYSTEM_GRAPHICS_OPENGL_ES_2_0::setup_pre(end)");
    }

    static void setup_post() {
        PGraphicsOpenGL::OGL_check_error("SUBSYSTEM_GRAPHICS_OPENGL_ES_2_0::setup_post(begin)");
        OGL_setup_post();
        PGraphicsOpenGL::OGL_check_error("SUBSYSTEM_GRAPHICS_OPENGL_ES_2_0::setup_post(end)");
    }

    static void draw_pre() {
        PGraphicsOpenGL::OGL_check_error("SUBSYSTEM_GRAPHICS_OPENGL_ES_2_0::draw_pre(begin)");
        OGL_draw_pre();
        PGraphicsOpenGL::OGL_check_error("SUBSYSTEM_GRAPHICS_OPENGL_ES_2_0::draw_pre(end)");
    }

    static void draw_post() {
        PGraphicsOpenGL::OGL_check_error("SUBSYSTEM_GRAPHICS_OPENGL_ES_2_0::draw_post(begin)");
        // ES2: blit_framebuffer_object_to_screenbuffer is always false
        OGL_draw_post(window, blit_framebuffer_object_to_screenbuffer);
        PGraphicsOpenGL::OGL_check_error("SUBSYSTEM_GRAPHICS_OPENGL_ES_2_0::draw_post(end)");
    }

    static void shutdown() {
        SDL_GL_DestroyContext(gl_context);
        SDL_DestroyWindow(window);
    }

    static void set_flags(uint32_t& subsystem_flags) {
        subsystem_flags |= SDL_INIT_VIDEO;
    }

    // ReSharper disable once CppParameterMayBeConstPtrOrRef
    static void event(SDL_Event* event) {
        if (event == nullptr) {
            return;
        }
        if (event->type == SDL_EVENT_WINDOW_RESIZED) {}
    }

    static void resize_graphics(SDL_Window* window) {
        if (g == nullptr) {
            return;
        }

        if (window == nullptr) {
            return;
        }

        int  _width, _height;
        bool success = SDL_GetWindowSize(window, &_width, &_height);
        if (!success) {
            error_in_function("failed to get window size: ", SDL_GetError());
            return;
        }

        int framebuffer_width, framebuffer_height;
        success = SDL_GetWindowSizeInPixels(window, &framebuffer_width, &framebuffer_height);
        if (!success) {
            error_in_function("failed to get window size in pixels: ", SDL_GetError());
            return;
        }

        float pixel_density = SDL_GetWindowPixelDensity(window);
        if (pixel_density <= 0) {
            warning_in_function("invalid pixel density: ", pixel_density, " defaulting to 1.0");
            pixel_density = 1.0f;
        }

#if UMFELD_DEBUG_WINDOW_RESIZE
        console("--------------------------------");
        console("DEBUGGING INFO re-init graphics");
        console(fl("framebuffer size"), framebuffer_width, " x ", framebuffer_height, " px");
        console(fl("graphics size"), width, " x ", height, " px");
        console(fl("pixel_density"), pixel_density);
        console("--------------------------------");
#endif

        width  = _width;
        height = _height;
        g->resize(framebuffer_width, framebuffer_height);
        g->pixelDensity(pixel_density);
        g->width  = width;
        g->height = height;
    }

    // ReSharper disable once CppParameterMayBeConstPtrOrRef
    static void event_in_update_loop(SDL_Event* event) {
        if (event == nullptr) {
            return;
        }
        if (event->type == SDL_EVENT_WINDOW_RESIZED || event->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
            resize_graphics(window);
        }
    }

    static PGraphics* create_native_graphics(const bool render_to_offscreen) {
#ifdef OPENGL_ES_2_0
        // ES2: create the ES 2.0 graphics context instead of PGraphicsOpenGL_3
        return new PGraphicsOpenGL_ES_2_0(render_to_offscreen);
#else
        error("RENDERER_OPENGL_ES_2_0 requires `OPENGL_ES_2_0` to be defined. e.g `-DOPENGL_ES_2_0` in CLI or `set(UMFELD_OPENGL_VERSION \"OPENGL_ES_2_0\")` in `CMakeLists.txt`");
        return nullptr;
#endif
    }

    // ReSharper disable once CppParameterMayBeConstPtrOrRef
    static void set_title(const std::string& title) {
        if (window) {
            SDL_SetWindowTitle(window, title.c_str());
        }
    }

    static std::string get_title() {
        if (window) {
            std::string title = SDL_GetWindowTitle(window);
            return title;
        }
        return "";
    }

    static void set_window_position(const int x, const int y) {
        if (window == nullptr) {
            return;
        }
        SDL_SetWindowPosition(window, x, y);
    }

    static void get_window_position(int& x, int& y) {
        if (window == nullptr) {
            return;
        }
        SDL_GetWindowPosition(window, &x, &y);
    }

    static void set_window_size(const int width, const int height) {
        if (window == nullptr) {
            return;
        }
        SDL_SetWindowSize(window, width, height);
    }

    static void get_window_size(int& width, int& height) {
        if (window == nullptr) {
            return;
        }
        SDL_GetWindowSize(window, &width, &height);
    }

    static SDL_Window* get_sdl_window() {
        return window;
    }

    static void* get_renderer() {
        return gl_context;
    }

    static int get_renderer_type() {
        // ES2: return the ES 2.0 renderer type constant
        return RENDERER_OPENGL_ES_2_0;
    }

    static const char* name() {
        return "OpenGL ES 2.0";
    }
} // namespace umfeld::subsystem

umfeld::SubsystemGraphics* umfeld_create_subsystem_graphics_openglves20() {
    auto* graphics                   = new umfeld::SubsystemGraphics{};
    graphics->set_flags              = umfeld::subsystem::set_flags;
    graphics->init                   = umfeld::subsystem::init;
    graphics->setup_pre              = umfeld::subsystem::setup_pre;
    graphics->setup_post             = umfeld::subsystem::setup_post;
    graphics->draw_pre               = umfeld::subsystem::draw_pre;
    graphics->draw_post              = umfeld::subsystem::draw_post;
    graphics->shutdown               = umfeld::subsystem::shutdown;
    graphics->event                  = umfeld::subsystem::event;
    graphics->event_in_update_loop   = umfeld::subsystem::event_in_update_loop;
    graphics->create_native_graphics = umfeld::subsystem::create_native_graphics;
    graphics->set_title              = umfeld::subsystem::set_title;
    graphics->get_title              = umfeld::subsystem::get_title;
    graphics->set_window_size        = umfeld::subsystem::set_window_size;
    graphics->get_window_size        = umfeld::subsystem::get_window_size;
    graphics->set_window_position    = umfeld::subsystem::set_window_position;
    graphics->get_window_position    = umfeld::subsystem::get_window_position;
    graphics->get_sdl_window         = umfeld::subsystem::get_sdl_window;
    graphics->get_renderer           = umfeld::subsystem::get_renderer;
    graphics->get_renderer_type      = umfeld::subsystem::get_renderer_type;
    graphics->name                   = umfeld::subsystem::name;
    return graphics;
}

#endif // DISABLE_OPENGL
