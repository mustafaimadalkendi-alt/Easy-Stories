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

#include <glm/glm.hpp>

#include "UmfeldConstants.h"
#include "UmfeldTypes.h"

namespace umfeld {

    class VertexBuffer;
    class PShader;

    enum class InstanceType : uint8_t { NONE,
                                        RECT,
                                        ELLIPSE };

    /**
     * per-instance data for instanced primitive rendering (rect, ellipse).
     * layout matches the instance VBO attribute layout expected by the instanced shaders.
     * total size: 96 bytes (mat4=64 + vec4=16 + vec4=16).
     */
    struct InstanceRecord {
        glm::mat4 transform{1.0f};     // pre-multiplied model+shape transform (columns at offsets 0,16,32,48)
        glm::vec4 color{1.0f};         // rgba color (offset 64)
        glm::vec4 uv_rect{0, 0, 1, 1}; // (u0, v0, u1, v1) texture crop (offset 80)
    };

    struct UShape {
        ShapeMode           mode{POLYGON};
        ShapeMode           draw_as{INHERIT};
        StrokeState         stroke;
        bool                filled{true};
        std::vector<Vertex> vertices;
        glm::mat4           model_matrix{};
        bool                transparent{};
        bool                closed{false};
        uint16_t            texture_id{TEXTURE_NONE};
        bool                light_enabled{false};
        LightingState       lighting;
        /**
         * a shape can supply a custom shader.
         * - shader
         */
        PShader* shader{nullptr};
        /**
         * a shape can supply a custom vertex buffer.
         * - vertex buffer must be initialized and valid
         * - `vertices` will be ignored ( and can be left empty )
         * - shapes are ( maybe ) rendered in a dedicated path
         */
        VertexBuffer* vertex_buffer{nullptr};

        // NOTE these are only used in shape renderer
        glm::vec3 center_object_space{};
        float     depth{};

        // NOTE instanced rendering path
        InstanceType   instance_type{InstanceType::NONE};
        InstanceRecord instance_record{};
    };
} // namespace umfeld