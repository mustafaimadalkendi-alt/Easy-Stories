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

#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <type_traits>

#include <glm/glm.hpp>

#include "UmfeldDefines.h"

namespace umfeld {

    /* --- forward declaration --- */

    std::string timestamp();

    /* --- logging --- */

    using LogOutputFunction = std::function<void(const std::string& message)>;

    LogOutputFunction& _error_output_function();
    LogOutputFunction& _warning_output_function();
    LogOutputFunction& _console_output_function();

    extern bool error_emit_timestamp;
    extern bool warning_emit_timestamp;
    extern bool console_emit_timestamp;

    void set_error_output_function(LogOutputFunction func);
    void set_warning_output_function(LogOutputFunction func);
    void set_console_output_function(LogOutputFunction func);

    /* --- glm ostream operators --- */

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

    /* --- to_printable --- */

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

    /* --- console, warning, error templates --- */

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

#define run_once(code)             \
    do {                           \
        static bool _done = false; \
        if (!_done) {              \
            _done = true;          \
            code                   \
        }                          \
    } while (false)

    /* --- formatting helpers --- */

    std::string format_label(const std::string& label, size_t width = 39);
    std::string fl(const std::string& text);
    std::string separator(bool equal_sign = true, std::size_t length = 78);

} // namespace umfeld
