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

#include <SDL3/SDL.h>

#include "UShapeRenderer.h"
#include "PGraphicsSDL2D.h"
#include "SDL2DTextureCache.h"

namespace umfeld {
    class UShapeRendererSDL2D : public UShapeRenderer {
        SDL_Renderer*       renderer{nullptr};
        SDL2DTextureCache*  texture_cache{nullptr};
        std::vector<UShape> shapes;
        uint32_t            frame_total_shapes_count{0};
        bool                apply_model_transformations{true};

    public:
        explicit UShapeRendererSDL2D(SDL_Renderer* renderer, SDL2DTextureCache* texture_cache) : renderer(renderer), texture_cache(texture_cache) {}

        ~UShapeRendererSDL2D() override {
            shapes.clear();
        }

        void init(PGraphics* g, const std::vector<PShader*>& shader_programs) override {
            graphics = g;
        }

        void flush(const glm::mat4& view_matrix, const glm::mat4& projection_matrix) override {
            console_once("@flush processing total shapes: ", shapes.size());

            if (shapes.empty() || graphics == nullptr) {
                prepare_next_flush_frame();
                return;
            }

            // NOTE only submission order rendering is supported in SDL2D backend ATM
            // if (graphics->get_render_mode() == RENDER_MODE_SORTED_BY_SUBMISSION_ORDER) {
            std::vector<UShape> processed_shapes;
            processed_shapes.reserve(shapes.size());
            process_shapes_submission_order(processed_shapes);
            // flush_shapes_submission_order(processed_shapes, view_matrix, projection_matrix);
            for (auto& shape: processed_shapes) {
                render_shape(shape);
            }
            // }

            prepare_next_flush_frame();
        }

        void submit_shape(UShape& shape) override {
            if (renderer == nullptr) {
                return;
            }
            if (shape.vertices.empty()) {
                return;
            }
            frame_total_shapes_count++;
            shapes.push_back(std::move(shape));

            // TODO below is for debugging only
            //
            // if (shape.filled) {
            //     const int  num_vertices = static_cast<int>(shape.vertices.size());
            //     SDL_Vertex vertices[num_vertices];
            //     for (size_t i = 0; i < shape.vertices.size(); ++i) {
            //         vertices[i].position.x  = shape.vertices[i].position.x;
            //         vertices[i].position.y  = shape.vertices[i].position.y;
            //         vertices[i].color.r     = shape.vertices[i].color.r;
            //         vertices[i].color.g     = shape.vertices[i].color.g;
            //         vertices[i].color.b     = shape.vertices[i].color.b;
            //         vertices[i].color.a     = shape.vertices[i].color.a;
            //         vertices[i].tex_coord.x = shape.vertices[i].tex_coord.x;
            //         vertices[i].tex_coord.y = shape.vertices[i].tex_coord.y;
            //     }
            //     SDL_RenderGeometry(renderer, nullptr, vertices, num_vertices, nullptr, 0);
            // } else {
            // const int  num_lines = shape.closed ? static_cast<int>(shape.vertices.size()) + 1 : static_cast<int>(shape.vertices.size());
            // SDL_FPoint vertices[num_lines];
            // for (size_t i = 0; i < shape.vertices.size(); ++i) {
            //     vertices[i].x = shape.vertices[i].position.x;
            //     vertices[i].y = shape.vertices[i].position.y;
            // }
            // if (shape.closed) {
            //     vertices[num_lines - 1].x = shape.vertices.front().position.x;
            //     vertices[num_lines - 1].y = shape.vertices.front().position.y;
            // }
            // const glm::vec4 c = shape.vertices.front().color;
            // SDL_SetRenderDrawColorFloat(renderer, c.r, c.g, c.b, c.a);
            // SDL_RenderLines(renderer, vertices, num_lines);
            // }
        }

        void set_shader_program(PShader* shader, ShaderProgramType shader_role) override {}

    private:
        void process_shapes_submission_order(std::vector<UShape>& processed_shapes) {
            if (shapes.empty() || graphics == nullptr) { return; }

            for (auto& s: shapes) {
                /* stroke shapes */
                // NOTE 'stroke shapes' are required to either be converted to TRIANGLES
                //      and handled as filled shapes ( e.g triangulated outlines or point sprite point )
                //      or to convert non-stroke shape modes ( e.g QUADS or TRIANGLES ) to either POINTS, LINES, LINE_STRIP, LINE_LOOP modes.
                if (!s.filled) {
                    if (s.mode == POINTS) {
                        /* point shapes */
                        // process_point_shape_submission_order(processed_shapes, s);
                        processed_shapes.push_back(std::move(s));
                    } else {
                        /* all other unfilled shapes */
                        // process_stroke_shapes_submission_order(processed_shapes, s);
                        process_stroke_shape_for_native(processed_shapes, s);
                    }
                    // NOTE `continue` prevents shapes that were converted to filled triangles
                    //       from being added again as a filled shape.
                    continue;
                }
                /* fill shapes */
                // NOTE 'fill shapes' are required to be converted to either TRIANGLES, TRIANGLE_STRIP, or TRIANGLE_FAN shape modes.
                if (s.filled) {
                    // TODO @maybe move this to PGraphics
                    // OPTIMIZE also make use of other native modes like TRIANGLE_FAN and TRIANGLE_STRIP
                    /* convert all filled shapes to triangles */
                    graphics->convert_fill_shape_to_triangles(s);
                    if (s.vertex_buffer == nullptr) {
                        if (s.mode != TRIANGLES) {
                            warning_in_function_once("shape mode should be of type TRIANGLES. this should never happen ...");
                        }
                    }
                    if (graphics->get_triangle_emitter_callback() != nullptr) { graphics->emit_shape_fill_triangles(s); }
                    processed_shapes.push_back(std::move(s));
                }
            }
        }

        static void convert_stroke_shape_for_native(UShape& stroke_shape) {
            // NOTE exact copy of the implementation in PGraphicsOpenGL3D.cpp

            // NOTE convert all shapes here that have no native OpenGL mode to:
            //      - LINES           -> GL_LINES
            //      - LINE_STRIP      -> GL_LINE_STRIPS
            //      - LINE_LOOP       -> GL_LINE_LOOP
            //      convert the following shapes to conform with one of the 3 native modes ( RESTART is for future implementation of indexed mode ):
            //      - LINES           -> GL_LINES
            //      - LINE_STRIP      -> GL_LINE_STRIPS
            //      - LINE_LOOP       -> GL_LINE_LOOP
            //      - TRIANGLES       -> GL_LINE_LOOP + RESTART
            //      - TRIANGLE_STRIP  -> GL_LINE_STRIPS + RESTART
            //      - TRIANGLE_FAN    -> GL_LINE_LOOP + RESTART
            //      - QUADS           -> GL_LINE_LOOP + RESTART
            //      - QUAD_STRIP      -> GL_LINE_STRIPS + RESTART
            //      - POLYGON(OPEN)   -> GL_LINE_STRIPS
            //      - POLYGON(CLOSED) -> GL_LINE_LOOP

            if (stroke_shape.mode == LINES ||
                stroke_shape.mode == LINE_STRIP ||
                stroke_shape.mode == LINE_LOOP) {
                return;
            }

            const auto&  v = stroke_shape.vertices;
            const size_t n = v.size();

            // helper to append one line segment (two vertices).
            std::vector<Vertex> out;
            out.reserve(n * 2); // rough upper bound for typical cases
            auto add_segment = [&](const size_t i, const size_t j) {
                if (i < n && j < n) {
                    out.push_back(v[i]);
                    out.push_back(v[j]);
                }
            };

            switch (stroke_shape.mode) {
                case TRIANGLES: {
                    const size_t m = (n / 3) * 3;
                    for (size_t i = 0; i + 2 < m; i += 3) {
                        const size_t a = i, b = i + 1, c = i + 2;
                        add_segment(a, b);
                        add_segment(b, c);
                        add_segment(c, a);
                    }
                    stroke_shape.vertices = std::move(out);
                    stroke_shape.mode     = LINES; // TODO better use `draw_as` property
                    stroke_shape.closed   = false;
                    stroke_shape.filled   = false;
                    break;
                }
                case TRIANGLE_STRIP: {
                    if (n >= 3) {
                        for (size_t k = 2; k < n; ++k) {
                            const size_t a = k - 2, b = k - 1, c = k;
                            add_segment(a, b);
                            add_segment(b, c);
                            add_segment(c, a);
                        }
                    }
                    stroke_shape.vertices = std::move(out);
                    stroke_shape.mode     = LINES; // TODO better use `draw_as` property
                    stroke_shape.closed   = false;
                    stroke_shape.filled   = false;
                    break;
                }
                case TRIANGLE_FAN: {
                    if (n >= 3) {
                        constexpr size_t center = 0;
                        for (size_t i = 1; i + 1 < n; ++i) {
                            const size_t a = center, b = i, c = i + 1;
                            add_segment(a, b);
                            add_segment(b, c);
                            add_segment(c, a);
                        }
                    }
                    stroke_shape.vertices = std::move(out);
                    stroke_shape.mode     = LINES; // TODO better use `draw_as` property
                    stroke_shape.closed   = false;
                    stroke_shape.filled   = false;
                    break;
                }
                case QUADS: {
                    const size_t q = (n / 4) * 4;
                    for (size_t i = 0; i + 3 < q; i += 4) {
                        const size_t a = i, b = i + 1, c = i + 2, d = i + 3;
                        add_segment(a, b);
                        add_segment(b, c);
                        add_segment(c, d);
                        add_segment(d, a);
                    }
                    stroke_shape.vertices = std::move(out);
                    stroke_shape.mode     = LINES; // TODO better use `draw_as` property
                    stroke_shape.closed   = false;
                    stroke_shape.filled   = false;
                    break;
                }
                case QUAD_STRIP: {
                    // Each quad is (i,i+1,i+2,i+3) for i += 2
                    for (size_t i = 0; i + 3 < n; i += 2) {
                        const size_t a = i, b = i + 1, c = i + 2, d = i + 3;
                        add_segment(a, b);
                        add_segment(b, d);
                        add_segment(d, c);
                        add_segment(c, a);
                    }
                    stroke_shape.vertices = std::move(out);
                    stroke_shape.mode     = LINES; // TODO better use `draw_as` property
                    stroke_shape.closed   = false;
                    stroke_shape.filled   = false;
                    break;
                }
                case POLYGON:
                default: {
                    // Map directly to native line topology based on `closed`.
                    stroke_shape.mode   = stroke_shape.closed ? LINE_LOOP : LINE_STRIP; // TODO better use `draw_as` property
                    stroke_shape.filled = false;
                    // vertices stay as-is
                    break;
                }
            }
        }

        static void process_stroke_shape_for_native(std::vector<UShape>& processed_shape_batch, UShape& stroke_shape) {
            // NOTE exact copy of the implementation in PGraphicsOpenGL3D.cpp

            if (stroke_shape.mode == LINES ||
                stroke_shape.mode == LINE_STRIP ||
                stroke_shape.mode == LINE_LOOP) {
            } else if (stroke_shape.mode == POINTS) {
                // NOTE that POINTS are handled separately
                warning_in_function_once("POINTS should not to be handled here ... this should never happen.");
            } else {
                switch (stroke_shape.mode) {
                    case LINES:
                    case LINE_STRIP:
                    case LINE_LOOP:
                        break;
                    case TRIANGLES:
                    case TRIANGLE_STRIP:
                    case TRIANGLE_FAN:
                    case QUADS:
                    case QUAD_STRIP:
                        convert_stroke_shape_for_native(stroke_shape); // NOTE this converts one of the above shapes to a *renderable* native shape
                    case POLYGON:
                    default:
                        stroke_shape.mode = stroke_shape.closed ? LINE_LOOP : LINE_STRIP; // TODO better use `draw_as` property
                }
            }
            processed_shape_batch.push_back(std::move(stroke_shape));
        }

        void render_shape(const UShape& shape) const {
            // NOTE 'render_shape' handles:
            //      - transparency + depth testing (writing?)
            //      - shader program usage
            //      - shader uniforms update
            //      - texture binding
            //      - vertex buffer binding and drawing

            // ReSharper disable once CppDFAUnreachableCode
            if (graphics == nullptr) { return; }

            if (shape.mode == TRIANGLES) {
                const uint32_t num_vertices = static_cast<uint32_t>(shape.vertices.size());
                SDL_Vertex     vertices[shape.vertices.size()];
                console_once("triangle shape rendering: ", num_vertices);
                for (size_t i = 0; i < shape.vertices.size(); ++i) {
                    // TODO maybe apply 3D transformations here as well
                    if (apply_model_transformations) {
                        const glm::vec4 pos = shape.model_matrix * glm::vec4(
                                                                       shape.vertices[i].position.x,
                                                                       shape.vertices[i].position.y,
                                                                       0.0f, 1.0f);
                        vertices[i].position.x = pos.x;
                        vertices[i].position.y = pos.y;
                    } else {
                        vertices[i].position.x = shape.vertices[i].position.x;
                        vertices[i].position.y = shape.vertices[i].position.y;
                    }
                    vertices[i].color.r     = shape.vertices[i].color.r;
                    vertices[i].color.g     = shape.vertices[i].color.g;
                    vertices[i].color.b     = shape.vertices[i].color.b;
                    vertices[i].color.a     = shape.vertices[i].color.a;
                    vertices[i].tex_coord.x = shape.vertices[i].tex_coord.x;
                    vertices[i].tex_coord.y = shape.vertices[i].tex_coord.y;
                }
                SDL_Texture* texture = nullptr;
                if (shape.texture_id != TEXTURE_NONE) {
                    texture = texture_cache->get(shape.texture_id);
                }
                SDL_RenderGeometry(renderer, texture, vertices, num_vertices, nullptr, 0);
            } else if (shape.mode == LINES ||
                       shape.mode == LINE_STRIP ||
                       shape.mode == LINE_LOOP) {
                const int  num_vertices = shape.closed ? static_cast<int>(shape.vertices.size()) + 1 : static_cast<int>(shape.vertices.size());
                SDL_FPoint vertices[num_vertices];
                for (size_t i = 0; i < shape.vertices.size(); ++i) {
                    vertices[i].x = shape.vertices[i].position.x;
                    vertices[i].y = shape.vertices[i].position.y;
                }
                if (shape.closed) {
                    vertices[num_vertices - 1].x = shape.vertices.front().position.x;
                    vertices[num_vertices - 1].y = shape.vertices.front().position.y;
                }
                const glm::vec4 c = shape.vertices.front().color;
                SDL_SetRenderDrawColorFloat(renderer, c.r, c.g, c.b, c.a);
                SDL_RenderLines(renderer, vertices, num_vertices);
            } else if (shape.mode == POINTS) {
                const uint32_t num_points = static_cast<uint32_t>(shape.vertices.size());
                SDL_FPoint     points[shape.vertices.size()];
                for (size_t i = 0; i < shape.vertices.size(); ++i) {
                    points[i].x = shape.vertices[i].position.x;
                    points[i].y = shape.vertices[i].position.y;
                }
                const glm::vec4 c = shape.vertices.front().color;
                SDL_SetRenderDrawColorFloat(renderer, c.r, c.g, c.b, c.a);
                SDL_RenderPoints(renderer, points, num_points);
            } else {
                warning_in_function_once("unsupported shape mode: ", shape.mode);
                return;
            }
        }

        void prepare_next_flush_frame() {
            const size_t current_size = shapes.size();
            shapes.clear();
            shapes.reserve(current_size);
            frame_total_shapes_count = 0;
        }
    };
} // namespace umfeld