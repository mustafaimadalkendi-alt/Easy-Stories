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

#include "Geometry.h"
#include "PGraphics.h"
#include "UShapeRenderer.h"

namespace umfeld {
    class UShapeRendererOBJ final : public UShapeRenderer {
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

            const StrokeRenderMode stroke_render_mode = graphics->get_stroke_render_mode();

            for (auto& shape: shapes) {
                if (shape.filled) {
                    UShape fill_shape = shape;
                    graphics->convert_fill_shape_to_triangles(fill_shape);
                    graphics->emit_shape_fill_triangles(fill_shape);
                } else if (shape.stroke.stroke_weight > 0) {
                    emit_stroke(shape, stroke_render_mode);
                }
            }
            shapes.clear();
        }

        void set_shader_program(PShader* shader, ShaderProgramType shader_role) override {}

    private:
        void emit_stroke(UShape& shape, const StrokeRenderMode stroke_render_mode) const {
            std::vector<UShape> line_strips;
            PGraphics::convert_stroke_shape_to_line_strip(shape, line_strips);

            switch (stroke_render_mode) {
                case STROKE_RENDER_MODE_NATIVE:
                    for (auto& s: line_strips) {
                        graphics->emit_shape_stroke_line_strip(s);
                    }
                    break;

                case STROKE_RENDER_MODE_TRIANGULATE_2D: {
                    std::vector<Vertex> triangulated;
                    for (auto& s: line_strips) {
                        graphics->triangulate_line_strip_vertex(shape.model_matrix, s.vertices, s.stroke, s.closed, triangulated);
                    }
                    if (!triangulated.empty()) {
                        UShape ts;
                        ts.filled       = true;
                        ts.mode         = TRIANGLES;
                        ts.model_matrix = glm::mat4(1.0f);
                        ts.vertices     = std::move(triangulated);
                        ts.transparent  = shape.transparent;
                        graphics->emit_shape_fill_triangles(ts);
                    }
                } break;

                case STROKE_RENDER_MODE_TUBE_3D:
                    for (auto& s: line_strips) {
                        // Pre-transform vertices to world space so the radius is in world units.
                        // box()/sphere() bake their size into the model matrix via scale(), so
                        // applying stroke_weight in local space would be scaled up by that factor.
                        std::vector<Vertex> world_verts = s.vertices;
                        for (auto& v: world_verts) {
                            v.position = shape.model_matrix * v.position;
                        }
                        const std::vector<Vertex> tube_verts = generate_tube_mesh(world_verts, s.stroke.stroke_weight / 2.0f, s.closed);
                        UShape                    ts;
                        ts.filled       = true;
                        ts.mode         = TRIANGLES;
                        ts.model_matrix = glm::mat4(1.0f); // already in world space
                        ts.vertices     = tube_verts;
                        ts.transparent  = shape.transparent;
                        graphics->emit_shape_fill_triangles(ts);
                    }
                    break;

                default:
                    warning_in_function_once("UShapeRendererOBJ: unsupported stroke render mode — use NATIVE, TRIANGULATE_2D, or TUBE_3D");
                    break;
            }
        }
    };
} // namespace umfeld
