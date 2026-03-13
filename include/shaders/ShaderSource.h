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

#include <string>

namespace umfeld {
    struct ShaderSource {
        // TODO maybe add this to header:
        //      for OpenGL ES 3.0 change from:
        //      ```glsl
        //      #version 330 core
        //      ```
        //      to:
        //      ```glsl
        //      #version 300 es
        //      precision mediump float;
        //      precision mediump int;
        //      precision mediump sampler2D;
        //      ```
        //      and create shader source with dynamic array size
        //      ```c
        //      std::string transformsDefine = "#define MAX_TRANSFORMS " + std::to_string(MAX_TRANSFORMS) + "\n";
        //      const auto texturedVS = transformsDefine + R"(#version 330 core
        //      ```

        // NOTE that it is important to start the header immediately with `#version` after `R"(`
        //      to avoid issues with the shader compiler ( e.g on Windows ).
#if defined(OPENGL_ES_3_0)
        inline static std::string header = R"(#version 300 es
                                precision mediump float;
                                precision mediump int;
                                precision mediump sampler2D;
        )";
#elif defined(OPENGL_ES_2_0)
        inline static std::string header = R"(#version 100
                                precision mediump float;
                                precision mediump int;
                                precision mediump sampler2D;
        )";
#elif defined(OPENGL_3_3_CORE)
        inline static std::string header = R"(#version 330 core
        )";
#elif defined(OPENGL_2_0)
        inline static std::string header = R"(#version 110
        )";
#else
        inline static std::string header = "";
#endif
        const char* vertex;
        const char* fragment;
        const char* geometry;

        std::string get_vertex_source() const {
            if (vertex == nullptr) {
                return "";
            }
            return get_versioned_source(vertex);
        }

        std::string get_fragment_source() const {
            if (fragment == nullptr) {
                return "";
            }
            return get_versioned_source(fragment);
        }

        std::string get_geometry_source() const {
            if (geometry == nullptr) {
                return "";
            }
            return get_versioned_source(geometry);
        }

        static std::string get_versioned_source(const std::string& source) {
            if (source.empty()) {
                return "";
            }
            // NOTE add a newline after the header to ensure proper formatting
            if (header.back() != '\n') {
                return header + '\n' + source;
            }
            return header + source;
        }
    };
} // namespace umfeld
