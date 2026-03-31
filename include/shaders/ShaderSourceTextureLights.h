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
    inline ShaderSource shader_source_texture_lights{
        .vertex   = R"(
layout(location = 0) in vec4 a_position;
layout(location = 1) in vec4 a_normal;
layout(location = 2) in vec4 a_color;
layout(location = 3) in vec3 a_tex_coord;
layout(location = 4) in uint a_transform_id;
layout(location = 5) in uint a_user_data;

layout(std140) uniform Transforms {
    mat4 uModel[256];
};

out vec4 vColor;
out vec3 vEcNormal;
out vec3 vEcVertex;
out vec2 vTexCoord;

uniform mat4 u_model_matrix;
uniform mat4 u_view_projection_matrix;
uniform mat4 u_view_matrix;

void main() {
    mat4 M;
    if (a_transform_id == 0u) {
        M = u_model_matrix;
    } else {
        M = uModel[a_transform_id - 1u];
    }
    mat4 MV = u_view_matrix * M;
    gl_Position = u_view_projection_matrix * M * a_position;

    mat3 normalMatrix = mat3(MV);
    vEcNormal  = normalMatrix * a_normal.xyz;
    vEcVertex  = vec3(MV * a_position);
    vColor     = a_color;
    vTexCoord  = a_tex_coord.xy;
}
        )",
        .fragment = R"(
in vec4 vColor;
in vec3 vEcNormal;
in vec3 vEcVertex;
in vec2 vTexCoord;

out vec4 FragColor;

uniform sampler2D u_texture_unit;

uniform vec4  ambient;
uniform vec4  specular;
uniform vec4  emissive;
uniform float shininess;

uniform int   lightCount;
uniform vec4  lightPosition[8];
uniform vec3  lightNormal[8];
uniform vec3  lightAmbient[8];
uniform vec3  lightDiffuse[8];
uniform vec3  lightSpecular[8];
uniform vec3  lightFalloff[8];
uniform vec2  lightSpot[8];

const float zero_float = 0.0;
const float one_float  = 1.0;
const vec3  zero_vec3  = vec3(0);

float falloffFactor(vec3 lightPos, vec3 vertPos, vec3 coeff) {
    vec3 lpv  = lightPos - vertPos;
    vec3 dist = vec3(one_float);
    dist.z    = dot(lpv, lpv);
    dist.y    = sqrt(dist.z);
    return one_float / dot(dist, coeff);
}

float spotFactor(vec3 lightPos, vec3 vertPos, vec3 lightNorm, float minCos, float spotExp) {
    vec3  lpv     = normalize(lightPos - vertPos);
    vec3  nln     = -one_float * lightNorm;
    float spotCos = dot(nln, lpv);
    return spotCos <= minCos ? zero_float : pow(spotCos, spotExp);
}

float lambertFactor(vec3 lightDir, vec3 vecNormal) {
    return max(zero_float, dot(lightDir, vecNormal));
}

float blinnPhongFactor(vec3 lightDir, vec3 vertPos, vec3 vecNormal, float shine) {
    vec3 np  = normalize(vertPos);
    vec3 ldp = normalize(lightDir - np);
    return pow(max(zero_float, dot(ldp, vecNormal)), shine);
}

void main() {
    vec3 ecNormal    = normalize(vEcNormal);
    vec3 ecNormalInv = -ecNormal;

    vec3 totalAmbient       = vec3(0.0);
    vec3 totalFrontDiffuse  = vec3(0.0);
    vec3 totalFrontSpecular = vec3(0.0);
    vec3 totalBackDiffuse   = vec3(0.0);
    vec3 totalBackSpecular  = vec3(0.0);

    for (int i = 0; i < 8; i++) {
        if (i >= lightCount) break;

        vec3  lightPos = lightPosition[i].xyz;
        bool  isDir    = lightPosition[i].w < 1.0;
        float spotCos  = lightSpot[i].x;
        float spotExp  = lightSpot[i].y;

        vec3  lightDir;
        float falloff = 1.0;
        float spotf   = 1.0;

        if (isDir) {
            lightDir = -lightNormal[i];
        } else {
            falloff  = falloffFactor(lightPos, vEcVertex, lightFalloff[i]);
            lightDir = normalize(lightPos - vEcVertex);
        }

        if (spotExp > 0.0) {
            spotf = spotFactor(lightPos, vEcVertex, lightNormal[i], spotCos, spotExp);
        }

        if (any(greaterThan(lightAmbient[i], zero_vec3))) {
            totalAmbient += lightAmbient[i] * falloff;
        }
        if (any(greaterThan(lightDiffuse[i], zero_vec3))) {
            totalFrontDiffuse += lightDiffuse[i] * falloff * spotf * lambertFactor(lightDir, ecNormal);
            totalBackDiffuse  += lightDiffuse[i] * falloff * spotf * lambertFactor(lightDir, ecNormalInv);
        }
        if (any(greaterThan(lightSpecular[i], zero_vec3))) {
            totalFrontSpecular += lightSpecular[i] * falloff * spotf * blinnPhongFactor(lightDir, vEcVertex, ecNormal,    shininess);
            totalBackSpecular  += lightSpecular[i] * falloff * spotf * blinnPhongFactor(lightDir, vEcVertex, ecNormalInv, shininess);
        }
    }

    vec4 tex = texture(u_texture_unit, vTexCoord);

    vec4 frontColor = vec4(totalAmbient,      0.0) * ambient  +
                      vec4(totalFrontDiffuse,  1.0) * vColor * tex +
                      vec4(totalFrontSpecular, 0.0) * specular +
                      vec4(emissive.rgb,       0.0);

    vec4 backColor  = vec4(totalAmbient,     0.0) * ambient  +
                      vec4(totalBackDiffuse,  1.0) * vColor * tex +
                      vec4(totalBackSpecular, 0.0) * specular +
                      vec4(emissive.rgb,      0.0);

    FragColor = gl_FrontFacing ? frontColor : backColor;
}
        )"};
}
