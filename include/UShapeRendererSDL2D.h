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
        glm::mat4           current_view_matrix{1.0f};
        glm::mat4           current_projection_matrix{1.0f};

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
        static constexpr size_t INITIAL_BUFFER_SIZE = 64; // Reasonable initial allocation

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
            current_view_matrix       = view_matrix;
            current_projection_matrix = projection_matrix;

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
            for (auto& shape: processed_shapes) {
                render_shape(shape);
            }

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

        static void process_stroke_shape_for_native(std::vector<UShape>& processed_shape_batch, UShape& stroke_shape) {
            switch (stroke_shape.mode) {
                case LINES:
                case LINE_STRIP:
                case LINE_LOOP:
                    // already a native renderable mode — no conversion needed
                    break;
                case POINTS:
                    warning_in_function_once("POINTS should not be handled here ... this should never happen.");
                    break;
                case TRIANGLES:
                case TRIANGLE_STRIP:
                case TRIANGLE_FAN:
                case QUADS:
                case QUAD_STRIP:
                    UShapeRenderer::convert_stroke_shape_for_native(stroke_shape);
                    break;
                case POLYGON:
                default:
                    stroke_shape.mode   = stroke_shape.closed ? LINE_LOOP : LINE_STRIP;
                    stroke_shape.filled = false;
                    break;
            }
            processed_shape_batch.push_back(std::move(stroke_shape));
        }

        /**
         * Transform a vertex position through the full MVP pipeline with perspective divide,
         * mapping to SDL2D screen coordinates.
         *
         * The projection matrix stored in PGraphics already has Y flipped (projection[1][1] *= -1)
         * so the NDC → screen mapping is:
         *   screen_x = (ndc_x + 1) * 0.5 * width
         *   screen_y = (1 - ndc_y) * 0.5 * height   ← note the Y inversion for screen space
         */
        void transform_vertex(const glm::mat4& mvp, const float vx, const float vy, const float vz, float& screen_x, float& screen_y) const {
            const glm::vec4 clip = mvp * glm::vec4(vx, vy, vz, 1.0f);
            if (clip.w != 0.0f) {
                const float inv_w = 1.0f / clip.w;
                screen_x          = (clip.x * inv_w * 0.5f + 0.5f) * graphics->width;
                screen_y          = (1.0f - (clip.y * inv_w * 0.5f + 0.5f)) * graphics->height;
            } else {
                screen_x = vx;
                screen_y = vy;
            }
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

            const glm::mat4 mvp = current_projection_matrix * current_view_matrix * shape.model_matrix;

            if (shape.mode == TRIANGLES) {
                const size_t num_vertices = shape.vertices.size();
                if (num_vertices == 0) { return; }

                // Use reusable buffer to avoid per-shape heap allocations
                render_vertices.resize(num_vertices);
                for (size_t i = 0; i < num_vertices; ++i) {
                    if (apply_model_transformations) {
                        transform_vertex(mvp,
                                         shape.vertices[i].position.x,
                                         shape.vertices[i].position.y,
                                         shape.vertices[i].position.z,
                                         render_vertices[i].position.x,
                                         render_vertices[i].position.y);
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
            } else if (shape.mode == LINES) {
                // LINES: isolated pairs v0→v1, v2→v3, … (NOT a connected strip)
                // NOTE SDL has no per-vertex color for lines; each segment uses its first vertex's color
                const size_t num_vertices = shape.vertices.size();
                for (size_t i = 0; i + 1 < num_vertices; i += 2) {
                    float x0, y0, x1, y1;
                    if (apply_model_transformations) {
                        transform_vertex(mvp, shape.vertices[i].position.x, shape.vertices[i].position.y, shape.vertices[i].position.z, x0, y0);
                        transform_vertex(mvp, shape.vertices[i + 1].position.x, shape.vertices[i + 1].position.y, shape.vertices[i + 1].position.z, x1, y1);
                    } else {
                        x0 = shape.vertices[i].position.x;
                        y0 = shape.vertices[i].position.y;
                        x1 = shape.vertices[i + 1].position.x;
                        y1 = shape.vertices[i + 1].position.y;
                    }
                    const glm::vec4 c = shape.vertices[i].color;
                    SDL_SetRenderDrawColorFloat(renderer, c.r, c.g, c.b, c.a);
                    SDL_RenderLine(renderer, x0, y0, x1, y1);
                }
            } else if (shape.mode == LINE_STRIP ||
                       shape.mode == LINE_LOOP) {
                const size_t base_vertices = shape.vertices.size();
                if (base_vertices == 0) { return; }

                const size_t num_vertices = shape.closed ? base_vertices + 1 : base_vertices;
                // Use reusable buffer to avoid per-shape heap allocations
                render_points.resize(num_vertices);
                for (size_t i = 0; i < base_vertices; ++i) {
                    if (apply_model_transformations) {
                        transform_vertex(mvp, shape.vertices[i].position.x, shape.vertices[i].position.y, shape.vertices[i].position.z,
                                         render_points[i].x, render_points[i].y);
                    } else {
                        render_points[i].x = shape.vertices[i].position.x;
                        render_points[i].y = shape.vertices[i].position.y;
                    }
                }
                if (shape.closed) {
                    render_points[num_vertices - 1] = render_points[0];
                }
                // NOTE SDL_RenderLines uses a uniform color — per-vertex coloring is not supported
                const glm::vec4 c = shape.vertices.front().color;
                SDL_SetRenderDrawColorFloat(renderer, c.r, c.g, c.b, c.a);
                SDL_RenderLines(renderer, render_points.data(), static_cast<int>(num_vertices));
            } else if (shape.mode == POINTS) {
                const size_t num_points = shape.vertices.size();
                if (num_points == 0) { return; }

                // Use reusable buffer to avoid per-shape heap allocations
                render_points.resize(num_points);
                for (size_t i = 0; i < num_points; ++i) {
                    if (apply_model_transformations) {
                        transform_vertex(mvp, shape.vertices[i].position.x, shape.vertices[i].position.y, shape.vertices[i].position.z,
                                         render_points[i].x, render_points[i].y);
                    } else {
                        render_points[i].x = shape.vertices[i].position.x;
                        render_points[i].y = shape.vertices[i].position.y;
                    }
                }
                // NOTE SDL_RenderPoints uses a uniform color — per-vertex coloring is not supported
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