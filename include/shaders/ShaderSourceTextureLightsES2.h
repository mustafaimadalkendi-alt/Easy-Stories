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

// ES2: texture+lights shader for OpenGL ES 2.0
// ES2: texture2D() instead of texture()
// ES2: attribute/varying, gl_FragColor, no UBO, no uint attributes

namespace umfeld {
    inline ShaderSource shader_source_texture_lights_es2{
        .vertex   = R"(
attribute vec4 a_position;
attribute vec4 a_normal;
attribute vec4 a_color;
attribute vec3 a_tex_coord;

varying vec4 vColor;
varying vec4 vBackColor;
varying vec2 vTexCoord;

uniform mat4 u_model_matrix;
uniform mat4 u_view_projection_matrix;
uniform mat4 u_view_matrix;

uniform vec4 ambient;
uniform vec4 specular;
uniform vec4 emissive;
uniform float shininess;

uniform int lightCount;
uniform vec4 lightPosition[8];
uniform vec3 lightNormal[8];
uniform vec3 lightAmbient[8];
uniform vec3 lightDiffuse[8];
uniform vec3 lightSpecular[8];
uniform vec3 lightFalloff[8];
uniform vec2 lightSpot[8];

float falloffFactor(vec3 lightPos, vec3 vertPos, vec3 coeff) {
    vec3 lpv = lightPos - vertPos;
    vec3 dist = vec3(1.0);
    dist.z = dot(lpv, lpv);
    dist.y = sqrt(dist.z);
    return 1.0 / dot(dist, coeff);
}

float spotFactor(vec3 lightPos, vec3 vertPos, vec3 lightNorm, float minCos, float spotExp) {
    vec3 lpv = normalize(lightPos - vertPos);
    vec3 nln = -1.0 * lightNorm;
    float spotCos = dot(nln, lpv);
    return spotCos <= minCos ? 0.0 : pow(spotCos, spotExp);
}

float lambertFactor(vec3 lightDir, vec3 vecNormal) {
    return max(0.0, dot(lightDir, vecNormal));
}

float blinnPhongFactor(vec3 lightDir, vec3 vertPos, vec3 vecNormal, float shine) {
    vec3 np = normalize(vertPos);
    vec3 ldp = normalize(lightDir - np);
    return pow(max(0.0, dot(ldp, vecNormal)), shine);
}

void main() {
    mat4 M = u_model_matrix;
    mat4 MV = u_view_matrix * M;
    gl_Position = u_view_projection_matrix * M * a_position;

    mat3 normalMatrix = mat3(MV);
    vec3 n = normalMatrix * a_normal.xyz;
    if (length(n) < 1e-6) {
        n = a_normal.xyz;
    }

    vec3 ecVertex = vec3(MV * a_position);
    vec3 ecNormal = normalize(n);
    vec3 ecNormalInv = -ecNormal;

    vec3 totalAmbient = vec3(0.0);
    vec3 totalFrontDiffuse = vec3(0.0);
    vec3 totalFrontSpecular = vec3(0.0);
    vec3 totalBackDiffuse = vec3(0.0);
    vec3 totalBackSpecular = vec3(0.0);

    for (int i = 0; i < 8; i++) {
        if (i >= lightCount) break;

        vec3 lightPos = lightPosition[i].xyz;
        bool isDir = lightPosition[i].w < 1.0;
        float spotCos = lightSpot[i].x;
        float spotExp = lightSpot[i].y;

        vec3 lightDir;
        float falloff = 1.0;
        float spotf = 1.0;

        if (isDir) {
            lightDir = -lightNormal[i];
        } else {
            falloff = falloffFactor(lightPos, ecVertex, lightFalloff[i]);
            lightDir = normalize(lightPos - ecVertex);
        }

        if (spotExp > 0.0) {
            spotf = spotFactor(lightPos, ecVertex, lightNormal[i], spotCos, spotExp);
        }

        if (any(greaterThan(lightAmbient[i], vec3(0)))) {
            totalAmbient += lightAmbient[i] * falloff;
        }

        if (any(greaterThan(lightDiffuse[i], vec3(0)))) {
            totalFrontDiffuse += lightDiffuse[i] * falloff * spotf * lambertFactor(lightDir, ecNormal);
            totalBackDiffuse += lightDiffuse[i] * falloff * spotf * lambertFactor(lightDir, ecNormalInv);
        }

        if (any(greaterThan(lightSpecular[i], vec3(0)))) {
            totalFrontSpecular += lightSpecular[i] * falloff * spotf * blinnPhongFactor(lightDir, ecVertex, ecNormal, shininess);
            totalBackSpecular += lightSpecular[i] * falloff * spotf * blinnPhongFactor(lightDir, ecVertex, ecNormalInv, shininess);
        }
    }

    vColor = vec4(totalAmbient, 0.0) * ambient +
             vec4(totalFrontDiffuse, 1.0) * a_color +
             vec4(totalFrontSpecular, 0.0) * specular +
             vec4(emissive.rgb, 0.0);

    vBackColor = vec4(totalAmbient, 0.0) * ambient +
                 vec4(totalBackDiffuse, 1.0) * a_color +
                 vec4(totalBackSpecular, 0.0) * specular +
                 vec4(emissive.rgb, 0.0);

    vTexCoord = a_tex_coord.xy;
}
        )",
        .fragment = R"(
varying vec4 vColor;
varying vec4 vBackColor;
varying vec2 vTexCoord;

uniform sampler2D u_texture_unit;

void main() {
    vec4 tex = texture2D(u_texture_unit, vTexCoord);
    gl_FragColor = tex * (gl_FrontFacing ? vColor : vBackColor);
}
        )"};
}
