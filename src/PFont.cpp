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

#ifndef DISABLE_FONT

#include "harfbuzz/hb.h"
#include "harfbuzz/hb-ft.h"
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H

#include "Umfeld.h"
#include "PFont.h"

using namespace umfeld;

struct umfeld::PFont::Glyph {
    std::vector<unsigned char> bitmap;
    int                        width{};
    int                        height{};
    int                        left{};
    int                        top{};
    int                        advance{};
    int                        atlas_x{};
    int                        atlas_y{};
};

struct umfeld::PFont::FontData {
    FT_Library                          freetype{nullptr};
    std::unordered_map<uint32_t, Glyph> glyphs;
    int                                 ascent{};
    int                                 descent{};
    int                                 line_gap{};
    int                                 atlas_width{};
    int                                 atlas_height{};
    std::vector<unsigned char>          atlas;
    FT_Face                             face{nullptr};
    hb_font_t*                          hb_font{nullptr};
    hb_buffer_t*                        buffer{nullptr};
    std::vector<uint8_t>                bytes;
};

struct OutlineContext {
    std::vector<std::vector<glm::vec2>>& outlines;
    glm::vec2                            current_point;
    float                                scale;

    OutlineContext(std::vector<std::vector<glm::vec2>>& out, const float scale)
        : outlines(out), current_point(), scale(scale) {
        outlines.emplace_back();
    }

    void move_to(const float x, const float y) {
        outlines.emplace_back();
        current_point = {x * scale, -y * scale}; // flip y and scale
        outlines.back().push_back(current_point);
    }

    void line_to(const float x, const float y) {
        current_point = {x * scale, -y * scale};
        outlines.back().push_back(current_point);
    }

    void conic_to(float cx, float cy, const float x, const float y) {
        // Approximate conic (quadratic Bézier) with straight line
        // TODO: replace with curve tessellation if needed
        current_point = {x * scale, -y * scale};
        outlines.back().push_back(current_point);
    }

    void cubic_to(float cx1, float cy1, float cx2, float cy2, const float x, const float y) {
        // Approximate cubic Bézier with straight line
        // TODO: replace with curve tessellation if needed
        current_point = {x * scale, -y * scale};
        outlines.back().push_back(current_point);
    }
};

static int move_to_callback(const FT_Vector* to, void* user) {
    auto* ctx = static_cast<OutlineContext*>(user);
    ctx->move_to(to->x / 64.0f, to->y / 64.0f);
    return 0;
}

static int line_to_callback(const FT_Vector* to, void* user) {
    auto* ctx = static_cast<OutlineContext*>(user);
    ctx->line_to(to->x / 64.0f, to->y / 64.0f);
    return 0;
}

static int conic_to_callback(const FT_Vector* control, const FT_Vector* to, void* user) {
    auto* ctx = static_cast<OutlineContext*>(user);
    ctx->conic_to(control->x / 64.0f, control->y / 64.0f, to->x / 64.0f, to->y / 64.0f);
    return 0;
}

static int cubic_to_callback(const FT_Vector* c1, const FT_Vector* c2, const FT_Vector* to, void* user) {
    auto* ctx = static_cast<OutlineContext*>(user);
    ctx->cubic_to(
        c1->x / 64.0f, c1->y / 64.0f,
        c2->x / 64.0f, c2->y / 64.0f,
        to->x / 64.0f, to->y / 64.0f);
    return 0;
}

PFont::PFont(const uint8_t* data,
             const size_t   size,
             const float    pixel_size) : font_size(pixel_size) {
    init(data, size, "", DEFAULT_PFONT_CHARARCTER_ATLAS);
}

PFont::PFont(const std::string& filepath,
             const float        pixel_size,
             const std::string& character_atlas) : font_size(pixel_size) {
    init(nullptr, 0, filepath, character_atlas);
}

PFont::PFont(const uint8_t*     data,
             const size_t       size,
             const float        pixel_size,
             const std::string& character_atlas) : font_size(pixel_size) {
    init(data, size, "", character_atlas);
}

PFont::PFont(const std::string& filepath,
             const float        font_size) : font_size(font_size) {
    init(nullptr, 0, filepath, DEFAULT_PFONT_CHARARCTER_ATLAS);
}

void PFont::init(const uint8_t* data, size_t size, const std::string& filepath, const std::string& character_atlas) {
    font = new FontData();
    if (FT_Init_FreeType(&font->freetype)) {
        error("PFont / FT_Init_FreeType failed");
        return;
    }

    font->buffer = hb_buffer_create();

    if (!filepath.empty()) {
        if (!file_exists(filepath)) {
            error("PFont / file not found: '", filepath, "'");
            return;
        }
        if (FT_New_Face(font->freetype, filepath.c_str(), 0, &font->face)) {
            error("PFont / FT_New_Face failed: ", filepath);
            return;
        }
    } else if (data && size > 0) {
        font->bytes.assign(data, data + size);
        if (FT_New_Memory_Face(font->freetype,
                               font->bytes.data(),
                               static_cast<FT_Long>(font->bytes.size()),
                               0,
                               &font->face)) {
            error("PFont / FT_New_Memory_Face failed");
            return;
        }
    } else {
        error("PFont / No font source provided");
        return;
    }

    FT_Set_Pixel_Sizes(font->face, 0, static_cast<FT_UInt>(font_size));
    font->hb_font = hb_ft_font_create(font->face, nullptr);

    create_font_atlas(*font, character_atlas);

    width                 = static_cast<float>(font->atlas_width);
    height                = static_cast<float>(font->atlas_height);
    pixels                = new uint32_t[static_cast<int>(width * height)];
    clean_up_pixel_buffer = true;
    set_auto_generate_mipmap(true);
    copy_atlas_to_rgba(*font, reinterpret_cast<unsigned char*>(pixels));

    console(format_label("PFont"), "atlas created", filepath.empty() ? "(memory)" : filepath);
    console(format_label("PFont atlas size"), width, "×", height, " px");
    textSize(font_size);
    textLeading(font_size * 1.2f);

#ifdef PFONT_DEBUG_FONT
    std::string debug_name = filepath.empty() ? "memory_font" : filepath;
    DEBUG_save_font_atlas(*font, debug_name + "--font_atlas.png");
    DEBUG_save_text(*font, "AVTAWaToVAWeYoyo Hamburgefonts", debug_name + "--text.png");
#endif
}

PFont::~PFont() {
    if (font) {
        if (font->hb_font) {
            hb_font_destroy(font->hb_font);
        }
        if (font->buffer) {
            hb_buffer_destroy(font->buffer);
        }
        if (font->face) {
            FT_Done_Face(font->face);
        }
        FT_Done_FreeType(font->freetype);
        delete font;
        font = nullptr;
    }
    // NOTE: PImage destructor handles deleting the 'pixels' array if it was allocated via PImage methods.
    // However, here it is allocated via 'new uint32_t[]'. If PImage's destructor does 'delete[] pixels',
    // then we should not delete it here. Usually, PImage should manage its own pixels.
}

void PFont::copy_atlas_to_rgba(const FontData& font, unsigned char* atlas_rgba) {
    for (int y = 0; y < font.atlas_height; y++) {
        for (int x = 0; x < font.atlas_width; x++) {
            const unsigned char val = font.atlas[y * font.atlas_width + x];
            const int           idx = (y * font.atlas_width + x) * 4;
            // Store as white pixels with varying alpha (standard for text textures)
            atlas_rgba[idx + 0] = 255; // R
            atlas_rgba[idx + 1] = 255; // G
            atlas_rgba[idx + 2] = 255; // B
            atlas_rgba[idx + 3] = val; // A
        }
    }
}

float PFont::get_text_width(const FontData& font, const std::string& text) {
    hb_buffer_clear_contents(font.buffer);

    hb_buffer_add_utf8(font.buffer, text.c_str(), -1, 0, -1);
    hb_buffer_set_direction(font.buffer, HB_DIRECTION_LTR);
    hb_buffer_set_script(font.buffer, HB_SCRIPT_LATIN);
    hb_buffer_set_language(font.buffer, hb_language_from_string("en", 2));

    hb_shape(font.hb_font, font.buffer, nullptr, 0);

    unsigned int               glyph_count;
    const hb_glyph_position_t* glyph_pos = hb_buffer_get_glyph_positions(font.buffer, &glyph_count);

    float width = 0.0f;
    for (unsigned int i = 0; i < glyph_count; ++i) {
        width += static_cast<float>(glyph_pos[i].x_advance) / 64.0f; // divide by 64 to convert from subpixels
    }

    return width;
}

void PFont::outline(const std::string& text, std::vector<std::vector<glm::vec2>>& outlines) const {
    if (font == nullptr) {
        return;
    }

    hb_buffer_clear_contents(font->buffer);
    hb_buffer_add_utf8(font->buffer, text.c_str(), -1, 0, -1);
    hb_buffer_guess_segment_properties(font->buffer);
    hb_shape(font->hb_font, font->buffer, nullptr, 0);

    unsigned int           glyph_count;
    const hb_glyph_info_t* glyph_info = hb_buffer_get_glyph_infos(font->buffer, &glyph_count);

    constexpr FT_Outline_Funcs funcs{
        move_to_callback,
        line_to_callback,
        conic_to_callback,
        cubic_to_callback,
        0, 0};

    float pen_x = 0;
    float pen_y = 0;

    const auto* pos = hb_buffer_get_glyph_positions(font->buffer, nullptr);

    for (unsigned int i = 0; i < glyph_count; ++i) {
        const FT_UInt glyph_index = glyph_info[i].codepoint;
        FT_Load_Glyph(font->face, glyph_index, FT_LOAD_NO_BITMAP | FT_LOAD_NO_HINTING);
        if (font->face->glyph->format == FT_GLYPH_FORMAT_OUTLINE) {
            const float    text_scale = text_size / font_size;
            OutlineContext ctx(outlines, text_scale);

            FT_Outline outline = font->face->glyph->outline;
            FT_Matrix  matrix;
            FT_Vector  delta;

            // Identity matrix
            matrix.xx = 1 << 16;
            matrix.xy = 0;
            matrix.yx = 0;
            matrix.yy = 1 << 16;

            delta.x = static_cast<FT_Pos>(pen_x);
            delta.y = static_cast<FT_Pos>(pen_y);

            FT_Outline_Transform(&outline, &matrix);
            FT_Outline_Translate(&outline, delta.x, delta.y);

            FT_Outline_Decompose(&outline, &funcs, &ctx);
        }

        pen_x += pos[i].x_advance;
        pen_y += pos[i].y_advance;
    }
}

void PFont::draw(PGraphics* g, const std::string& text, const float x, const float y, const float z) {
    if (font == nullptr) {
        return;
    }
    if (g == nullptr || font_size == 0) {
        return;
    }

    const float text_scale = text_size / font_size;
    const float ascent     = font->ascent;
    const float descent    = font->descent;

    // Rebuild split lines and quads only when text or size changes
    if (text != cached_draw_text || text_size != cached_draw_size) {
        cached_draw_text = text;
        cached_draw_size = text_size;
        cached_lines     = split_lines(text);
        cached_line_quads.resize(cached_lines.size());
        for (std::size_t i = 0; i < cached_lines.size(); ++i) {
            cached_line_quads[i].clear();
            generate_text_quads(*font, cached_lines[i], cached_line_quads[i]);
        }
    }
    const std::vector<std::string>& lines = cached_lines;

    float y_offset = -ascent;

    // vertical alignment adjustment (now considers multiple lines)
    const float total_height = lines.size() * text_leading;
    switch (text_align_y) {
        case TOP: y_offset += ascent; break;
        case CENTER: y_offset += ascent - total_height * 0.5f; break;
        case BOTTOM: y_offset -= total_height - descent; break;
        case BASELINE:
        default:
            break;
    }

    g->pushMatrix();
    g->translate(x, y, z);
    g->scale(text_scale, text_scale, 1);
    g->translate(0, y_offset, 0);

    g->push_texture_id();
    g->push_force_transparent();
    g->set_shape_force_transparent(true);
    g->push_stroke_state();

    g->noStroke();
    g->texture(this);

    for (std::size_t i = 0; i < lines.size(); ++i) {
        const std::string& line       = lines[i];
        const float        line_width = get_text_width(*font, line);

        float x_offset = 0;
        switch (text_align_x) {
            case CENTER: x_offset -= line_width * 0.5f; break;
            case RIGHT: x_offset -= line_width; break;
            case LEFT:
            default:
                break;
        }

        const std::vector<TexturedQuad>& quads_for_line = cached_line_quads[i];
        // TODO maybe deactivate stroke shape here to avoid outline artifacts
        g->pushMatrix();
        g->translate(x_offset, i * text_leading, 0); // baseline offset for current line
        g->beginShape(TRIANGLES);
        for (const auto& q: quads_for_line) {
            g->vertex(q.x0, q.y0, 0, q.u0, q.v0);
            g->vertex(q.x1, q.y1, 0, q.u1, q.v1);
            g->vertex(q.x2, q.y2, 0, q.u2, q.v2);

            g->vertex(q.x3, q.y3, 0, q.u3, q.v3);
            g->vertex(q.x0, q.y0, 0, q.u0, q.v0);
            g->vertex(q.x2, q.y2, 0, q.u2, q.v2);
        }
        g->endShape(CLOSE);
        g->popMatrix();
    }

    g->pop_texture_id();
    g->pop_force_transparent();
    g->pop_stroke_state();
    g->popMatrix();
}

void PFont::generate_text_quads(const FontData&            font,
                                const std::string&         text,
                                std::vector<TexturedQuad>& quads) {
    quads.clear();
    hb_buffer_clear_contents(font.buffer);

    hb_buffer_add_utf8(font.buffer, text.c_str(), -1, 0, -1);
    hb_buffer_set_direction(font.buffer, HB_DIRECTION_LTR);
    hb_buffer_set_script(font.buffer, HB_SCRIPT_LATIN);
    hb_buffer_set_language(font.buffer, hb_language_from_string("en", 2));

    hb_shape(font.hb_font, font.buffer, nullptr, 0);

    unsigned int               glyph_count;
    const hb_glyph_info_t*     glyph_info = hb_buffer_get_glyph_infos(font.buffer, &glyph_count);
    const hb_glyph_position_t* glyph_pos  = hb_buffer_get_glyph_positions(font.buffer, &glyph_count);

    // Preallocate for all text lengths to avoid repeated reallocation in draw loops
    quads.reserve(glyph_count);

    float      x = 0.0f;
    const auto y = static_cast<float>(font.ascent); // Baseline position

    for (unsigned int i = 0; i < glyph_count; i++) {
        uint32_t glyph_id = glyph_info[i].codepoint;

        auto it = font.glyphs.find(glyph_id);
        if (it == font.glyphs.end()) {
            // Handle spaces explicitly
            if (glyph_id == ' ') {
                x += static_cast<float>(glyph_pos[i].x_advance >> 6); // Move forward for spaces
            }
            continue; // Skip unsupported glyphs
        }

        const Glyph& g = it->second;

        float      x_pos = x + static_cast<float>(g.left + (glyph_pos[i].x_offset >> 6));
        float      y_pos = y - static_cast<float>(g.top + (glyph_pos[i].y_offset >> 6));
        const auto w     = static_cast<float>(g.width);
        const auto h     = static_cast<float>(g.height);

        // Compute texture coordinates
        float u0 = static_cast<float>(g.atlas_x) / static_cast<float>(font.atlas_width);
        float v0 = static_cast<float>(g.atlas_y) / static_cast<float>(font.atlas_height);
        float u1 = static_cast<float>(g.atlas_x + g.width) / static_cast<float>(font.atlas_width);
        float v1 = static_cast<float>(g.atlas_y + g.height) / static_cast<float>(font.atlas_height);

        // Add textured quad
        quads.emplace_back(
            x_pos, y_pos, u0, v0,         // Top-left
            x_pos + w, y_pos, u1, v0,     // Top-right
            x_pos + w, y_pos + h, u1, v1, // Bottom-right
            x_pos, y_pos + h, u0, v1      // Bottom-left
        );

        x += static_cast<float>(glyph_pos[i].x_advance >> 6); // Move forward
    }
}

void PFont::create_font_atlas(FontData& font, const std::string& characters_in_atlas) {
    if (font.face == nullptr || font.hb_font == nullptr) {
        error("font data not intizialized");
        return;
    }

    font.ascent   = static_cast<int>(font.face->size->metrics.ascender >> 6);
    font.descent  = static_cast<int>(-font.face->size->metrics.descender >> 6);
    font.line_gap = static_cast<int>(font.face->size->metrics.height >> 6);

    hb_buffer_clear_contents(font.buffer);
    // std::u16string s16 = utf8_to_utf16(characters_in_atlas);
    // std::vector<uint16_t> utf16_vec(s16.begin(), s16.end());
    // utf16_vec.push_back(0);  // Add null terminator
    // const uint16_t* raw_utf16 = utf16_vec.data();
    // hb_buffer_add_utf16(font.buffer, raw_utf16, -1, 0, -1);
    hb_buffer_add_utf8(font.buffer, characters_in_atlas.c_str(), -1, 0, -1);
    hb_buffer_set_direction(font.buffer, HB_DIRECTION_LTR);
    hb_buffer_set_script(font.buffer, HB_SCRIPT_LATIN);
    hb_buffer_set_language(font.buffer, hb_language_from_string("en", 2));

    hb_shape(font.hb_font, font.buffer, nullptr, 0);

    unsigned int           glyph_count;
    const hb_glyph_info_t* glyph_info = hb_buffer_get_glyph_infos(font.buffer, &glyph_count);

    int       current_x      = 0;
    int       current_y      = 0;
    int       max_row_height = 0;
    const int atlas_width    = next_power_of_two(atlas_pixel_width);
    int       atlas_height   = 0;

    for (unsigned int i = 0; i < glyph_count; i++) {
        FT_Load_Glyph(font.face, glyph_info[i].codepoint, FT_LOAD_RENDER);
        const FT_GlyphSlot glyph = font.face->glyph;

        if (font.glyphs.find(glyph_info[i].codepoint) == font.glyphs.end()) {
            Glyph g;
            g.width   = static_cast<int>(glyph->bitmap.width);
            g.height  = static_cast<int>(glyph->bitmap.rows);
            g.left    = glyph->bitmap_left;
            g.top     = glyph->bitmap_top;
            g.advance = static_cast<int>(glyph->advance.x) >> 6;

            // Ensure correct copying of bitmap buffer
            if (glyph->bitmap.buffer) {
                g.bitmap.assign(glyph->bitmap.buffer, glyph->bitmap.buffer + g.width * g.height);
            } else {
                g.bitmap.assign(g.width * g.height, 0);
            }

            if (current_x + g.width + atlas_character_padding > atlas_width) {
                current_x = 0;
                current_y += max_row_height + atlas_character_padding;
                max_row_height = 0;
            }

            g.atlas_x = current_x;
            g.atlas_y = current_y;

            current_x += g.width + atlas_character_padding;
            max_row_height = std::max(max_row_height, g.height);

            font.glyphs[glyph_info[i].codepoint] = g;
        }
    }

    atlas_height = current_y + max_row_height;      // calculated height from glyph layout
    atlas_height = next_power_of_two(atlas_height); // round up atlas height to power-of-two for hardware compatibility

    font.atlas_width  = atlas_width;
    font.atlas_height = atlas_height;
    font.atlas.resize(font.atlas_width * atlas_height, 0);

    for (const auto& pair: font.glyphs) {
        const Glyph& g = pair.second;
        for (int y = 0; y < g.height; y++) {
            for (int x = 0; x < g.width; x++) {
                const int atlas_x                                = g.atlas_x + x;
                const int atlas_y                                = g.atlas_y + y;
                font.atlas[atlas_y * font.atlas_width + atlas_x] = g.bitmap[y * g.width + x];
            }
        }
    }
}

float PFont::textAscent() const {
    if (font == nullptr) {
        return 0.0f;
    }
    if (font_size == 0) {
        return 0.0f;
    }
    return font->ascent * (text_size / font_size);
}

float PFont::textDescent() const {
    if (font == nullptr) {
        return 0.0f;
    }
    if (font_size == 0) {
        return 0.0f;
    }
    return font->descent * (text_size / font_size);
}

#ifdef PFONT_DEBUG_FONT
#define STB_IMAGE_WRITE_IMPLEMENTATION // TODO why does this cause a duplicate symbol error?
#include "stb_image_write.h"
#endif //PFONT_DEBUG_FONT

#ifdef PFONT_DEBUG_FONT
void PFont::DEBUG_save_font_atlas(const FontData& font, const std::string& output_path) const {
    // Convert the grayscale atlas to an RGBA image for better visibility
    std::vector<unsigned char> atlas_rgba(font.atlas_width * font.atlas_height * 4, 255);
    for (int y = 0; y < font.atlas_height; y++) {
        for (int x = 0; x < font.atlas_width; x++) {
            const unsigned char val = font.atlas[y * font.atlas_width + x];
            const int           idx = (y * font.atlas_width + x) * 4;

            // Store grayscale value into RGBA channels (transparent text on white fond)
            atlas_rgba[idx + 0] = 255; // R
            atlas_rgba[idx + 1] = 255; // G
            atlas_rgba[idx + 2] = 255; // B
            atlas_rgba[idx + 3] = val; // A (fully opaque)

            // // Store grayscale value into RGBA channels (white text on black background)
            // atlas_rgba[idx + 0] = val; // R
            // atlas_rgba[idx + 1] = val; // G
            // atlas_rgba[idx + 2] = val; // B
            // atlas_rgba[idx + 3] = 255; // A (fully opaque)
        }
    }

    // Save as PNG
    stbi_write_png(output_path.c_str(), font.atlas_width, font.atlas_height, 4, atlas_rgba.data(), font.atlas_width * 4);
    console("Font atlas saved to: ", output_path);
}

void PFont::DEBUG_save_text(const FontData&    font,
                            const char*        text,
                            const std::string& outputfile) const {

    hb_buffer_clear_contents(font.buffer);
    hb_buffer_add_utf8(font.buffer, text, -1, 0, -1);
    hb_buffer_set_direction(font.buffer, HB_DIRECTION_LTR);
    hb_buffer_set_script(font.buffer, HB_SCRIPT_LATIN);
    hb_buffer_set_language(font.buffer, hb_language_from_string("en", 2));

    // Use the pre-existing HarfBuzz font
    hb_shape(font.hb_font, font.buffer, nullptr, 0);

    unsigned int               glyph_count;
    const hb_glyph_info_t*     glyph_info = hb_buffer_get_glyph_infos(font.buffer, &glyph_count);
    const hb_glyph_position_t* glyph_pos  = hb_buffer_get_glyph_positions(font.buffer, &glyph_count);

    const int max_height      = font.ascent + font.descent;
    int       total_advance   = 0;
    int       trimmed_advance = 0; // Tracks actual needed width

    // Compute max width while ignoring missing glyphs
    for (unsigned int i = 0; i < glyph_count; i++) {
        uint32_t glyph_id = glyph_info[i].codepoint;
        if (glyph_id == ' ' || font.glyphs.find(glyph_id) != font.glyphs.end()) {
            trimmed_advance += glyph_pos[i].x_advance >> 6; // Count only valid glyphs and spaces
        }
        total_advance += glyph_pos[i].x_advance >> 6; // Original width
    }

    total_advance = trimmed_advance; // Trim unused space

    std::vector<unsigned char> image;
    image.assign(total_advance * max_height, 0);

    int       x = 0;
    const int y = font.ascent; // Baseline position

    for (unsigned int i = 0; i < glyph_count; i++) {
        uint32_t glyph_id = glyph_info[i].codepoint;

        auto it = font.glyphs.find(glyph_id);
        if (it == font.glyphs.end()) {
            if (glyph_id == ' ') {
                x += glyph_pos[i].x_advance >> 6; // Move forward for spaces
            }
            continue;
        }

        const Glyph& g = it->second;

        const int x_pos = x + g.left + (glyph_pos[i].x_offset >> 6);
        const int y_pos = y - g.top + (glyph_pos[i].y_offset >> 6);

        for (int row = 0; row < g.height; row++) {
            for (int col = 0; col < g.width; col++) {
                const int atlas_x = g.atlas_x + col;
                const int atlas_y = g.atlas_y + row;
                const int img_x   = x_pos + col;
                const int img_y   = y_pos + row;

                if (img_x >= 0 && img_x < total_advance && img_y >= 0 && img_y < max_height) {
                    if (atlas_x >= 0 && atlas_x < font.atlas_width &&
                        atlas_y >= 0 && atlas_y < font.atlas_height) {
                        unsigned char val                    = font.atlas[atlas_y * font.atlas_width + atlas_x];
                        image[img_y * total_advance + img_x] = std::max(image[img_y * total_advance + img_x], val);
                    }
                }
            }
        }

        x += glyph_pos[i].x_advance >> 6; // Move forward
    }

    // Save image
    //     stbi_write_png(output_path, total_advance, max_height, 1, image.data(), total_advance);
    std::vector<unsigned char> image_rgba(image.size() * 4, 255);
    for (int i = 0; i < image.size(); ++i) {
        image_rgba[i * 4 + 0] = 255;
        image_rgba[i * 4 + 1] = 255;
        image_rgba[i * 4 + 2] = 255;
        image_rgba[i * 4 + 3] = image[i];
    }
    stbi_write_png(outputfile.c_str(), total_advance, max_height, 4, image_rgba.data(), total_advance * 4);
}
#endif //PFONT_DEBUG_FONT

#endif // DISABLE_FONT
