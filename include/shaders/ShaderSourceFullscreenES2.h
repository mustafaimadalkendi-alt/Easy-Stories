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

#include "ShaderSource.h"

// ES2: fullscreen shader for OpenGL ES 2.0
// ES2: no gl_VertexID -- must supply a VBO with fullscreen quad vertex positions
// ES2: attribute/varying, texture2D(), gl_FragColor

namespace umfeld {
    inline ShaderSource shader_source_fullscreen_es2{
        .vertex   = R"(
attribute vec2 a_position;
attribute vec2 a_tex_coord;

varying vec2 vUV;

void main() {
    vUV = a_tex_coord;
    gl_Position = vec4(a_position, 0.0, 1.0);
}
        )",
        .fragment = R"(
varying vec2 vUV;

uniform sampler2D u_texture_unit;

void main() {
    gl_FragColor = texture2D(u_texture_unit, vUV);
}
        )"};
}
