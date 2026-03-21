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

#ifndef DISABLE_PDF

#include "UShapeRenderer.h"
#include "PGraphics.h"

namespace umfeld {
    class UShapeRendererPDF final : public UShapeRenderer {
        std::vector<UShape> shapes;

    public:
        void init(PGraphics* g, const std::vector<PShader*>& shader_programs) override {
            this->graphics = g;
        }

        void submit_shape(UShape& shape) override {
            shapes.push_back(std::move(shape));
        }

        void flush(const glm::mat4& view_matrix, const glm::mat4& projection_matrix) override {
            if (graphics == nullptr) {
                return;
            }

            for (auto& shape: shapes) {
                if (shape.filled) {
                    UShape fill_shape = shape;
                    graphics->convert_fill_shape_to_triangles(fill_shape);
                    graphics->emit_shape_fill_triangles(fill_shape);
                }

                if (shape.stroke.stroke_weight > 0) {
                    std::vector<UShape> stroke_shapes;
                    PGraphics::convert_stroke_shape_to_line_strip(shape, stroke_shapes);
                    for (auto& s: stroke_shapes) {
                        graphics->emit_shape_stroke_line_strip(s);
                    }
                }
            }
            shapes.clear();
        }

        void set_shader_program(PShader* shader, ShaderProgramType shader_role) override {}
    };
} // namespace umfeld
#endif // DISABLE_PDF