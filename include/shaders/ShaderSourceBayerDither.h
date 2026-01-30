/*
 *  Umfeld
 *
 *  This file is part of the *Umfeld* library (https://github.com/dennisppaul/umfeld).
 *  Copyright (c) 2025 Dennis P Paul.
 *
 *  This library is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This library is distributed in the hope that it will be useful, but
 *  WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 *  General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#pragma once

#include "ShaderSource.h"

namespace umfeld {
    inline ShaderSource shader_source_bayer_dither{
        .vertex   = R"(
layout(location = 0) in vec4 a_position;
layout(location = 1) in vec4 a_normal;
layout(location = 2) in vec4 a_color;
layout(location = 3) in vec3 a_tex_coord;
layout(location = 4) in uint a_transform_id;

layout(std140) uniform Transforms {
    mat4 uModel[256];
};

out vec4 vColor;
out vec2 vTexCoord;

uniform mat4 u_model_matrix;
uniform mat4 u_projection_matrix;
uniform mat4 u_view_matrix;
//uniform mat4 u_view_projection_matrix;

void main() {
    mat4 M;
    if (a_transform_id == 0u) {
        M = u_model_matrix;
    } else {
        M = uModel[a_transform_id - 1u];
    }
    gl_Position = u_projection_matrix * u_view_matrix * M * a_position;
    vColor      = a_color;
    vTexCoord   = a_tex_coord.xy;
}
        )",
        .fragment = R"(
in vec4 vColor;
in vec2 vTexCoord;

out vec4 FragColor;

uniform sampler2D u_texture_unit;
uniform float u_spread; // e.g., 1.0/16.0 for 4x4 Bayer

// 4x4 Bayer Matrix
float bayer4(vec2 p) {
    int x = int(mod(p.x, 4.0));
    int y = int(mod(p.y, 4.0));
    int index = x + y * 4;

    float m[16] = float[](
         0.0,  8.0,  2.0, 10.0,
        12.0,  4.0, 14.0,  6.0,
         3.0, 11.0,  1.0,  9.0,
        15.0,  7.0, 13.0,  5.0
    );

    return m[index] / 16.0;
}

// 8x8 Bayer Matrix
float bayer8(vec2 p) {
    int x = int(mod(p.x, 8.0));
    int y = int(mod(p.y, 8.0));
    int index = x + y * 8;

    float m[64] = float[](
         0.0, 48.0, 12.0, 60.0,  3.0, 51.0, 15.0, 63.0,
        32.0, 16.0, 44.0, 28.0, 35.0, 19.0, 47.0, 31.0,
         8.0, 56.0,  4.0, 52.0, 11.0, 59.0,  7.0, 55.0,
        40.0, 24.0, 36.0, 20.0, 43.0, 27.0, 39.0, 23.0,
         2.0, 50.0, 14.0, 62.0,  1.0, 49.0, 13.0, 61.0,
        34.0, 18.0, 46.0, 30.0, 33.0, 17.0, 45.0, 29.0,
        10.0, 58.0,  6.0, 54.0,  9.0, 57.0,  5.0, 53.0,
        42.0, 26.0, 38.0, 22.0, 41.0, 25.0, 37.0, 21.0
    );

    return m[index] / 64.0;
}

void main() {
    vec4 col = texture(u_texture_unit, vTexCoord) * vColor;

    // Convert to grayscale/brightness
    float gray = dot(col.rgb, vec3(0.299, 0.587, 0.114));

    // Apply Bayer dither
    float threshold = bayer8(gl_FragCoord.xy);

    // Simple binary dither
    float output_gray = gray > threshold ? 1.0 : 0.0;
    vec3 output_color = vec3(vColor.r * output_gray, vColor.g * output_gray, vColor.b * output_gray);

    FragColor = vec4(output_color, col.a);
}
        )"};
}
