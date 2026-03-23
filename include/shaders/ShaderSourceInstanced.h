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

namespace umfeld {

    /**
     * instanced color shader — for opaque non-textured rects and ellipses.
     *
     * vertex attributes (per-vertex, divisor=0):
     *   location 0: a_pos    (vec2) — canonical geometry position (unit quad: [0,1]², unit circle: [-1,1]²)
     *   location 1: a_uv     (vec2) — canonical UV in [0,1]²
     *
     * instance attributes (per-instance, divisor=1):
     *   location 2–5: a_transform (mat4 columns c0..c3) — pre-multiplied model matrix
     *   location 6:   a_color     (vec4) — rgba color
     *   location 7:   a_uv_rect   (vec4) — (u0, v0, u1, v1) texture crop, unused in color shader
     */
    inline ShaderSource shader_source_instanced_color{
        .vertex   = R"(
layout(location = 0) in vec2 a_pos;
layout(location = 1) in vec2 a_uv;
layout(location = 2) in vec4 a_transform_c0;
layout(location = 3) in vec4 a_transform_c1;
layout(location = 4) in vec4 a_transform_c2;
layout(location = 5) in vec4 a_transform_c3;
layout(location = 6) in vec4 a_color;
layout(location = 7) in vec4 a_uv_rect;

out vec4 v_color;

uniform mat4 u_view_projection_matrix;

void main() {
    mat4 M = mat4(a_transform_c0, a_transform_c1, a_transform_c2, a_transform_c3);
    gl_Position = u_view_projection_matrix * M * vec4(a_pos, 0.0, 1.0);
    v_color = a_color;
}
        )",
        .fragment = R"(
in vec4 v_color;

out vec4 v_frag_color;

void main() {
    v_frag_color = v_color;
}
        )",
        .geometry = ""};

    /**
     * instanced texture shader — for opaque textured rects and ellipses.
     * identical vertex stage to the color variant; fragment stage samples u_texture_unit.
     * the uv_rect instance attribute maps canonical [0,1] UVs into an arbitrary texture region,
     * enabling texture atlas usage and flip-y support without changing geometry.
     */
    inline ShaderSource shader_source_instanced_texture{
        .vertex   = R"(
layout(location = 0) in vec2 a_pos;
layout(location = 1) in vec2 a_uv;
layout(location = 2) in vec4 a_transform_c0;
layout(location = 3) in vec4 a_transform_c1;
layout(location = 4) in vec4 a_transform_c2;
layout(location = 5) in vec4 a_transform_c3;
layout(location = 6) in vec4 a_color;
layout(location = 7) in vec4 a_uv_rect;

out vec4 v_color;
out vec2 v_tex_coord;

uniform mat4 u_view_projection_matrix;

void main() {
    mat4 M = mat4(a_transform_c0, a_transform_c1, a_transform_c2, a_transform_c3);
    gl_Position = u_view_projection_matrix * M * vec4(a_pos, 0.0, 1.0);
    v_tex_coord = a_uv_rect.xy + a_uv * (a_uv_rect.zw - a_uv_rect.xy);
    v_color = a_color;
}
        )",
        .fragment = R"(
in vec4 v_color;
in vec2 v_tex_coord;

out vec4 v_frag_color;

uniform sampler2D u_texture_unit;

void main() {
    v_frag_color = texture(u_texture_unit, v_tex_coord) * v_color;
}
        )",
        .geometry = ""};

} // namespace umfeld
