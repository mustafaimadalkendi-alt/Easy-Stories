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
#include <vector>
#include <string>

#ifndef DISABLE_PDF
#include <cairo/cairo-pdf.h>
#endif // DISABLE_PDF

namespace umfeld {
    struct UShape;
    class PGraphics;

    static int                 recording_exporter = OBJ;
    static std::string         recording_filename = "output.obj";
    static std::vector<Vertex> recorded_triangles;
    static std::vector<Vertex> recorded_lines;
    static bool                is_recording = false;
    static void (*_tmp_triangle_emitter_callback)(const UShape& shape, const PGraphics& graphics){nullptr};
    static void (*_tmp_stroke_emitter_callback)(const UShape& shape, const PGraphics& graphics){nullptr};

#ifndef DISABLE_PDF
    void savePDF(const std::vector<Vertex>& triangles,
                 const std::vector<Vertex>& lines,
                 const std::string&         filename,
                 cairo_line_cap_t           stroke_cap = CAIRO_LINE_CAP_BUTT);
#endif // DISABLE_PDF

    void saveOBJ(const std::vector<Vertex>& triangles,
                 const std::vector<Vertex>& lines,
                 const std::string&         filename);

    void beginRecord(const int exporter, const std::string& filename);
    void endRecord();
} // namespace umfeld
