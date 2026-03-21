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

#include <fstream>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <string>
#include <vector>

#include "PGraphics.h"
#include "UShapeRendererOBJ.h"
#include "Vertex.h"

namespace umfeld {

    class PGraphicsOBJ final : public PGraphics {

        struct OBJFace {
            glm::vec3 p0, p1, p2;
            glm::vec3 n0, n1, n2;
            glm::vec4 c0, c1, c2;
        };

        struct OBJLine {
            glm::vec3 p0, p1;
            glm::vec4 color;
        };

        std::string        filename;
        bool               is_drawing{false};
        UShapeRendererOBJ* obj_renderer{nullptr};
        std::vector<OBJFace> faces;
        std::vector<OBJLine> lines;

    public:
        explicit PGraphicsOBJ(const std::string& filename) : PGraphics(false),
                                                             filename(filename) {
            obj_renderer = new UShapeRendererOBJ();
            obj_renderer->init(this, {});
            this->shape_renderer = obj_renderer;
            render_mode          = RENDER_MODE_IMMEDIATELY;
        }

        ~PGraphicsOBJ() override {
            if (is_drawing) {
                endDraw();
            }
            delete obj_renderer;
        }

        void init(uint32_t* pixels, const int width, const int height) override {
            this->width  = static_cast<float>(width);
            this->height = static_cast<float>(height);
        }

        void beginDraw() override {
            if (is_drawing) {
                warning("PGraphicsOBJ::beginDraw() called while already drawing");
                return;
            }
            faces.clear();
            lines.clear();
            is_drawing = true;

            PGraphics::beginDraw();
        }

        void endDraw() override {
            if (!is_drawing) {
                warning("PGraphicsOBJ::endDraw() called without beginDraw()");
                return;
            }
            flush();
            write_obj();
            is_drawing = false;

            PGraphics::endDraw();
        }

        void emit_shape_fill_triangles(const UShape& shape) override {
            if (!is_drawing) {
                return;
            }

            const auto&    vertices      = shape.vertices;
            const glm::mat3 normal_matrix = glm::mat3(glm::transpose(glm::inverse(glm::mat3(shape.model_matrix))));

            for (size_t i = 0; i + 2 < vertices.size(); i += 3) {
                const Vertex& v0 = vertices[i];
                const Vertex& v1 = vertices[i + 1];
                const Vertex& v2 = vertices[i + 2];

                const glm::vec3 p0 = glm::vec3(shape.model_matrix * v0.position);
                const glm::vec3 p1 = glm::vec3(shape.model_matrix * v1.position);
                const glm::vec3 p2 = glm::vec3(shape.model_matrix * v2.position);

                const glm::vec3 raw_n0 = glm::vec3(v0.normal);
                const glm::vec3 raw_n1 = glm::vec3(v1.normal);
                const glm::vec3 raw_n2 = glm::vec3(v2.normal);

                const glm::vec3 n0 = glm::length(raw_n0) > 0.0f ? glm::normalize(normal_matrix * raw_n0) : raw_n0;
                const glm::vec3 n1 = glm::length(raw_n1) > 0.0f ? glm::normalize(normal_matrix * raw_n1) : raw_n1;
                const glm::vec3 n2 = glm::length(raw_n2) > 0.0f ? glm::normalize(normal_matrix * raw_n2) : raw_n2;

                faces.push_back({p0, p1, p2, n0, n1, n2, v0.color, v1.color, v2.color});
            }
        }

        void emit_shape_stroke_line_strip(const UShape& shape) override {
            if (!is_drawing) {
                return;
            }

            const auto& vertices = shape.vertices;
            if (vertices.size() < 2) {
                return;
            }

            for (size_t i = 0; i + 1 < vertices.size(); ++i) {
                const glm::vec3 p0 = glm::vec3(shape.model_matrix * vertices[i].position);
                const glm::vec3 p1 = glm::vec3(shape.model_matrix * vertices[i + 1].position);
                lines.push_back({p0, p1, vertices[i].color});
            }

            if (shape.closed && vertices.size() > 2) {
                const glm::vec3 p_last  = glm::vec3(shape.model_matrix * vertices.back().position);
                const glm::vec3 p_first = glm::vec3(shape.model_matrix * vertices.front().position);
                lines.push_back({p_last, p_first, vertices.back().color});
            }
        }

        void emit_shape_stroke_points(const UShape& shape, float point_size) override {
            if (!is_drawing) {
                return;
            }

            for (const auto& v: shape.vertices) {
                const glm::vec3 p = glm::vec3(shape.model_matrix * v.position);
                lines.push_back({p, p, v.color});
            }
        }

    private:
        void write_obj() const {
            std::ofstream file(filename);
            if (!file) {
                error("PGraphicsOBJ: unable to open file ", filename);
                return;
            }

            file << "# OBJ export from Umfeld\n";
            file << "# faces: " << faces.size() << " lines: " << lines.size() << "\n";

            // positions: face vertices first, then line vertices
            for (const auto& f: faces) {
                file << "v " << f.p0.x << " " << f.p0.y << " " << f.p0.z << " " << f.c0.r << " " << f.c0.g << " " << f.c0.b << "\n";
                file << "v " << f.p1.x << " " << f.p1.y << " " << f.p1.z << " " << f.c1.r << " " << f.c1.g << " " << f.c1.b << "\n";
                file << "v " << f.p2.x << " " << f.p2.y << " " << f.p2.z << " " << f.c2.r << " " << f.c2.g << " " << f.c2.b << "\n";
            }

            const size_t line_vertex_start = faces.size() * 3 + 1; // OBJ indices are 1-based

            for (const auto& l: lines) {
                file << "v " << l.p0.x << " " << l.p0.y << " " << l.p0.z << " " << l.color.r << " " << l.color.g << " " << l.color.b << "\n";
                file << "v " << l.p1.x << " " << l.p1.y << " " << l.p1.z << " " << l.color.r << " " << l.color.g << " " << l.color.b << "\n";
            }

            // normals for face vertices
            for (const auto& f: faces) {
                file << "vn " << f.n0.x << " " << f.n0.y << " " << f.n0.z << "\n";
                file << "vn " << f.n1.x << " " << f.n1.y << " " << f.n1.z << "\n";
                file << "vn " << f.n2.x << " " << f.n2.y << " " << f.n2.z << "\n";
            }

            // faces
            for (size_t i = 0; i < faces.size(); ++i) {
                const size_t vi = i * 3 + 1;
                const size_t ni = i * 3 + 1;
                file << "f " << vi << "//" << ni << " "
                     << (vi + 1) << "//" << (ni + 1) << " "
                     << (vi + 2) << "//" << (ni + 2) << "\n";
            }

            // lines
            for (size_t i = 0; i < lines.size(); ++i) {
                const size_t vi = line_vertex_start + i * 2;
                file << "l " << vi << " " << (vi + 1) << "\n";
            }

            file.close();
            console("OBJ export complete: ", filename);
        }
    };
} // namespace umfeld
