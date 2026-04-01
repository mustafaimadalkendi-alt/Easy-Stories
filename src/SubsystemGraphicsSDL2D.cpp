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

#include "Umfeld.h"
#include "PGraphicsSDL2D.h"
#include "SubsystemGraphics.h"

namespace umfeld::subsystem {
    // TODO Ref https://github.com/libsdl-org/SDL/blob/main/docs/hello.c

    static SDL_Window*   window        = nullptr;
    static SDL_Renderer* sdl_renderer  = nullptr;
    static float         pixel_density = 1.0f;

    static void setup_pre() {
        if (window == nullptr) {
            return;
        }

        if (g == nullptr) {
            return;
        }

        int        framebuffer_width, framebuffer_height;
        const bool success = SDL_GetWindowSizeInPixels(window, &framebuffer_width, &framebuffer_height);
        if (!success) {
            warning("Failed to get window size in pixels.");
        }

        int w = 0, h = 0;
        SDL_GetRenderOutputSize(sdl_renderer, &w, &h);
        console(fl("render output size"), width, " x ", height, " px");


        pixel_density = SDL_GetWindowPixelDensity(window);
        if (pixel_density <= 0) {
            warning("failed to get valid pixel density: ", pixel_density, " defaulting to 1.0");
            pixel_density = 1.0f;
        }

        console(fl("renderer"), g->name());
        console(fl("render to offscreen"), g->render_to_offscreen ? "true" : "false");
        console(fl("framebuffer size"), framebuffer_width, " x ", framebuffer_height, " px");
        console(fl("graphics size"), width, " x ", height, " px");
        console(fl("pixel_density"), pixel_density);

        if (umfeld::config.retina_support() && pixel_density > 1.0f) {
            // Set up logical presentation for proper high DPI handling.
            // This makes the renderer work in logical coordinates (width x height)
            // while SDL handles the scaling to the actual framebuffer size.
            // SDL_LOGICAL_PRESENTATION_LETTERBOX maintains aspect ratio.
            if (!SDL_SetRenderLogicalPresentation(sdl_renderer,
                                                  static_cast<int>(width),
                                                  static_cast<int>(height),
                                                  SDL_LOGICAL_PRESENTATION_STRETCH)) {
                warning("failed to set render logical presentation: ", SDL_GetError());
            }
        } else {
            SDL_SetRenderScale(sdl_renderer, pixel_density, pixel_density);
        }

        g->pixelDensity(pixel_density); // NOTE setting pixel density from actual configuration
        g->init(nullptr, w, h);
        // g->init(nullptr, framebuffer_width, framebuffer_height);
        g->width  = width;
        g->height = height;
        g->lock_init_properties(true);
    }

    static void setup_post() {}

    static void shutdown() {
        if (sdl_renderer) {
            SDL_DestroyRenderer(sdl_renderer);
            sdl_renderer = nullptr;
        }
        if (window) {
            SDL_DestroyWindow(window);
            window = nullptr;
        }
        if (g) {
            delete g;
            g = nullptr;
        }
    }

    static bool init() {
        SDL_WindowFlags flags = 0;
        if (!SDL_CreateWindowAndRenderer(DEFAULT_WINDOW_TITLE,
                                         static_cast<int>(umfeld::width),
                                         static_cast<int>(umfeld::height),
                                         get_SDL_WindowFlags(flags),
                                         &window,
                                         &sdl_renderer)) {
            return false;
        }

        console(format_label("renderer name"), SDL_GetRendererName(sdl_renderer));
        console(format_label("renderer property"), SDL_GetRendererProperties(sdl_renderer));

        center_display(window);

        SDL_ShowWindow(window);
        return true;
    }

    static void draw_pre() {
        // NOTE: High DPI is handled by SDL_WINDOW_HIGH_PIXEL_DENSITY flag and
        // SDL_SetRenderLogicalPresentation in setup_pre().
        // Do NOT call SDL_SetRenderScale here, as that would cause pixelation.
        if (g == nullptr) {
            return;
        }
        g->beginDraw();
    }

    static void draw_post() {
        if (g != nullptr) {
            g->endDraw();
        }
        if (sdl_renderer != nullptr) {
            SDL_RenderPresent(sdl_renderer);
        }
    }

    static void set_flags(uint32_t& subsystem_flags) {
        subsystem_flags |= SDL_INIT_VIDEO;
    }

    static void handle_resize(const int new_w, const int new_h) {
        umfeld::width  = new_w;
        umfeld::height = new_h;
        if (g != nullptr) {
            g->width  = static_cast<float>(new_w);
            g->height = static_cast<float>(new_h);
        }
        if (sdl_renderer != nullptr) {
            if (umfeld::config.retina_support() && pixel_density > 1.0f) {
                SDL_SetRenderLogicalPresentation(sdl_renderer, new_w, new_h, SDL_LOGICAL_PRESENTATION_STRETCH);
            } else {
                SDL_SetRenderScale(sdl_renderer, pixel_density, pixel_density);
            }
        }
    }

    // ReSharper disable once CppParameterMayBeConstPtrOrRef
    [[maybe_unused]] static void event(SDL_Event* event) {
        if (event == nullptr) {
            return;
        }
        if (event->type == SDL_EVENT_WINDOW_RESIZED) {
            handle_resize(event->window.data1, event->window.data2);
        }
    }

    // ReSharper disable once CppParameterMayBeConstPtrOrRef
    [[maybe_unused]] static void event_in_update_loop(SDL_Event* event) {
        if (event == nullptr) {
            return;
        }
        if (event->type == SDL_EVENT_WINDOW_RESIZED) {
            handle_resize(event->window.data1, event->window.data2);
        }
    }

    static PGraphics* create_native_graphics(const bool render_to_offscreen) {
        return new PGraphicsSDL2D(sdl_renderer, render_to_offscreen);
    }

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
        return sdl_renderer;
    }

    static int get_renderer_type() {
        return RENDERER_SDL_2D;
    }

    static const char* name() {
        return "SDL 2D";
    }
} // namespace umfeld::subsystem

umfeld::SubsystemGraphics* umfeld_create_subsystem_graphics_sdl2d() {
    auto* graphics                   = new umfeld::SubsystemGraphics{};
    graphics->set_flags              = umfeld::subsystem::set_flags;
    graphics->init                   = umfeld::subsystem::init;
    graphics->setup_pre              = umfeld::subsystem::setup_pre;
    graphics->setup_post             = umfeld::subsystem::setup_post;
    graphics->draw_pre               = umfeld::subsystem::draw_pre;
    graphics->draw_post              = umfeld::subsystem::draw_post;
    graphics->shutdown               = umfeld::subsystem::shutdown;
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
