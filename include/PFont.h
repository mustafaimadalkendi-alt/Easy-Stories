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

#ifndef DISABLE_FONT

// #define PFONT_DEBUG_FONT

#include <string>
#include <codecvt>

#include <algorithm>
#include <vector>
#include <unordered_map>

#include "UmfeldFunctionsAdditional.h"
#include "PImage.h"

namespace umfeld {
    class PFont final : public PImage {
        // TODO make this configurable

        static int next_power_of_two(int value) {
            if (value <= 0) {
                return 1;
            }
            value--;
            value |= value >> 1;
            value |= value >> 2;
            value |= value >> 4;
            value |= value >> 8;
            value |= value >> 16;
            return value + 1;
        }

    public:
        explicit PFont(const std::string& filepath, float font_size);
        PFont(const std::string& filepath, float font_size, const std::string& character_atlas);
        PFont(const uint8_t* data, size_t size, float pixel_size);
        PFont(const uint8_t* data, size_t size, float pixel_size, const std::string& character_atlas);

        static constexpr int atlas_pixel_width       = 512; // NOTE must be power-of-two (POT)
        static constexpr int atlas_character_padding = 2;
        const float          font_size;

        static PImage* create_image(const std::string& text) {
            error("PImage / implement `create_image`: ", text);
            // TODO implement creation of PImage from text
            return nullptr;
        }

        void textAlign(const int alignX) {
            text_align_x = alignX;
        }

        void textAlign(const int alignX, const int alignY) {
            text_align_x = alignX;
            text_align_y = alignY;
        }

        // Accessors for PGraphics backends
        int get_text_align_x() const { return text_align_x; }
        int get_text_align_y() const { return text_align_y; }

        float textAscent() const;
        float textDescent() const;

        float textWidth(const std::string& str) const {
            if (str.empty()) {
                return 0.0f;
            }
            if (font == nullptr) {
                return 0.0f;
            }
            if (font_size == 0) {
                return 0.0f;
            }

            const float text_scale = text_size / font_size;
            return get_text_width(*font, str) * text_scale;
        }

        void textSize(const float size) {
            text_size = size;
        }

        void textLeading(const float leading) {
            text_leading = leading;
        }

        ~PFont() override;

    private:
        struct TexturedQuad {
            float x0, y0, u0, v0; // Top-left
            float x1, y1, u1, v1; // Top-right
            float x2, y2, u2, v2; // Bottom-right
            float x3, y3, u3, v3; // Bottom-left

            TexturedQuad(const float _x0, const float _y0, const float _u0, const float _v0,
                         const float _x1, const float _y1, const float _u1, const float _v1,
                         const float _x2, const float _y2, const float _u2, const float _v2,
                         const float _x3, const float _y3, const float _u3, const float _v3)
                : x0(_x0), y0(_y0), u0(_u0), v0(_v0),
                  x1(_x1), y1(_y1), u1(_u1), v1(_v1),
                  x2(_x2), y2(_y2), u2(_u2), v2(_v2),
                  x3(_x3), y3(_y3), u3(_u3), v3(_v3) {}
        };

        struct Glyph;
        struct FontData;

        using PImage::init;
        void init(const uint8_t* data, size_t size, const std::string& filepath, const std::string& character_atlas);

        std::vector<TexturedQuad> text_quads;
        FontData*                 font{nullptr};
        float                     text_size{1};
        float                     text_leading{0};
        int                       text_align_x{LEFT};
        int                       text_align_y{BASELINE};

        // draw() cache — avoids re-splitting and re-shaping identical text every frame
        std::string                            cached_draw_text;
        float                                  cached_draw_size{-1.0f};
        std::vector<std::string>               cached_lines;
        std::vector<std::vector<TexturedQuad>> cached_line_quads;

#ifdef PFONT_DEBUG_FONT
        void DEBUG_save_font_atlas(const FontData& font, const std::string& output_path) const;
        void DEBUG_save_text(const FontData& font, const char* text, const std::string& outputfile) const;
#endif //PFONT_DEBUG_FONT

        // static std::u16string utf8_to_utf16(std::string& utf8) {
        //     std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t> convert;
        //     return convert.from_bytes(utf8);
        // }

        static void  create_font_atlas(FontData& font, const std::string& characters_in_atlas);
        static void  copy_atlas_to_rgba(const FontData& font, unsigned char* atlas_rgba);
        static float get_text_width(const FontData& font, const std::string& text);
        static void  generate_text_quads(const FontData& font, const std::string& text, std::vector<TexturedQuad>& quads);

        static std::vector<std::string> split_lines(const std::string& text) {
            std::vector<std::string> lines;
            std::istringstream       stream(text);
            std::string              line;
            while (std::getline(stream, line)) {
                lines.push_back(line);
            }
            return lines;
        }

    public:
        void draw(PGraphics* g, const std::string& text, float x, float y, float z = 0);
        void outline(const std::string& text, std::vector<std::vector<glm::vec2>>& outlines) const;
    };
} // namespace umfeld
#else
namespace umfeld {
    // NOTE minimal stub when font support is disabled
    class PFont {
    public:
        explicit PFont(const std::string& filepath, float font_size) {}
        PFont(const std::string& filepath, float font_size, const std::string& character_atlas) {}
        PFont(const uint8_t* data, size_t size, float pixel_size) {}
        PFont(const uint8_t* data, size_t size, float pixel_size, const std::string& character_atlas) {}
        virtual ~PFont() = default;
        virtual void  textSize(const float size) {}
        virtual void  textAlign(const int alignX) {}
        virtual void  textAlign(const int alignX, const int alignY) {}
        virtual float textAscent() const { return 0.0f; }
        virtual float textDescent() const { return 0.0f; }
        virtual float textWidth(const std::string& str) const { return 0.0f; }
        virtual void  textLeading(const float leading) {}
        virtual void  draw(PGraphics* g, const std::string& text, float x, float y, float z = 0) {}
    };
} // namespace umfeld
#endif // DISABLE_FONT
