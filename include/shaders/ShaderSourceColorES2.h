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

// ES2: color shader for OpenGL ES 2.0
// ES2: no layout(location) qualifiers -- attribute locations bound via glBindAttribLocation
// ES2: no UBO (Transforms block) -- use u_model_matrix uniform exclusively
// ES2: no uint attributes (a_transform_id, a_user_data) -- removed, always use u_model_matrix
// ES2: attribute/varying instead of in/out
// ES2: gl_FragColor instead of out vec4 v_frag_color

namespace umfeld {
    inline ShaderSource shader_source_color_es2{
        .vertex   = R"(
attribute vec4 a_position;
attribute vec4 a_normal;
attribute vec4 a_color;
attribute vec3 a_tex_coord;

varying vec4 v_color;

uniform mat4 u_model_matrix;
uniform mat4 u_view_projection_matrix;

void main() {
    gl_Position = u_view_projection_matrix * u_model_matrix * a_position;
    v_color = a_color;
}
        )",
        .fragment = R"(
varying vec4 v_color;

void main() {
    gl_FragColor = v_color;
}
        )",
        .geometry = ""};
}
