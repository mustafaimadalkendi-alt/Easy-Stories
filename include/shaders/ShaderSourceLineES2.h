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

// ES2: line shader for OpenGL ES 2.0
// ES2: no UBO, no uint attributes
// ES2: attribute/varying, gl_FragColor

namespace umfeld {
    inline ShaderSource shader_source_line_es2{
        .vertex   = R"(
attribute vec4 a_position;
attribute vec4 a_normal;
attribute vec4 a_color;

varying vec4 v_color;

uniform mat4 u_model_matrix;
uniform mat4 u_view_matrix;
uniform mat4 u_projection_matrix;

uniform vec4 u_viewport;
uniform int  u_perspective;
uniform vec3 u_scale;

void main() {
    mat4 M = u_model_matrix;
    mat4 modelviewMatrix =  u_view_matrix * M;
    mat4 projectionMatrix = u_projection_matrix;
    vec4 direction = a_normal;
    vec4 posp = modelviewMatrix * a_position;
    vec4 posq = modelviewMatrix * (a_position + vec4(direction.xyz, 0));

    // Moving vertices slightly toward the camera
    // to avoid depth-fighting with the fill triangles.
    posp.xyz = posp.xyz * u_scale;
    posq.xyz = posq.xyz * u_scale;

    vec4 p = projectionMatrix * posp;
    vec4 q = projectionMatrix * posq;

    vec2 tangent = (q.xy*p.w - p.xy*q.w) * u_viewport.zw;

    // don't normalize zero vector
    tangent = length(tangent) == 0.0 ? vec2(0.0, 0.0) : normalize(tangent);

    // flip tangent to normal
    vec2 normal = vec2(-tangent.y, tangent.x);

    float thickness = direction.w;
    vec2 offset = normal * thickness;

    // Perspective
    vec2 perspScale = (projectionMatrix * vec4(1, -1, 0, 0)).xy;

    // No Perspective
    vec2 noPerspScale = p.w / (0.5 * u_viewport.zw);

    // ES2: mix() works the same in GLSL ES 1.00
    gl_Position.xy = p.xy + offset.xy * mix(noPerspScale, perspScale, float(u_perspective > 0));
    gl_Position.zw = p.zw;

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
