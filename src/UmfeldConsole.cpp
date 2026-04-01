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

#include "UmfeldConsole.h"
#include "UmfeldConstants.h"

namespace umfeld {

    LogOutputFunction& _error_output_function() {
        static LogOutputFunction func = nullptr;
        return func;
    }

    LogOutputFunction& _warning_output_function() {
        static LogOutputFunction func = nullptr;
        return func;
    }

    LogOutputFunction& _console_output_function() {
        static LogOutputFunction func = nullptr;
        return func;
    }

    bool error_emit_timestamp   = true;
    bool warning_emit_timestamp = true;
    bool console_emit_timestamp = true;

    void set_error_output_function(LogOutputFunction func) { _error_output_function() = std::move(func); }
    void set_warning_output_function(LogOutputFunction func) { _warning_output_function() = std::move(func); }
    void set_console_output_function(LogOutputFunction func) { _console_output_function() = std::move(func); }

    std::string format_label(const std::string& label, const size_t width) {
        if (label.length() >= width) {
            return label + " : ";
        }
        return label + std::string(width - label.length(), ' ') + " : ";
    }

    std::string fl(const std::string& text) {
        return format_label(text, DEFAULT_CONSOLE_LABEL_WIDTH);
    }

    std::string separator(const bool equal_sign, const std::size_t length) {
        return std::string(length, equal_sign ? '=' : '-');
    }

} // namespace umfeld
