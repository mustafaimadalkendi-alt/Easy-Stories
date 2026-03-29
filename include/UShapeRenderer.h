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

#include <sstream>
#include <string>
#include <vector>
#include <glm/glm.hpp>

#include "UmfeldConstants.h"
#include "Vertex.h"
#include "UShape.h"
#include "PGraphics.h"

namespace umfeld {
    class PShader;

    class UShapeRenderer {
    public:
        /**
         * draw all submitted shapes. `flush()` must be called at the end of each frame
         * and by default does so automatically. this behavior can be controlled with
         * `PGraphics::setAutoFlushShapes()`.
         *
         * 1. at end of a frame
         * 2. before view or projection matrix are changed ( e.g in `camera()` )
         * 3. before downloading pixels from GPU
         * 4. before calls to `background()` ( or at least clear shape buffer )
         * 5. before changing render modes
         *
         * @param view_matrix
         * @param projection_matrix
         */
        virtual void flush(const glm::mat4& view_matrix, const glm::mat4& projection_matrix)       = 0;
        virtual ~UShapeRenderer()                                                                  = default;
        virtual void            init(PGraphics* g, const std::vector<PShader*>& shader_programs)   = 0; // NOTE init shaders + buffers
        virtual void            submit_shape(UShape& shape)                                        = 0;
        virtual void            set_shader_program(PShader* shader, ShaderProgramType shader_role) = 0;
        virtual void            begin_frame() {}
        virtual FrameStatistics get_frame_statistics() const { return {}; }
        virtual bool            supports_instanced_rendering() const { return false; }

        /**
         * Decomposes a stroke shape into native line/point modes (LINES, LINE_STRIP, LINE_LOOP).
         * Shapes that already use a native mode are left unchanged.
         * Other modes (TRIANGLES, QUADS, etc.) are decomposed into isolated line segments (LINES mode).
         */
        static void convert_stroke_shape_for_native(UShape& stroke_shape) {
            if (stroke_shape.mode == LINES ||
                stroke_shape.mode == LINE_STRIP ||
                stroke_shape.mode == LINE_LOOP) {
                return;
            }

            const auto&  v = stroke_shape.vertices;
            const size_t n = v.size();

            std::vector<Vertex> out;
            out.reserve(n * 2);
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
                        add_segment(i, i + 1);
                        add_segment(i + 1, i + 2);
                        add_segment(i + 2, i);
                    }
                    break;
                }
                case TRIANGLE_STRIP: {
                    if (n >= 3) {
                        for (size_t k = 2; k < n; ++k) {
                            add_segment(k - 2, k - 1);
                            add_segment(k - 1, k);
                            add_segment(k, k - 2);
                        }
                    }
                    break;
                }
                case TRIANGLE_FAN: {
                    if (n >= 3) {
                        for (size_t i = 1; i + 1 < n; ++i) {
                            add_segment(0, i);
                            add_segment(i, i + 1);
                            add_segment(i + 1, 0);
                        }
                    }
                    break;
                }
                case QUADS: {
                    const size_t q = (n / 4) * 4;
                    for (size_t i = 0; i + 3 < q; i += 4) {
                        add_segment(i, i + 1);
                        add_segment(i + 1, i + 2);
                        add_segment(i + 2, i + 3);
                        add_segment(i + 3, i);
                    }
                    break;
                }
                case QUAD_STRIP: {
                    for (size_t i = 0; i + 3 < n; i += 2) {
                        add_segment(i, i + 1);
                        add_segment(i + 1, i + 3);
                        add_segment(i + 3, i + 2);
                        add_segment(i + 2, i);
                    }
                    break;
                }
                case POLYGON:
                default: {
                    stroke_shape.mode   = stroke_shape.closed ? LINE_LOOP : LINE_STRIP;
                    stroke_shape.filled = false;
                    return;
                }
            }

            stroke_shape.vertices = std::move(out);
            stroke_shape.mode     = LINES;
            stroke_shape.closed   = false;
            stroke_shape.filled   = false;
        }

    protected:
        PGraphics*            graphics{nullptr};
        std::vector<PShader*> default_shader_programs;
    };
} // namespace umfeld