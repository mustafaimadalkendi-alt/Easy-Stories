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

#include <algorithm>
#include <SDL3/SDL.h>

#include "UShapeRenderer.h"
#include "PGraphicsSDL2D.h"
#include "SDL2DTextureCache.h"

namespace umfeld {
    class UShapeRendererSDL2D : public UShapeRenderer {
        SDL_Renderer*       renderer{nullptr};
        SDL2DTextureCache*  texture_cache{nullptr};
        std::vector<UShape> shapes;
        std::vector<UShape> processed_shapes; // Reusable buffer to avoid per-frame allocations
        uint32_t            frame_total_shapes_count{0};
        bool                apply_model_transformations{true};

        // Reusable render buffers to avoid per-shape heap allocations
        mutable std::vector<SDL_Vertex> render_vertices;
        mutable std::vector<SDL_FPoint> render_points;

        // Memory management constants for constrained systems
#ifdef SYSTEM_PSP
        static constexpr size_t MAX_SHAPES_PER_FRAME    = 256;  // Reduced for PSP
        static constexpr size_t MAX_VERTICES_PER_SHAPE  = 1024; // Reduced for PSP
        static constexpr size_t BUFFER_SHRINK_THRESHOLD = 512;  // More aggressive shrinking
#else
        static constexpr size_t MAX_SHAPES_PER_FRAME    = 1024; // Limit to prevent runaway allocation
        static constexpr size_t MAX_VERTICES_PER_SHAPE  = 4096; // Limit vertex count per shape
        static constexpr size_t BUFFER_SHRINK_THRESHOLD = 4096; // Shrink if capacity exceeds this when underutilized
#endif
        static constexpr size_t INITIAL_BUFFER_SIZE     = 64;   // Reasonable initial allocation

    public:
        explicit UShapeRendererSDL2D(SDL_Renderer* renderer, SDL2DTextureCache* texture_cache) : renderer(renderer), texture_cache(texture_cache) {}

        ~UShapeRendererSDL2D() override {
            shapes.clear();
            processed_shapes.clear();
            render_vertices.clear();
            render_points.clear();
        }

        void init(PGraphics* g, const std::vector<PShader*>& shader_programs) override {
            if (g == nullptr) {
                return;
            }
            graphics = g;
#ifdef SYSTEM_PSP
            // On PSP, reserve a smaller but safe amount
            shapes.reserve(INITIAL_BUFFER_SIZE);
            processed_shapes.reserve(INITIAL_BUFFER_SIZE);
#else
            shapes.reserve(256);
            processed_shapes.reserve(256);
#endif
        }

        void flush(const glm::mat4& view_matrix, const glm::mat4& projection_matrix) override {
            if (shapes.empty() || graphics == nullptr) {
                prepare_next_flush_frame();
                return;
            }

            // NOTE only submission order rendering is supported in SDL2D backend ATM
            // Use member buffer to avoid per-frame heap allocation
            processed_shapes.clear();
            // Reserve to avoid reallocations during processing
            if (processed_shapes.capacity() < shapes.size()) {
                processed_shapes.reserve(shapes.size());
            }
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

            // Safety check: limit shapes per frame to prevent memory exhaustion
            if (frame_total_shapes_count >= MAX_SHAPES_PER_FRAME) {
                warning_in_function_once("max shapes per frame exceeded (", MAX_SHAPES_PER_FRAME, "), dropping shape");
                return;
            }

            // Safety check: limit vertices per shape to prevent excessive memory use
            if (shape.vertices.size() > MAX_VERTICES_PER_SHAPE) {
                warning_in_function_once("shape vertex count (", shape.vertices.size(), ") exceeds limit (", MAX_VERTICES_PER_SHAPE, "), truncating");
                shape.vertices.resize(MAX_VERTICES_PER_SHAPE);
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
                        break;
                    case POLYGON:
                    default:
                        stroke_shape.mode = stroke_shape.closed ? LINE_LOOP : LINE_STRIP; // TODO better use `draw_as` property
                        break;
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
                const size_t num_vertices = shape.vertices.size();
                if (num_vertices == 0) { return; }

                // Use reusable buffer to avoid per-shape heap allocations
                render_vertices.resize(num_vertices);
                for (size_t i = 0; i < num_vertices; ++i) {
                    // TODO maybe apply 3D transformations here as well
                    if (apply_model_transformations) {
                        const glm::vec4 pos = shape.model_matrix * glm::vec4(
                                                                       shape.vertices[i].position.x,
                                                                       shape.vertices[i].position.y,
                                                                       0.0f, 1.0f);
                        render_vertices[i].position.x = pos.x;
                        render_vertices[i].position.y = pos.y;
                    } else {
                        render_vertices[i].position.x = shape.vertices[i].position.x;
                        render_vertices[i].position.y = shape.vertices[i].position.y;
                    }
                    render_vertices[i].color.r     = shape.vertices[i].color.r;
                    render_vertices[i].color.g     = shape.vertices[i].color.g;
                    render_vertices[i].color.b     = shape.vertices[i].color.b;
                    render_vertices[i].color.a     = shape.vertices[i].color.a;
                    render_vertices[i].tex_coord.x = shape.vertices[i].tex_coord.x;
                    render_vertices[i].tex_coord.y = shape.vertices[i].tex_coord.y;
                }
                SDL_Texture* texture = nullptr;
                if (shape.texture_id != TEXTURE_NONE && texture_cache != nullptr) {
                    texture = texture_cache->get(shape.texture_id);
                }
                SDL_RenderGeometry(renderer, texture, render_vertices.data(), static_cast<int>(num_vertices), nullptr, 0);
            } else if (shape.mode == LINES ||
                       shape.mode == LINE_STRIP ||
                       shape.mode == LINE_LOOP) {
                const size_t base_vertices = shape.vertices.size();
                if (base_vertices == 0) { return; }

                const size_t num_vertices = shape.closed ? base_vertices + 1 : base_vertices;
                // Use reusable buffer to avoid per-shape heap allocations
                render_points.resize(num_vertices);
                for (size_t i = 0; i < base_vertices; ++i) {
                    render_points[i].x = shape.vertices[i].position.x;
                    render_points[i].y = shape.vertices[i].position.y;
                }
                if (shape.closed) {
                    render_points[num_vertices - 1].x = shape.vertices.front().position.x;
                    render_points[num_vertices - 1].y = shape.vertices.front().position.y;
                }
                const glm::vec4 c = shape.vertices.front().color;
                SDL_SetRenderDrawColorFloat(renderer, c.r, c.g, c.b, c.a);
                SDL_RenderLines(renderer, render_points.data(), static_cast<int>(num_vertices));
            } else if (shape.mode == POINTS) {
                const size_t num_points = shape.vertices.size();
                if (num_points == 0) { return; }

                // Use reusable buffer to avoid per-shape heap allocations
                render_points.resize(num_points);
                for (size_t i = 0; i < num_points; ++i) {
                    render_points[i].x = shape.vertices[i].position.x;
                    render_points[i].y = shape.vertices[i].position.y;
                }
                const glm::vec4 c = shape.vertices.front().color;
                SDL_SetRenderDrawColorFloat(renderer, c.r, c.g, c.b, c.a);
                SDL_RenderPoints(renderer, render_points.data(), static_cast<int>(num_points));
            } else {
                warning_in_function_once("unsupported shape mode: ", shape.mode);
                return;
            }
        }

        void prepare_next_flush_frame() {
            const size_t current_size = shapes.size();
            shapes.clear();

            // Memory management for constrained systems:
            // If buffers have grown excessively large relative to actual usage,
            // shrink them to prevent long-term memory creep
            if (shapes.capacity() > BUFFER_SHRINK_THRESHOLD && current_size < shapes.capacity() / 4) {
                shapes.shrink_to_fit();
                shapes.reserve(std::max(current_size * 2, INITIAL_BUFFER_SIZE));
            } else {
#ifdef SYSTEM_PSP
                // On PSP, we want to be even more aggressive if possible, but at least ensure we don't hold too much
                if (shapes.capacity() > MAX_SHAPES_PER_FRAME * 2) {
                    shapes.shrink_to_fit();
                    shapes.reserve(INITIAL_BUFFER_SIZE);
                }
#endif
                if (shapes.capacity() < current_size) {
                    shapes.reserve(current_size);
                }
            }

            // Also manage processed_shapes buffer
            if (processed_shapes.capacity() > BUFFER_SHRINK_THRESHOLD &&
                processed_shapes.size() < processed_shapes.capacity() / 4) {
                processed_shapes.shrink_to_fit();
            } else {
#ifdef SYSTEM_PSP
                if (processed_shapes.capacity() > MAX_SHAPES_PER_FRAME * 2) {
                    processed_shapes.shrink_to_fit();
                }
#endif
            }
            processed_shapes.clear();

            // Periodically shrink render buffers if they've grown too large
            if (render_vertices.capacity() > BUFFER_SHRINK_THRESHOLD &&
                render_vertices.size() < render_vertices.capacity() / 4) {
                render_vertices.shrink_to_fit();
            }
#ifdef SYSTEM_PSP
            else if (render_vertices.capacity() > MAX_VERTICES_PER_SHAPE * 2) {
                render_vertices.shrink_to_fit();
            }
#endif
            render_vertices.clear();

            if (render_points.capacity() > BUFFER_SHRINK_THRESHOLD &&
                render_points.size() < render_points.capacity() / 4) {
                render_points.shrink_to_fit();
            }
#ifdef SYSTEM_PSP
            else if (render_points.capacity() > MAX_VERTICES_PER_SHAPE * 2) {
                render_points.shrink_to_fit();
            }
#endif
            render_points.clear();

            frame_total_shapes_count = 0;
        }
    };
} // namespace umfeld