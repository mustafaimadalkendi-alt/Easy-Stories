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

#include <SDL3/SDL.h>

#include <cstdint>
#include <chrono>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>

#include <glm/glm.hpp>

#include "UmfeldDefines.h"
#include "UmfeldConstants.h"

namespace umfeld {
    class PAudio;
    class PImage;
    class PGraphics;
    struct AudioUnitInfo;
    class LibraryListener;
    struct Vertex;
    template<typename T>
    class SamplerT;
    using Sampler = SamplerT<float>;

    // TODO clean up function order
    // Color
    void    rgb_to_hsb_f(float r, float g, float b, float& h, float& s, float& v);
    void    hsb_to_rgb_f(float h, float s, float v, float& r, float& g, float& b);
    void    color_unpack_f(color_t color, float& r, float& g, float& b, float& a);
    color_t color_pack_f(float r, float g, float b, float a);
    void    color_unpack_i(color_t color, uint8_t& r, uint8_t& g, uint8_t& b, uint8_t& a);
    color_t color_pack_i(uint8_t r, uint8_t g, uint8_t b, uint8_t a);
    color_t color_pack_i(uint8_t r, uint8_t g, uint8_t b);
    float   red_f(color_t color);
    float   green_f(color_t color);
    float   blue_f(color_t color);
    float   alpha_f(color_t color);
    // String
    inline bool              equals(const std::string_view a, const std::string_view b) { return a == b; }
    bool                     begins_with(const std::string& str, const std::string& prefix);
    bool                     ends_with(const std::string& str, const std::string& suffix);
    std::string              to_hex(uint32_t value);
    std::string              to_hex(uint16_t value);
    std::string              to_hex(uint8_t value);
    bool                     file_exists(const std::string& file_path);
    bool                     resource_file_exists(const std::string& resource_file_path);
    bool                     directory_exists(const std::string& dir_path);
    std::string              find_file_in_paths(const std::vector<std::string>& paths, const std::string& filename);
    std::string              find_in_environment_path(const std::string& filename);
    std::string              get_executable_location();
    void                     get_files(std::vector<std::string>& files, const std::string& directory, const std::string& extension = "", bool sort = true);
    std::vector<std::string> get_files(const std::string& directory, const std::string& extension = "", bool sort = true);
    int                      get_int_from_argument(const std::string& argument);
    std::string              get_string_from_argument(const std::string& argument);
    std::string              timestamp();
    void                     audio(int  input_channels   = static_cast<uint8_t>(DEFAULT_INPUT_CHANNELS),
                                   int  output_channels  = static_cast<uint8_t>(DEFAULT_OUTPUT_CHANNELS),
                                   int  sample_rate      = static_cast<int>(DEFAULT_SAMPLE_RATE),
                                   int  buffer_size      = static_cast<int>(DEFAULT_AUDIO_BUFFER_SIZE),
                                   int  input_device_id  = DEFAULT_AUDIO_DEVICE,
                                   int  output_device_id = DEFAULT_AUDIO_DEVICE,
                                   bool threaded         = DEFAULT_AUDIO_RUN_IN_THREAD);
    void                     audio(int                input_channels,
                                   int                output_channels,
                                   int                sample_rate,
                                   int                buffer_size,
                                   const std::string& input_device_name,
                                   const std::string& output_device_name,
                                   bool               threaded = DEFAULT_AUDIO_RUN_IN_THREAD);
    void                     audio(const AudioUnitInfo& info);
    void                     audio_start(PAudio* device = nullptr);
    void                     audio_stop(PAudio* device = nullptr);
    uint32_t                 get_audio_sample_rate();
    int8_t                   get_audio_input_channels();
    int8_t                   get_audio_output_channels();
    uint32_t                 get_audio_buffer_size();
    bool                     is_initialized();
    std::string              getTitle();
    void                     getLocation(const int& x, const int& y);
    void                     setWindowSize(int width, int height); // TODO does not work ATM
    void                     getWindowSize(int& width, int& height);
    void                     set_frame_rate(float fps);
    inline void              setFrameRate(const float fps) { set_frame_rate(fps); }
    void                     register_library(LibraryListener* listener);         /* implemented in subsystems */
    void                     unregister_library(const LibraryListener* listener); /* implemented in subsystems */
    std::vector<Vertex>      loadOBJ(const std::string& file, bool material = true);
    Sampler*                 loadSample(const std::string& file, bool resample_to_audio_device = true);
    void                     saveImage(const PImage* image, const std::string& filename);
    PAudio*                  createAudio(const AudioUnitInfo* device_info);
    void                     profile(Profile profile_name);
    void                     profile(Profile profile_name, PGraphics* pg);

    /* --- utilities --- */

    uint64_t get_ticks();

    SDL_WindowFlags get_SDL_WindowFlags(SDL_WindowFlags& flags);

    template<typename Func, typename... Args>
    double time_function_ms(Func&& func, Args&&... args) {
        const auto start = std::chrono::high_resolution_clock::now();

        // Call the function with forwarded arguments
        std::invoke(std::forward<Func>(func), std::forward<Args>(args)...);

        const auto                                      end     = std::chrono::high_resolution_clock::now();
        const std::chrono::duration<double, std::milli> elapsed = end - start;
        return elapsed.count(); // in milliseconds
    }

    /* --- templated functions --- */

    template<typename T, glm::qualifier Q>
    std::ostream& operator<<(std::ostream& os, const glm::vec<2, T, Q>& v) {
        return os << "(" << v.x << ", " << v.y << ")";
    }

    template<typename T, glm::qualifier Q>
    std::ostream& operator<<(std::ostream& os, const glm::vec<3, T, Q>& v) {
        return os << "(" << v.x << ", " << v.y << ", " << v.z << ")";
    }

    template<typename T, glm::qualifier Q>
    std::ostream& operator<<(std::ostream& os, const glm::vec<4, T, Q>& v) {
        return os << "(" << v.x << ", " << v.y << ", " << v.z << ", " << v.w << ")";
    }

    template<typename T>
    static auto to_printable(const T& value) -> std::conditional_t<std::is_same_v<T, uint8_t>, int, const T&> {
        if constexpr (std::is_same_v<T, uint8_t>) {
            return static_cast<int>(value);
        } else {
            return value;
        }
    }

    template<typename T, glm::qualifier Q, int N>
    auto to_printable(const glm::vec<N, T, Q>& v) {
        return v; // The ostream operator will handle the actual printing
    }

    template<typename... Args>
    std::string to_string(const Args&... args) {
        std::ostringstream oss;
        (oss << ... << args);
        return oss.str();
    }

    /* --- logging --- */

    using LogOutputFunction = std::function<void(const std::string& message)>;

    inline LogOutputFunction& _error_output_function() {
        static LogOutputFunction func = nullptr;
        return func;
    }

    inline LogOutputFunction& _warning_output_function() {
        static LogOutputFunction func = nullptr;
        return func;
    }

    inline LogOutputFunction& _console_output_function() {
        static LogOutputFunction func = nullptr;
        return func;
    }

    inline void set_error_output_function(LogOutputFunction func) { _error_output_function() = std::move(func); }
    inline void set_warning_output_function(LogOutputFunction func) { _warning_output_function() = std::move(func); }
    inline void set_console_output_function(LogOutputFunction func) { _console_output_function() = std::move(func); }
    inline bool error_emit_timestamp   = true;
    inline bool warning_emit_timestamp = true;
    inline bool console_emit_timestamp = true;

    template<typename... Args>
    void error(const Args&... args) {
#if (UMFELD_PRINT_ERRORS)
        std::ostringstream os;
        ((os << to_printable(args)), ...);
        const std::string message = std::string(error_emit_timestamp ? timestamp() + " " + "UMFELD.ERROR   : " : "") + os.str();
        if (_error_output_function()) {
            _error_output_function()(message);
        } else {
            std::cerr << message << std::endl;
            std::flush(std::cerr);
        }
#endif
    }

    template<typename... Args>
    void warning(const Args&... args) {
#if (UMFELD_PRINT_WARNINGS)
        std::ostringstream os;
        ((os << to_printable(args)), ...);
        const std::string message = std::string(warning_emit_timestamp ? timestamp() + " " + "UMFELD.WARNING : " : "") + os.str();
        if (_warning_output_function()) {
            _warning_output_function()(message);
        } else {
            std::cerr << message << std::endl;
            std::flush(std::cerr);
        }
#endif
    }

    template<typename... Args>
    void console(const Args&... args) {
#if (UMFELD_PRINT_CONSOLE)
        std::ostringstream os;
        ((os << to_printable(args)), ...);
        const std::string message = std::string(console_emit_timestamp ? timestamp() + " " + "UMFELD.CONSOLE : " : "") + os.str();
        // const std::string message = console_emit_timestamp ? timestamp() + " " + "UMFELD.CONSOLE : " : "." + os.str();
        if (_console_output_function()) {
            _console_output_function()(message);
        } else {
            std::cout << message << std::endl;
            std::flush(std::cout);
        }
#endif
    }

    /**
     * similar to `console()` but does not append a newline at the end
     * @tparam Args
     * @param args
     */
    template<typename... Args>
    void console_n(const Args&... args) {
#if (UMFELD_PRINT_CONSOLE)
        std::ostringstream os;
        ((os << to_printable(args)), ...);
        const std::string message = std::string(console_emit_timestamp ? timestamp() + " " + "UMFELD.CONSOLE : " : "") + os.str();
        if (_console_output_function()) {
            _console_output_function()(message);
        } else {
            std::cout << message;
            std::flush(std::cout);
        }
#endif
    }

    /**
     * similar to `console()` but does not append timestamp and label at the beginning nor a newline at the end
     * @tparam Args
     * @param args
     */
    template<typename... Args>
    void console_c(const Args&... args) {
#if (UMFELD_PRINT_CONSOLE)
        std::ostringstream os;
        ((os << to_printable(args)), ...);
        const std::string message = os.str();
        if (_console_output_function()) {
            _console_output_function()(message);
        } else {
            std::cout << message;
            std::flush(std::cout);
        }
#endif
    }

#define error_in_function(...) umfeld::error("'", __func__, "' :: ", __VA_ARGS__)

#define warning_in_function(...) umfeld::warning("'", __func__, "' :: ", __VA_ARGS__)
#define _warning_in_function_once(counter, ...)                   \
    do {                                                          \
        static bool _once_flag_##counter = false;                 \
        if (!_once_flag_##counter) {                              \
            umfeld::warning("'", __func__, "' :: ", __VA_ARGS__); \
            _once_flag_##counter = true;                          \
        }                                                         \
    } while (0)
#define warning_in_function_once(...) \
    _warning_in_function_once(__COUNTER__, __VA_ARGS__)
#define _warning_once(counter, ...)                               \
    do {                                                          \
        static bool _once_flag_##counter = false;                 \
        if (!_once_flag_##counter) {                              \
            umfeld::warning("'", __func__, "' :: ", __VA_ARGS__); \
            _once_flag_##counter = true;                          \
        }                                                         \
    } while (0)
#define warning_once(...) \
    _warning_once(__COUNTER__, __VA_ARGS__)

#define console_in_function(...) umfeld::console("'", __func__, "' :: ", __VA_ARGS__)
#define _console_in_function_once(counter, ...)                   \
    do {                                                          \
        static bool _once_flag_##counter = false;                 \
        if (!_once_flag_##counter) {                              \
            umfeld::console("'", __func__, "' :: ", __VA_ARGS__); \
            _once_flag_##counter = true;                          \
        }                                                         \
    } while (0)
#define console_in_function_once(...) \
    _console_in_function_once(__COUNTER__, __VA_ARGS__)
#define _console_once(counter, ...)               \
    do {                                          \
        static bool _once_flag_##counter = false; \
        if (!_once_flag_##counter) {              \
            umfeld::console(__VA_ARGS__);         \
            _once_flag_##counter = true;          \
        }                                         \
    } while (0)
#define console_once(...) \
    _console_once(__COUNTER__, __VA_ARGS__)

    inline std::string format_label(const std::string& label, const size_t width = DEFAULT_CONSOLE_LABEL_WIDTH) {
        if (label.length() >= width) {
            return label + " : "; // Ensure spacing even if label is too long
        }
        return label + std::string(width - label.length(), ' ') + " : ";
    }

    inline std::string fl(const std::string& text) {
        constexpr size_t column_width = DEFAULT_CONSOLE_LABEL_WIDTH;
        return format_label(text, column_width);
    }

    inline std::string separator(const bool equal_sign = true, const std::size_t length = DEFAULT_CONSOLE_WIDTH) {
        return std::string(length, equal_sign ? '=' : '-');
    }

#define run_once(code)             \
    do {                           \
        static bool _done = false; \
        if (!_done) {              \
            _done = true;          \
            code                   \
        }                          \
    } while (false)

    /* --- random --- */

    inline Random& _random_mode() {
        static Random mode = FAST;
        return mode;
    }

    inline void   set_random_mode(const Random mode) { _random_mode() = mode; }
    inline Random get_random_mode() { return _random_mode(); }
    void          set_sketch_path(const std::string& path);
    void          pin_thread_to_core(int core_id);

    /* --- power of two --- */

    inline int next_power_of_two(int value) {
        if (value <= 0) {
            return 1;
        }
        value--;
        value |= value >> 1;
        value |= value >> 2;
        value |= value >> 4;
        value |= value >> 8;
        value |= value >> 16;
        return value + 1;
    }

    inline bool is_power_of_two(const int value) {
        return value > 0 && (value & (value - 1)) == 0;
    }
} // namespace umfeld