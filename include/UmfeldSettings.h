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

#include <cstdio>

#include "UmfeldConstants.h"

namespace umfeld {

    class UmfeldSettings {
        bool                  _locked                                  = false;
        SampleAcquisitionMode _audio_sample_acquisition_mode           = AUDIO_BLOCK;
        bool                  _enable_audio                            = false;
        int                   _audio_unique_device_id                  = 0x0010;
        bool                  _enable_graphics                         = false;
        int                   _antialiasing                            = DEFAULT;
        int                   _display                                 = DEFAULT;
        bool                  _fullscreen                              = false;
        bool                  _borderless                              = false;
        bool                  _resizable                               = false;
        bool                  _retina_support                          = true;
        bool                  _always_on_top                           = false;
        bool                  _vsync                                   = true;
        bool                  _render_to_buffer                        = true;
        int                   _save_image_jpeg_quality                 = 100;
        int                   _save_frame_png_compression              = 8;
        bool                  _interpret_textured_shapes_as_transparent = true;
        bool                  _stroke_weight_also_sets_point_size       = true;
        bool                  _enable_libraries                        = true;
        bool                  _enable_events                           = true;
        bool                  _run_update_in_thread                    = DEFAULT_UPDATE_RUN_IN_THREAD;
        bool                  _ignore_key_repeat                       = false;

        static void _warn(const char* name) {
            fprintf(stderr, "UmfeldSettings: '%s' cannot be changed after initialization — call ignored.\n", name);
        }

    public:
        void lock() { _locked = true; }
        bool is_locked() const { return _locked; }

        void                  audio_sample_acquisition_mode(SampleAcquisitionMode v) { if (_locked) { _warn("audio_sample_acquisition_mode"); return; } _audio_sample_acquisition_mode = v; }
        SampleAcquisitionMode audio_sample_acquisition_mode() const { return _audio_sample_acquisition_mode; }

        void enable_audio(bool v) { if (_locked) { _warn("enable_audio"); return; } _enable_audio = v; }
        bool enable_audio() const { return _enable_audio; }

        int next_audio_device_id() { return _audio_unique_device_id++; }

        void enable_graphics(bool v) { if (_locked) { _warn("enable_graphics"); return; } _enable_graphics = v; }
        bool enable_graphics() const { return _enable_graphics; }

        void antialiasing(int v) { if (_locked) { _warn("antialiasing"); return; } _antialiasing = v; }
        int  antialiasing() const { return _antialiasing; }

        void display(int v) { if (_locked) { _warn("display"); return; } _display = v; }
        int  display() const { return _display; }

        void fullscreen(bool v) { if (_locked) { _warn("fullscreen"); return; } _fullscreen = v; }
        bool fullscreen() const { return _fullscreen; }

        void borderless(bool v) { if (_locked) { _warn("borderless"); return; } _borderless = v; }
        bool borderless() const { return _borderless; }

        void resizable(bool v) { if (_locked) { _warn("resizable"); return; } _resizable = v; }
        bool resizable() const { return _resizable; }

        void retina_support(bool v) { if (_locked) { _warn("retina_support"); return; } _retina_support = v; }
        bool retina_support() const { return _retina_support; }

        void always_on_top(bool v) { if (_locked) { _warn("always_on_top"); return; } _always_on_top = v; }
        bool always_on_top() const { return _always_on_top; }

        void vsync(bool v) { if (_locked) { _warn("vsync"); return; } _vsync = v; }
        bool vsync() const { return _vsync; }

        void render_to_buffer(bool v) { if (_locked) { _warn("render_to_buffer"); return; } _render_to_buffer = v; }
        bool render_to_buffer() const { return _render_to_buffer; }

        void force_render_to_buffer(bool v) { _render_to_buffer = v; }

        void save_image_jpeg_quality(int v) { if (_locked) { _warn("save_image_jpeg_quality"); return; } _save_image_jpeg_quality = v; }
        int  save_image_jpeg_quality() const { return _save_image_jpeg_quality; }

        void save_frame_png_compression(int v) { if (_locked) { _warn("save_frame_png_compression"); return; } _save_frame_png_compression = v; }
        int  save_frame_png_compression() const { return _save_frame_png_compression; }

        void interpret_textured_shapes_as_transparent(bool v) { if (_locked) { _warn("interpret_textured_shapes_as_transparent"); return; } _interpret_textured_shapes_as_transparent = v; }
        bool interpret_textured_shapes_as_transparent() const { return _interpret_textured_shapes_as_transparent; }

        void stroke_weight_also_sets_point_size(bool v) { if (_locked) { _warn("stroke_weight_also_sets_point_size"); return; } _stroke_weight_also_sets_point_size = v; }
        bool stroke_weight_also_sets_point_size() const { return _stroke_weight_also_sets_point_size; }

        void enable_libraries(bool v) { if (_locked) { _warn("enable_libraries"); return; } _enable_libraries = v; }
        bool enable_libraries() const { return _enable_libraries; }

        void enable_events(bool v) { if (_locked) { _warn("enable_events"); return; } _enable_events = v; }
        bool enable_events() const { return _enable_events; }

        void run_update_in_thread(bool v) { if (_locked) { _warn("run_update_in_thread"); return; } _run_update_in_thread = v; }
        bool run_update_in_thread() const { return _run_update_in_thread; }

        void ignore_key_repeat(bool v) { if (_locked) { _warn("ignore_key_repeat"); return; } _ignore_key_repeat = v; }
        bool ignore_key_repeat() const { return _ignore_key_repeat; }
    };

    inline UmfeldSettings config;

} // namespace umfeld
