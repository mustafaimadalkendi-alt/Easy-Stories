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

#include <sstream>

#include "UmfeldTypes.h"
#include "UmfeldFunctions.h"

std::string umfeld::FrameStatistics::to_string() const {
    std::ostringstream ss;
    ss << "framerate      : " << nf(framerate, 1) << "\n"
       << "total_shapes   : " << total_shapes << "\n"
       << "opaque_shapes  : " << opaque_shapes << "\n"
       << "transparent    : " << transparent_shapes << "\n"
       << "instanced      : " << instanced_shapes << "\n"
       << "light_shapes   : " << light_shapes << "\n"
       << "stroke_shapes  : " << stroke_shapes << "\n"
       << "line_shapes    : " << line_shapes << "\n"
       << "textured_shapes: " << textured_shapes << "\n"
       << "draw_calls     : " << draw_calls;
    return ss.str();
}