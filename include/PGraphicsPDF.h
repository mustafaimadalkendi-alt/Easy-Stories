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

#ifndef DISABLE_PDF

#include <cairo/cairo.h>
#include <cairo/cairo-pdf.h>
#include <glm/glm.hpp>
#include <string>
#include <vector>
#include <algorithm>

#include "PGraphics.h"
#include "UShapeRenderer.h"
#include "Vertex.h"
#include "PFont.h"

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
                    graphics->convert_stroke_shape_to_line_strip(shape, stroke_shapes);
                    for (auto& s: stroke_shapes) {
                        graphics->emit_shape_stroke_line_strip(s);
                    }
                }
            }
            shapes.clear();
        }

        void set_shader_program(PShader* shader, ShaderProgramType shader_role) override {}
    };

    class PGraphicsPDF final : public PGraphics {
        cairo_surface_t*   surface{nullptr};
        cairo_t*           cr{nullptr};
        std::string        filename;
        bool               is_drawing{false};
        UShapeRendererPDF* pdf_renderer{nullptr};

    public:
        explicit PGraphicsPDF(const std::string& filename) : PGraphics(true),
                                                             filename(filename) {
            pdf_renderer = new UShapeRendererPDF();
            pdf_renderer->init(this, {});
            this->shape_renderer = pdf_renderer;
        }

        ~PGraphicsPDF() override {
            if (is_drawing) {
                endDraw();
            }
            cleanup_cairo();
            delete pdf_renderer;
        }

        void init(uint32_t* pixels, const int width, const int height) override {
            this->width  = static_cast<int>(width);
            this->height = static_cast<int>(height);
            console("PGraphicsPDF initialized with size: ", width, "x", height, " filename: ", filename);
        }

        void beginDraw() override {
            if (is_drawing) {
                warning("PGraphicsPDF::beginDraw() called while already drawing");
                return;
            }
            cleanup_cairo();
            surface    = cairo_pdf_surface_create(filename.c_str(), width, height);
            cr         = cairo_create(surface);
            is_drawing = true;

            // Initialize matrices for proper rendering
            reset_mvp_matrices();
        }

        void flush() override {
            if (shape_renderer != nullptr) {
                shape_renderer->flush(view_matrix, projection_matrix);
            }
        }

        void endDraw() override {
            if (!is_drawing) {
                warning("PGraphicsPDF::endDraw() called without beginDraw()");
                return;
            }
            flush();
            cairo_show_page(cr);
            is_drawing = false;
            cleanup_cairo();
            console("PDF saved: ", filename);
        }

        void background_f(const float r, const float g, const float b, const float a = 1.0f) override {
            if (!is_drawing || cr == nullptr) {
                return;
            }
            cairo_save(cr);
            cairo_set_source_rgba(cr, r, g, b, a);
            cairo_paint(cr);
            cairo_restore(cr);
        }

        void emit_shape_fill_triangles(const UShape& shape) override {
            if (!is_drawing || cr == nullptr) {
                return;
            }

            const auto& vertices          = shape.vertices;
            const bool  has_custom_colors = true; // All vertices have colors in Umfeld

            for (size_t i = 0; i + 2 < vertices.size(); i += 3) {
                const Vertex& v0 = vertices[i];
                const Vertex& v1 = vertices[i + 1];
                const Vertex& v2 = vertices[i + 2];

                // Apply model matrix and project to 2D screen space
                glm::vec4 p0_world = shape.model_matrix * v0.position;
                glm::vec4 p1_world = shape.model_matrix * v1.position;
                glm::vec4 p2_world = shape.model_matrix * v2.position;

                const glm::vec2 p0 = project_to_screen(p0_world);
                const glm::vec2 p1 = project_to_screen(p1_world);
                const glm::vec2 p2 = project_to_screen(p2_world);

                if (has_custom_colors) {
                    cairo_set_source_rgba(cr, v0.color.r, v0.color.g, v0.color.b, v0.color.a);
                } else {
                    cairo_set_source_rgba(cr, color_fill.r, color_fill.g, color_fill.b, color_fill.a);
                }

                cairo_new_path(cr);
                cairo_move_to(cr, p0.x, p0.y);
                cairo_line_to(cr, p1.x, p1.y);
                cairo_line_to(cr, p2.x, p2.y);
                cairo_close_path(cr);
                cairo_fill(cr);
            }
        }

        void emit_shape_stroke_line_strip(const UShape& shape) override {
            if (!is_drawing || cr == nullptr) {
                return;
            }

            const auto& vertices = shape.vertices;
            if (vertices.size() < 2) {
                return;
            }

            cairo_set_line_width(cr, shape.stroke.stroke_weight);
            cairo_set_line_cap(cr, get_cairo_line_cap());
            cairo_set_line_join(cr, get_cairo_line_join());

            cairo_new_path(cr);
            for (size_t i = 0; i < vertices.size(); ++i) {
                const Vertex&   v         = vertices[i];
                glm::vec4       pos_world = shape.model_matrix * v.position;
                const glm::vec2 pos       = project_to_screen(pos_world);
                if (i == 0) {
                    cairo_move_to(cr, pos.x, pos.y);
                } else {
                    cairo_line_to(cr, pos.x, pos.y);
                }
            }

            if (shape.closed) {
                cairo_close_path(cr);
            }

            // For now, we use the color of the first vertex or global stroke color
            // Cairo doesn't support per-vertex colors on a single stroke path easily
            cairo_set_source_rgba(cr, vertices[0].color.r, vertices[0].color.g, vertices[0].color.b, vertices[0].color.a);
            cairo_stroke(cr);
        }

        void emit_shape_stroke_points(const UShape& shape, float point_size) override {
            if (!is_drawing || cr == nullptr) {
                return;
            }

            const auto& vertices = shape.vertices;

            for (const auto& vertex: vertices) {
                glm::vec4       pos_world = shape.model_matrix * vertex.position;
                const glm::vec2 pos       = project_to_screen(pos_world);
                cairo_set_source_rgba(cr, vertex.color.r, vertex.color.g, vertex.color.b, vertex.color.a);
                cairo_arc(cr, pos.x, pos.y, point_size * 0.5f, 0, 2 * M_PI);
                cairo_fill(cr);
            }
        }

        void reset_mvp_matrices() override {
            // Set up orthographic projection for 2D
            projection_matrix = glm::ortho(0.0f, width, height, 0.0f, -depth_range, depth_range);
            view_matrix       = glm::mat4(1.0f);
            model_matrix      = glm::mat4(1.0f);
        }

        void restore_mvp_matrices() override {
            // Not needed for PDF renderer
        }

        // Override text rendering to use PFont outlines and draw vector shapes into the PDF
        void text(const char* value, const float x, const float y, const float z = 0.0f) override {
            console_in_function("Drawing text: ", value, " at (", x, ", ", y, ", ", z, ") ... ");
            if (!is_drawing) {
                error_in_function("called outside of beginDraw()/endDraw() block");
                return;
            }
            if (cr == nullptr) {
                error_in_function("cairo context not initialized");
                return;
            }
            if (current_font == nullptr) {
                error_in_function("current_font not initialized");
                return;
            }

            std::vector<std::vector<glm::vec2>> outlines;
            current_font->outline(value, outlines);
            if (outlines.empty()) {
                return;
            }

            // compute bounding box of outlines
            float minx = std::numeric_limits<float>::infinity();
            float miny = std::numeric_limits<float>::infinity();
            float maxx = -std::numeric_limits<float>::infinity();
            float maxy = -std::numeric_limits<float>::infinity();
            for (const auto& contour: outlines) {
                for (const auto& p: contour) {
                    minx = std::min(minx, p.x);
                    miny = std::min(miny, p.y);
                    maxx = std::max(maxx, p.x);
                    maxy = std::max(maxy, p.y);
                }
            }

            // compute alignment offsets (basic emulation of PFont::draw alignment behavior)
            float x_offset = 0.0f;
            switch (current_font->get_text_align_x()) {
                case CENTER: x_offset = -((minx + maxx) * 0.5f); break;
                case RIGHT: x_offset = -maxx; break;
                case LEFT:
                default: x_offset = -minx; break;
            }

            float y_offset = 0.0f;
            switch (current_font->get_text_align_y()) {
                case TOP: y_offset = -miny; break;
                case CENTER: y_offset = -((miny + maxy) * 0.5f); break;
                case BOTTOM: y_offset = -maxy; break;
                case BASELINE:
                default: y_offset = 0.0f; break;
            }

            // Build a model matrix: start with current model_matrix then translate by (x,y,z)
            glm::mat4 text_model = model_matrix;
            text_model           = glm::translate(text_model, glm::vec3(x + x_offset, y + y_offset, z));

            // Build a single Cairo path containing all contours so we can use EVEN_ODD fill rule
            cairo_new_path(cr);
            for (const auto& contour: outlines) {
                if (contour.empty()) {
                    continue;
                }
                bool first = true;
                for (const auto& p: contour) {
                    glm::vec4 world  = text_model * glm::vec4(p.x, p.y, 0.0f, 1.0f);
                    glm::vec2 screen = project_to_screen(world);
                    if (first) {
                        cairo_move_to(cr, screen.x, screen.y);
                        first = false;
                    } else {
                        cairo_line_to(cr, screen.x, screen.y);
                    }
                }
                cairo_close_path(cr);
            }

            // Use even-odd rule so inner contours (holes) are subtracted
            cairo_set_fill_rule(cr, CAIRO_FILL_RULE_EVEN_ODD);

            // determinefill and stroke
            const bool do_fill   = color_fill.active && color_fill.a > 0.0f;
            const bool do_stroke = current_stroke_state.stroke_weight > 0.0f &&
                                   color_stroke.active &&
                                   color_stroke.a > 0.0f;

            // If both fill and stroke are requested, use fill_preserve so we can stroke the same path.
            if (do_fill && do_stroke) {
                cairo_set_source_rgba(cr, color_fill.r, color_fill.g, color_fill.b, color_fill.a);
                cairo_fill_preserve(cr);

                cairo_set_line_width(cr, current_stroke_state.stroke_weight);
                cairo_set_line_cap(cr, get_cairo_line_cap());
                cairo_set_line_join(cr, get_cairo_line_join());
                cairo_set_source_rgba(cr, color_stroke.r, color_stroke.g, color_stroke.b, color_stroke.a);
                cairo_stroke(cr);
            } else if (do_fill) {
                cairo_set_source_rgba(cr, color_fill.r, color_fill.g, color_fill.b, color_fill.a);
                cairo_fill(cr);
            } else if (do_stroke) {
                cairo_set_line_width(cr, current_stroke_state.stroke_weight);
                cairo_set_line_cap(cr, get_cairo_line_cap());
                cairo_set_line_join(cr, get_cairo_line_join());
                cairo_set_source_rgba(cr, color_stroke.r, color_stroke.g, color_stroke.b, color_stroke.a);
                cairo_stroke(cr);
            }
        }

    private:
        void cleanup_cairo() {
            if (cr != nullptr) {
                cairo_destroy(cr);
                cr = nullptr;
            }
            if (surface != nullptr) {
                cairo_surface_destroy(surface);
                surface = nullptr;
            }
        }

        glm::vec2 project_to_screen(const glm::vec4& point_world) const {
            // Apply view and projection matrices
            const glm::vec4 point_clip = projection_matrix * view_matrix * point_world;

            // Perform perspective divide (for both ortho and perspective)
            const glm::vec3 ndc = glm::vec3(point_clip) / point_clip.w;

            // Transform from NDC [-1,1] to screen space [0, width/height]
            return glm::vec2((ndc.x + 1.0f) * 0.5f * width,
                             (1.0f - ndc.y) * 0.5f * height);
        }

        cairo_line_cap_t get_cairo_line_cap() const {
            switch (current_stroke_state.stroke_cap_mode) {
                case ROUND:
                    return CAIRO_LINE_CAP_ROUND;
                case PROJECT:
                    return CAIRO_LINE_CAP_SQUARE;
                case SQUARE:
                default:
                    return CAIRO_LINE_CAP_BUTT;
            }
        }

        cairo_line_join_t get_cairo_line_join() const {
            switch (current_stroke_state.stroke_join_mode) {
                case ROUND:
                    return CAIRO_LINE_JOIN_ROUND;
                case BEVEL_FAST:
                case BEVEL:
                    return CAIRO_LINE_JOIN_BEVEL;
                case MITER:
                default:
                    return CAIRO_LINE_JOIN_MITER;
            }
        }
    };
} // namespace umfeld

#endif // DISABLE_PDF
