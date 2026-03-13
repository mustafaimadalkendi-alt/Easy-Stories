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

// ES2: point shader for OpenGL ES 2.0
// ES2: no UBO, no uint attributes
// ES2: attribute/varying, gl_FragColor

namespace umfeld {
    inline ShaderSource shader_source_point_es2{
        .vertex   = R"(
attribute vec4 a_position;
attribute vec4 a_normal;
attribute vec4 a_color;

varying vec4 v_color;

uniform mat4 u_model_matrix;
uniform mat4 u_projection_matrix;
uniform mat4 u_view_matrix;

uniform vec4 u_viewport;
uniform int  u_perspective;

void main() {
    mat4 M = u_model_matrix;
    mat4 modelviewMatrix =  u_view_matrix * M;
    mat4 projectionMatrix = u_projection_matrix;
    vec2 offset = a_normal.xy;

    vec4 pos = modelviewMatrix * a_position;
    vec4 clip = projectionMatrix * pos;

    // Perspective
    vec2 perspScale = (projectionMatrix * vec4(1, -1, 0, 0)).xy;

    // No Perspective
    vec2 noPerspScale = clip.w / (0.5 * u_viewport.zw);

    gl_Position.xy = clip.xy + offset.xy * mix(noPerspScale, perspScale, float(u_perspective > 0));
    gl_Position.zw = clip.zw;

    v_color = a_color;
}
        )",
        .fragment = R"(
varying vec4 v_color;

void main() {
    gl_FragColor = v_color;
}
        )"};
}
