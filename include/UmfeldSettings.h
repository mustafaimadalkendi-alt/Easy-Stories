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

#include <optional>

#include "UmfeldConstants.h"
#include "UmfeldConsole.h"

namespace umfeld {

    class UmfeldSettings {
        bool _locked               = false;
        int  _audio_unique_device_id = 0x0010;

        std::optional<SampleAcquisitionMode> _audio_sample_acquisition_mode;
        std::optional<bool>                  _enable_audio;
        std::optional<bool>                  _enable_graphics;
        std::optional<int>                   _antialiasing;
        std::optional<int>                   _display;
        std::optional<bool>                  _fullscreen;
        std::optional<bool>                  _borderless;
        std::optional<bool>                  _resizable;
        std::optional<bool>                  _retina_support;
        std::optional<bool>                  _always_on_top;
        std::optional<bool>                  _vsync;
        std::optional<bool>                  _render_to_buffer;
        std::optional<int>                   _save_image_jpeg_quality;
        std::optional<int>                   _save_frame_png_compression;
        std::optional<bool>                  _interpret_textured_shapes_as_transparent;
        std::optional<bool>                  _stroke_weight_also_sets_point_size;
        std::optional<bool>                  _enable_libraries;
        std::optional<bool>                  _enable_events;
        std::optional<bool>                  _run_update_in_thread;
        std::optional<bool>                  _ignore_key_repeat;

        static void _warn(const char* name) {
            warning("UmfeldSettings: '", name, "' cannot be changed after initialization — call ignored.");
        }

    public:
        void lock() { _locked = true; }
        bool is_locked() const { return _locked; }

        void                  audio_sample_acquisition_mode(SampleAcquisitionMode v) { if (_locked) { _warn("audio_sample_acquisition_mode"); return; } _audio_sample_acquisition_mode = v; }
        SampleAcquisitionMode audio_sample_acquisition_mode() const { return _audio_sample_acquisition_mode.value_or(AUDIO_BLOCK); }
        bool                  audio_sample_acquisition_mode_is_set() const { return _audio_sample_acquisition_mode.has_value(); }

        void enable_audio(bool v) { if (_locked) { _warn("enable_audio"); return; } _enable_audio = v; }
        bool enable_audio() const { return _enable_audio.value_or(false); }
        bool enable_audio_is_set() const { return _enable_audio.has_value(); }

        int next_audio_device_id() { return _audio_unique_device_id++; }

        void enable_graphics(bool v) { if (_locked) { _warn("enable_graphics"); return; } _enable_graphics = v; }
        bool enable_graphics() const { return _enable_graphics.value_or(false); }
        bool enable_graphics_is_set() const { return _enable_graphics.has_value(); }

        void antialiasing(int v) { if (_locked) { _warn("antialiasing"); return; } _antialiasing = v; }
        int  antialiasing() const { return _antialiasing.value_or(DEFAULT); }
        bool antialiasing_is_set() const { return _antialiasing.has_value(); }

        void display(int v) { if (_locked) { _warn("display"); return; } _display = v; }
        int  display() const { return _display.value_or(DEFAULT); }
        bool display_is_set() const { return _display.has_value(); }

        void fullscreen(bool v) { if (_locked) { _warn("fullscreen"); return; } _fullscreen = v; }
        bool fullscreen() const { return _fullscreen.value_or(false); }
        bool fullscreen_is_set() const { return _fullscreen.has_value(); }

        void borderless(bool v) { if (_locked) { _warn("borderless"); return; } _borderless = v; }
        bool borderless() const { return _borderless.value_or(false); }
        bool borderless_is_set() const { return _borderless.has_value(); }

        void resizable(bool v) { if (_locked) { _warn("resizable"); return; } _resizable = v; }
        bool resizable() const { return _resizable.value_or(false); }
        bool resizable_is_set() const { return _resizable.has_value(); }

        void retina_support(bool v) { if (_locked) { _warn("retina_support"); return; } _retina_support = v; }
        bool retina_support() const { return _retina_support.value_or(true); }
        bool retina_support_is_set() const { return _retina_support.has_value(); }

        void always_on_top(bool v) { if (_locked) { _warn("always_on_top"); return; } _always_on_top = v; }
        bool always_on_top() const { return _always_on_top.value_or(false); }
        bool always_on_top_is_set() const { return _always_on_top.has_value(); }

        void vsync(bool v) { if (_locked) { _warn("vsync"); return; } _vsync = v; }
        bool vsync() const { return _vsync.value_or(true); }
        bool vsync_is_set() const { return _vsync.has_value(); }

        void render_to_buffer(bool v) { if (_locked) { _warn("render_to_buffer"); return; } _render_to_buffer = v; }
        bool render_to_buffer() const { return _render_to_buffer.value_or(true); }
        bool render_to_buffer_is_set() const { return _render_to_buffer.has_value(); }

        void force_render_to_buffer(bool v) { _render_to_buffer = v; }

        void save_image_jpeg_quality(int v) { if (_locked) { _warn("save_image_jpeg_quality"); return; } _save_image_jpeg_quality = v; }
        int  save_image_jpeg_quality() const { return _save_image_jpeg_quality.value_or(100); }
        bool save_image_jpeg_quality_is_set() const { return _save_image_jpeg_quality.has_value(); }

        void save_frame_png_compression(int v) { if (_locked) { _warn("save_frame_png_compression"); return; } _save_frame_png_compression = v; }
        int  save_frame_png_compression() const { return _save_frame_png_compression.value_or(8); }
        bool save_frame_png_compression_is_set() const { return _save_frame_png_compression.has_value(); }

        void interpret_textured_shapes_as_transparent(bool v) { if (_locked) { _warn("interpret_textured_shapes_as_transparent"); return; } _interpret_textured_shapes_as_transparent = v; }
        bool interpret_textured_shapes_as_transparent() const { return _interpret_textured_shapes_as_transparent.value_or(true); }
        bool interpret_textured_shapes_as_transparent_is_set() const { return _interpret_textured_shapes_as_transparent.has_value(); }

        void stroke_weight_also_sets_point_size(bool v) { if (_locked) { _warn("stroke_weight_also_sets_point_size"); return; } _stroke_weight_also_sets_point_size = v; }
        bool stroke_weight_also_sets_point_size() const { return _stroke_weight_also_sets_point_size.value_or(true); }
        bool stroke_weight_also_sets_point_size_is_set() const { return _stroke_weight_also_sets_point_size.has_value(); }

        void enable_libraries(bool v) { if (_locked) { _warn("enable_libraries"); return; } _enable_libraries = v; }
        bool enable_libraries() const { return _enable_libraries.value_or(true); }
        bool enable_libraries_is_set() const { return _enable_libraries.has_value(); }

        void enable_events(bool v) { if (_locked) { _warn("enable_events"); return; } _enable_events = v; }
        bool enable_events() const { return _enable_events.value_or(true); }
        bool enable_events_is_set() const { return _enable_events.has_value(); }

        void run_update_in_thread(bool v) { if (_locked) { _warn("run_update_in_thread"); return; } _run_update_in_thread = v; }
        bool run_update_in_thread() const { return _run_update_in_thread.value_or(DEFAULT_UPDATE_RUN_IN_THREAD); }
        bool run_update_in_thread_is_set() const { return _run_update_in_thread.has_value(); }

        void ignore_key_repeat(bool v) { if (_locked) { _warn("ignore_key_repeat"); return; } _ignore_key_repeat = v; }
        bool ignore_key_repeat() const { return _ignore_key_repeat.value_or(false); }
        bool ignore_key_repeat_is_set() const { return _ignore_key_repeat.has_value(); }
    };

    inline UmfeldSettings config;

} // namespace umfeld
