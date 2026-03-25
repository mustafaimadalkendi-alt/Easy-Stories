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
    inline ShaderSource shader_source_floyd_steinberg_dither{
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
uniform vec2  resolution;  // texture dimensions in pixels (e.g. vec2(1024, 768))
uniform float u_levels;    // quantization levels: 2.0 = black/white, 4.0 = 4 shades, etc.
uniform float u_strength;  // FS error weight [0, 1]; use 1.0 for best FS character

// GPU approximation of Floyd-Steinberg error diffusion.
//
// True FS is serial — it cannot be replicated in a single fragment pass because
// errors from ALL prior pixels are never available. This shader combines two things:
//
//  1. Interleaved Gradient Noise (IGN) as a spatially-varying threshold.
//     This guarantees correct dithering density in uniform regions (which pure
//     first-order FS error would leave completely un-dithered).
//
//  2. First-order FS error from upstream neighbours, using the classic weights:
//
//              *    7/16
//    3/16   5/16   1/16
//
//     This adds the characteristic FS directionality at colour gradients.
//
// Y-direction note:
//   PGraphics (createGraphics) sets flip_y_texcoords=true, so vTexCoord.y = 1
//   at screen top and vTexCoord.y = 0 at screen bottom (Y decreases downward).
//   "Above" in raster order is therefore +texel.y, not −texel.y.

float lum(vec3 c) {
    return dot(c, vec3(0.299, 0.587, 0.114));
}

// Quantize v to n evenly spaced levels in [0, 1]
float quantize(float v, float levels) {
    return floor(clamp(v, 0.0, 1.0) * (levels - 1.0) + 0.5) / (levels - 1.0);
}

// Interleaved Gradient Noise: low-discrepancy, organic-looking, no banding.
// Returns a value in [0, 1) that varies per screen pixel.
float ign(vec2 pixel) {
    return fract(52.9829189 * fract(pixel.x * 0.06711056 + pixel.y * 0.00583715));
}

void main() {
    vec2  texel = 1.0 / resolution;
    vec2  pixel = floor(gl_FragCoord.xy); // screen-space pixel, Y=0 at bottom

    vec4  col  = texture(u_texture_unit, vTexCoord) * vColor;
    float gray = lum(col.rgb);

    // --- 1. FS error terms from upstream neighbours ---
    float g_left  = lum(texture(u_texture_unit, vTexCoord + vec2(-texel.x,  0.0     )).rgb);
    float g_above = lum(texture(u_texture_unit, vTexCoord + vec2( 0.0,     +texel.y )).rgb);
    float g_ul    = lum(texture(u_texture_unit, vTexCoord + vec2(-texel.x, +texel.y )).rgb);
    float g_ur    = lum(texture(u_texture_unit, vTexCoord + vec2(+texel.x, +texel.y )).rgb);

    float fs_err = (g_left  - quantize(g_left,  u_levels)) * (7.0 / 16.0)
                 + (g_above - quantize(g_above, u_levels)) * (5.0 / 16.0)
                 + (g_ul    - quantize(g_ul,    u_levels)) * (1.0 / 16.0)
                 + (g_ur    - quantize(g_ur,    u_levels)) * (3.0 / 16.0);

    // --- 2. IGN threshold: ±0.5 in level-space = ±(0.5 / (levels-1)) in [0,1] ---
    // Shifts the quantization threshold per pixel so uniform regions are dithered.
    float threshold = (ign(pixel) - 0.5) / (u_levels - 1.0);

    float adjusted = clamp(gray + u_strength * fs_err + threshold, 0.0, 1.0);
    float dithered = quantize(adjusted, u_levels);

    vec3 output_color = vec3(vColor.r * dithered, vColor.g * dithered, vColor.b * dithered);
    FragColor = vec4(output_color, col.a);
}
        )"};
}
