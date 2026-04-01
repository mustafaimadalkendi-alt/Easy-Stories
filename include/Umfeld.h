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

#pragma once

#include <vector>
#include <string>

// ReSharper disable once CppUnusedIncludeDirective
#include "UmfeldDefines.h"
#include "UmfeldConstants.h"
#include "UmfeldCallbacks.h"
#include "UmfeldFunctions.h"
#include "UmfeldRecorder.h"
#include "UmfeldFunctionsGraphics.h"
#include "UmfeldSettings.h"
#include "Subsystems.h"

namespace umfeld {

    /* public variables used for *initialization only*  */

    /* --- audio  --- */
    [[deprecated("use config.audio_sample_acquisition_mode(SampleAcquisitionMode) instead")]]
    inline SampleAcquisitionMode audio_sample_acquisition_mode = AUDIO_BLOCK;
    [[deprecated("use config.enable_audio(bool) instead")]]
    inline bool enable_audio = false;
    [[deprecated("use config.next_audio_device_id() instead")]]
    inline int audio_unique_device_id = 0x0010;
    // inline int        audio_format       = 0; // TODO currently only supporting F32

    /* --- graphics --- */
    [[deprecated("use config.enable_graphics(bool) instead")]]
    inline bool enable_graphics = false;
    [[deprecated("use config.antialiasing(int) instead")]]
    inline int antialiasing = DEFAULT;
    [[deprecated("use config.display(int) instead")]]
    inline int display = DEFAULT;
    [[deprecated("use config.fullscreen(bool) instead")]]
    inline bool fullscreen = false;
    [[deprecated("use config.borderless(bool) instead")]]
    inline bool borderless = false;
    [[deprecated("use config.resizable(bool) instead")]]
    inline bool resizable = false;
    [[deprecated("use config.retina_support(bool) instead")]]
    inline bool retina_support = true;
    [[deprecated("use config.always_on_top(bool) instead")]]
    inline bool always_on_top = false;
    [[deprecated("use config.vsync(bool) instead")]]
    inline bool vsync = true;
    [[deprecated("use config.render_to_buffer(bool) instead")]]
    inline bool render_to_buffer = true;
    [[deprecated("use config.save_image_jpeg_quality(int) instead")]]
    inline int save_image_jpeg_quality = 100;
    [[deprecated("use config.save_frame_png_compression(int) instead")]]
    inline int save_frame_png_compression = 8; // 0 = fastest/largest … 9 = slowest/smallest
    [[deprecated("use config.interpret_textured_shapes_as_transparent(bool) instead")]]
    inline bool interpret_textured_shapes_as_transparent = true;
    [[deprecated("use config.stroke_weight_also_sets_point_size(bool) instead")]]
    inline bool stroke_weight_also_sets_point_size = true;

    /* --- libraries + events --- */
    [[deprecated("use config.enable_libraries(bool) instead")]]
    inline bool enable_libraries = true;
    [[deprecated("use config.enable_events(bool) instead")]]
    inline bool enable_events = true;
    [[deprecated("use config.run_update_in_thread(bool) instead")]]
    inline bool run_update_in_thread = DEFAULT_UPDATE_RUN_IN_THREAD;
    [[deprecated("use config.ignore_key_repeat(bool) instead")]]
    inline bool ignore_key_repeat = false;

    /* public variables ( updated by system ) */

    /* --- audio  --- */
    /**
     * @brief global pointer to current audio device. is set by audio subsystem after initialization.
     */
    inline PAudio*       audio_device = nullptr;
    inline AudioUnitInfo audio_unit_info;

    /* --- graphics --- */
    inline PGraphics* g                    = nullptr;
    inline uint32_t*  pixels               = nullptr;
    inline float      width                = DEFAULT_WINDOW_WIDTH;
    inline float      height               = DEFAULT_WINDOW_HEIGHT;
    inline int        frameCount           = 0;
    inline float      frameRate            = DEFAULT_FRAME_RATE;
    inline int        key                  = 0; // events
    inline int        keyCode              = 0; // events
    inline bool       isKeyPressed         = false;
    inline int        mouseButton          = DEFAULT;
    inline bool       isMousePressed       = false;
    inline float      mouseX               = 0;
    inline float      mouseY               = 0;
    inline float      pmouseX              = 0;
    inline float      pmouseY              = 0;
    inline Renderer   renderer             = RENDERER_DEFAULT;
    inline int        display_width        = DEFAULT;
    inline int        display_height       = DEFAULT;
    inline int        depth_buffer_depth   = 24;
    inline int        stencil_buffer_depth = 8;
    inline bool       double_buffered      = true;

    /* public variables *mainly for internal use* */

    /**
     * @brief if enabled graphics, audio and event subsystem will be initialized first and only then
     * events and other client-side subsystems will be initialized sequentially. this might fix issues
     * with some platforms / backends where graphics or audio initialization should happen fisrt.
     */
    inline bool initialize_client_side_subsystems_deferred = true;
    /**
     * @brief if enabled, pressing the `ESC` key will request application shutdown.
     */
    inline bool use_esc_key_to_quit = true;
    /**
     * @brief  if set to true application tries to shutdown gracefully as soon as possible.
     */
    inline bool request_shutdown = false;

    inline bool auto_flush_before_loadPixels = true;

    inline SubsystemGraphics*      subsystem_graphics   = nullptr;
    inline SubsystemAudio*         subsystem_audio      = nullptr;
    inline Subsystem*              subsystem_hid_events = nullptr;
    inline SubsystemLibraries*     subsystem_libraries  = nullptr;
    inline std::vector<Subsystem*> subsystems;

    // TODO move these functions to `UmfeldFunctions`

    inline SDL_Window* get_window() {
        if (subsystem_graphics != nullptr && subsystem_graphics->get_sdl_window != nullptr) {
            return subsystem_graphics->get_sdl_window();
        }
        return nullptr;
    }

    inline void* get_native_renderer() {
        if (subsystem_graphics != nullptr && subsystem_graphics->get_renderer != nullptr) {
            return subsystem_graphics->get_renderer();
        }
        return nullptr;
    }

    inline int get_native_renderer_type() {
        if (subsystem_graphics != nullptr && subsystem_graphics->get_renderer_type != nullptr) {
            return subsystem_graphics->get_renderer_type();
        }
        return DEFAULT;
    }

    inline void add_subsystem(Subsystem* subsystem) {
        static uint16_t subsystem_id = 0;
        if (subsystem != nullptr) {
            subsystems.push_back(subsystem);
            subsystem->id = static_cast<int8_t>(subsystem_id);
            console(format_label("added subsystem"), "SUBSYS(", nf(subsystem->id, 2), ") ", subsystem->name() != nullptr ? subsystem->name() : "(unknown)");
            subsystem_id++;
        }
    }

    inline bool remove_subsystem(const Subsystem* subsystem) {
        for (auto it = subsystems.begin(); it != subsystems.end(); ++it) {
            if (*it == subsystem) {
                subsystems.erase(it);
                return true;
            }
        }
        return false;
    }
} // namespace umfeld
