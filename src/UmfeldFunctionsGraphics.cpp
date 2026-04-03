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

#include <string>
#include <sstream>

#include "Umfeld.h"
#include "UmfeldFunctionsGraphics.h"
#include "ShaderSource.h"

namespace umfeld {

    // Image

    // ### Pixels

    uint32_t get(const uint32_t x, const uint32_t y) {
        if (g == nullptr) { return 0; }

        if (g->displayDensity() > 1) {
            if (pixels == nullptr) {
                error_in_function("pixels is null, cannot get pixel.");
                return 0;
            }
            const uint32_t c = pixels[y * static_cast<uint32_t>(width) + x];
            return c;
        }
        return g->get(x, y);
    }

    void set(const uint32_t x, const uint32_t y, const uint32_t c) {
        if (g == nullptr) { return; }

        if (g->displayDensity() > 1) {
            if (pixels == nullptr) {
                error_in_function("pixels is null, cannot set pixel.");
                return;
            }
            pixels[y * static_cast<uint32_t>(width) + x] = c;
        } else {
            g->set(x, y, c);
        }
    }

    void loadPixels(const bool update_logical_buffer, const bool immediate) {
        if (g == nullptr) { return; }

        if (g->pixels == nullptr || pixels == nullptr) {
            error_in_function("pixels is null, cannot load pixels.");
            return;
        }

        if (auto_flush_before_loadPixels) {
            flush();
        }

        const int d         = g->displayDensity();
        const int logical_w = static_cast<int>(width);
        const int logical_h = static_cast<int>(height);

        if (d <= 1) {
            // d==1: logical == physical, single buffer, no scaling needed
            g->download_colorbuffer(g->pixels, immediate);
            return;
        }

        // d>1 (e.g. Retina): blit the physical framebuffer into a logical-size FBO on the
        // GPU using GL_LINEAR, then read logical pixels directly into pixels[].
        // Zero CPU scaling work — the GPU does the downscale as part of the blit.
        if (update_logical_buffer) {
            g->download_colorbuffer(pixels, logical_w, logical_h, immediate);
        } else {
            // caller only wants the physical buffer filled (g->pixels), no logical downscale
            g->download_colorbuffer(g->pixels, immediate);
        }
    }

    void updatePixels(const bool update_logical_buffer) {
        if (g == nullptr) { return; }

        if (g->pixels == nullptr || pixels == nullptr) {
            error_in_function("pixels is null, cannot load pixels.");
            return;
        }

        // NOTE up-scale pixels from logical to physical size
        //      `pixels` ( logical size (w*h) ) to `g->pixels` ( physical size (w*d*h*d) )

        const int d      = g->displayDensity();
        const int phys_w = width * d;

        if (update_logical_buffer) {
            if (d == 2) {
                const int width_i = static_cast<int>(width);
                for (int y = 0; y < height; ++y) {
                    const uint32_t* src_row   = &pixels[y * width_i];
                    uint32_t*       dest_row0 = &g->pixels[(y * 2 + 0) * phys_w];
                    uint32_t*       dest_row1 = &g->pixels[(y * 2 + 1) * phys_w];
                    for (int x = 0; x < width; ++x) {
                        const uint32_t c = src_row[x];
                        const int      i = x * 2;
                        dest_row0[i + 0] = c;
                        dest_row0[i + 1] = c;
                        dest_row1[i + 0] = c;
                        dest_row1[i + 1] = c;
                    }
                }
            } else if (d > 2) {
                const int width_i = static_cast<int>(width);
                for (int y = 0; y < height; ++y) {
                    const uint32_t* src_row = &pixels[y * width_i];
                    for (int dy = 0; dy < d; ++dy) {
                        uint32_t* dest_row = &g->pixels[(y * d + dy) * phys_w];
                        for (int x = 0; x < width; ++x) {
                            const uint32_t c = src_row[x];
                            for (int dx = 0; dx < d; ++dx) {
                                dest_row[x * d + dx] = c;
                            }
                        }
                    }
                }
            }
        }
        g->upload_colorbuffer(g->pixels);
    }

    // ## Color

    // ### Creating & Reading

    static float emit_graphics_not_initialized_warning_once() {
        static bool emitted_warning = false;
        if (!emitted_warning) {
            warning("graphics functions called before graphics system was initialized.");
            emitted_warning = true;
        }
        return 0;
    }

    static void interpret_color_mode(glm::vec4& color, const float v1, const float v2, const float v3, const float alpha) {
        // internal color mode is RGBA normalized i.e `colorMode(RGB, 1.0, 1.0, 1.0, 1.0)`
        if (DEFAULT_COLOR_MODE == RGB || DEFAULT_COLOR_MODE == RGBA) {
            // normalize RGBA color
            color.r = map(v1, 0.0, DEFAULT_COLOR_RANGE, 0.0, 1.0);
            color.g = map(v2, 0.0, DEFAULT_COLOR_RANGE, 0.0, 1.0);
            color.b = map(v3, 0.0, DEFAULT_COLOR_RANGE, 0.0, 1.0);
            color.a = map(alpha, 0.0, DEFAULT_COLOR_RANGE, 0.0, 1.0);
            return;
        }
        if (DEFAULT_COLOR_MODE == HSB) {
            // *normalize* HSB + alpha color
            const float h = map(v1, 0.0, DEFAULT_COLOR_RANGE, 0.0, 360.0);  // h
            const float s = map(v2, 0.0, DEFAULT_COLOR_RANGE, 0.0, 1.0);    // s
            const float v = map(v3, 0.0, DEFAULT_COLOR_RANGE, 0.0, 1.0);    // b
            color.a       = map(alpha, 0.0, DEFAULT_COLOR_RANGE, 0.0, 1.0); // a
            hsb_to_rgb_f(h, s, v, color.r, color.g, color.b);
        }
    }

    color_t color(const float gray) {
        if (g == nullptr) {
            glm::vec4 _color;
            interpret_color_mode(_color, gray, gray, gray, DEFAULT_COLOR_RANGE);
            return color_pack_f(_color.r, _color.g, _color.b, _color.a);
        }
        return g->color(gray);
    }

    color_t color(const float gray, const float alpha) {
        if (g == nullptr) {
            glm::vec4 _color;
            interpret_color_mode(_color, gray, gray, gray, alpha);
            return color_pack_f(_color.r, _color.g, _color.b, _color.a);
        }
        return g->color(gray, alpha);
    }

    color_t color(const float v1, const float v2, const float v3) {
        if (g == nullptr) {
            glm::vec4 _color;
            interpret_color_mode(_color, v1, v2, v3, DEFAULT_COLOR_RANGE);
            return color_pack_f(_color.r, _color.g, _color.b, _color.a);
        }
        return g->color(v1, v2, v3);
    }

    color_t color(const float v1, const float v2, const float v3, const float alpha) {
        if (g == nullptr) {
            glm::vec4 _color;
            interpret_color_mode(_color, v1, v2, v3, alpha);
            return color_pack_f(_color.r, _color.g, _color.b, _color.a);
        }
        return g->color(v1, v2, v3, alpha);
    }

    color_t color_f(const float r, const float g, const float b, const float a) {
        if (umfeld::g == nullptr) { return color_pack_f(r, g, b, a); }
        return PGraphics::color_f(r, g, b, a);
    }

    color_t color_f(const float brightness, const float alpha) {
        if (g == nullptr) { return color_pack_f(brightness, brightness, brightness, alpha); }
        return g->color_f(brightness, alpha);
    }

    color_t lerpColor(const color_t c1, const color_t c2, const float amt) {
        return PGraphics::lerpColor(c1, c2, amt);
    }

    // TODO add better default behavior when graphics not initialized

    float red(const color_t color) {
        if (g == nullptr) { return emit_graphics_not_initialized_warning_once(); }
        return g->red(color);
    }

    float green(const color_t color) {
        if (g == nullptr) { return emit_graphics_not_initialized_warning_once(); }
        return g->green(color);
    }

    float blue(const color_t color) {
        if (g == nullptr) { return emit_graphics_not_initialized_warning_once(); }
        return g->blue(color);
    }

    float alpha(const color_t color) {
        if (g == nullptr) { return emit_graphics_not_initialized_warning_once(); }
        return g->alpha(color);
    }

    float hue(const color_t color) {
        if (g == nullptr) { return emit_graphics_not_initialized_warning_once(); }
        return g->hue(color);
    }

    float saturation(const color_t color) {
        if (g == nullptr) { return emit_graphics_not_initialized_warning_once(); }
        return g->saturation(color);
    }

    float brightness(const color_t color) {
        if (g == nullptr) { return emit_graphics_not_initialized_warning_once(); }
        return g->brightness(color);
    }

    // ### Setting

    void colorMode(const ColorMode mode, const float max) {
        if (g == nullptr) { return; }
        g->colorMode(mode, max);
    }

    void colorMode(const ColorMode mode, const float max1, const float max2, const float max3) {
        if (g == nullptr) { return; }
        g->colorMode(mode, max1, max2, max3);
    }

    void colorMode(const ColorMode mode, const float max1, const float max2, const float max3, const float maxA) {
        if (g == nullptr) { return; }
        g->colorMode(mode, max1, max2, max3, maxA);
    }

    void background(const float gray) {
        if (g == nullptr) { return; }
        g->background(gray);
    }

    void background(const float gray, const float alpha) {
        if (g == nullptr) { return; }
        g->background(gray, alpha);
    }

    void background(const float v1, const float v2, const float v3) {
        if (g == nullptr) { return; }
        g->background(v1, v2, v3);
    }

    void background(const float v1, const float v2, const float v3, const float alpha) {
        if (g == nullptr) { return; }
        g->background(v1, v2, v3, alpha);
    }

    void background(PImage* image) {
        if (g == nullptr) { return; }
        g->background(image);
    }

    void noFill() {
        if (g == nullptr) { return; }
        g->noFill();
    }

    void fill(const float gray) {
        if (g == nullptr) { return; }
        g->fill(gray);
    }

    void fill(const float gray, const float alpha) {
        if (g == nullptr) { return; }
        g->fill(gray, alpha);
    }

    void fill(const float v1, const float v2, const float v3) {
        if (g == nullptr) { return; }
        g->fill(v1, v2, v3);
    }

    void fill(const float v1, const float v2, const float v3, const float alpha) {
        if (g == nullptr) { return; }
        g->fill(v1, v2, v3, alpha);
    }

    void noStroke() {
        if (g == nullptr) { return; }
        g->noStroke();
    }

    void stroke(const float gray) {
        if (g == nullptr) { return; }
        g->stroke(gray);
    }

    void stroke(const float gray, const float alpha) {
        if (g == nullptr) { return; }
        g->stroke(gray, alpha);
    }

    void stroke(const float v1, const float v2, const float v3) {
        if (g == nullptr) { return; }
        g->stroke(v1, v2, v3);
    }

    void stroke(const float v1, const float v2, const float v3, const float alpha) {
        if (g == nullptr) { return; }
        g->stroke(v1, v2, v3, alpha);
    }

    // NOTE color functions below ignore 'colorMode()'

    void fill_f(const float r, const float g, const float b, const float a) {
        if (umfeld::g == nullptr) {
            return;
        }
        umfeld::g->fill_f(r, g, b, a);
    }

    void fill_f(const float brightness, const float alpha) {
        if (g == nullptr) { return; }
        g->fill_f(brightness, alpha);
    }

    void fill_f(const float brightness) {
        if (g == nullptr) { return; }
        g->fill_f(brightness);
    }

    void fill(const color_t c) {
        if (g == nullptr) { return; }
        g->fill_color(c);
    }

    void fill_color(const color_t c) {
        if (g == nullptr) { return; }
        g->fill_color(c);
    }

    void stroke_f(const float r, const float g, const float b, const float a) {
        if (umfeld::g == nullptr) {
            return;
        }
        umfeld::g->stroke_f(r, g, b, a);
    }

    void stroke_f(const float brightness, const float alpha) {
        if (g == nullptr) { return; }
        g->stroke_f(brightness, alpha);
    }

    void stroke_f(const float brightness) {
        if (g == nullptr) { return; }
        g->stroke_f(brightness);
    }

    void stroke_color(const color_t c) {
        if (g == nullptr) { return; }
        g->stroke_color(c);
    }

    void stroke(const color_t c) {
        if (g == nullptr) { return; }
        g->stroke_color(c);
    }

    void background_f(const float gray) {
        if (g == nullptr) { return; }
        g->background_f(gray);
    }

    void background_f(const float r, const float g, const float b, const float a) {
        if (umfeld::g == nullptr) { return; }
        umfeld::g->background_f(r, g, b, a);
    }

    void background(const color_t color) {
        if (g == nullptr) { return; }
        g->background_color(color);
    }

    void background_color(const color_t color) {
        if (g == nullptr) { return; }
        g->background_color(color);
    }

    // ## Shape

    // ### Vertex

    void beginShape(const int shape) {
        if (g == nullptr) { return; }
        g->beginShape(shape);
    }

    void curveVertex(const float x, const float y) {
        if (g == nullptr) { return; }
        g->curveVertex(x, y);
    }

    void curveVertex(const float x, const float y, const float z) {
        if (g == nullptr) { return; }
        g->curveVertex(x, y, z);
    }

    void endShape(const bool close_shape) {
        if (g == nullptr) { return; }
        g->endShape(close_shape);
    }

    // ### Curves

    void bezier(const float x1, const float y1, const float x2, const float y2, const float x3, const float y3, const float x4, const float y4) {
        if (g == nullptr) { return; }
        g->bezier(x1, y1, x2, y2, x3, y3, x4, y4);
    }

    void bezier(const float x1, const float y1, const float z1, const float x2, const float y2, const float z2, const float x3, const float y3, const float z3, const float x4, const float y4, const float z4) {
        if (g == nullptr) { return; }
        g->bezier(x1, y1, z1, x2, y2, z2, x3, y3, z3, x4, y4, z4);
    }

    void bezierDetail(const int detail) {
        if (g == nullptr) { return; }
        g->bezierDetail(detail);
    }

    void pointSize(const float point_size) {
        if (g == nullptr) { return; }
        g->pointSize(point_size);
    }

    void arc(const float x, const float y, const float width, const float height, const float start, const float stop, const int mode) {
        if (g == nullptr) { return; }
        g->arc(x, y, width, height, start, stop, mode);
    }

    void circle(const float x, const float y, const float diameter) {
        if (g == nullptr) { return; }
        g->circle(x, y, diameter);
    }

    void ellipse(const float x, const float y, const float width, const float height) {
        if (g == nullptr) { return; }
        g->ellipse(x, y, width, height);
    }

    void ellipseDetail(const int detail) {
        if (g == nullptr) { return; }
        g->ellipseDetail(detail);
    }

    void image(PImage* img, const float x, const float y, const float w, const float h) {
        if (g == nullptr) { return; }
        g->image(img, x, y, w, h);
    }

    void image(PImage* img, const float x, const float y) {
        if (g == nullptr) { return; }
        g->image(img, x, y);
    }

    void tint(const color_t color) {
        if (g == nullptr) { return; }
        g->tint(color);
    }

    void tint(const float gray) {
        if (g == nullptr) { return; }
        g->tint(gray);
    }

    void tint(const float gray, const float alpha) {
        if (g == nullptr) { return; }
        g->tint(gray, alpha);
    }

    void tint(const float v1, const float v2, const float v3) {
        if (g == nullptr) { return; }
        g->tint(v1, v2, v3);
    }

    void tint(const float v1, const float v2, const float v3, const float alpha) {
        if (g == nullptr) { return; }
        g->tint(v1, v2, v3, alpha);
    }

    void tint_f(const float r, const float g, const float b, const float alpha) {
        if (umfeld::g == nullptr) { return; }
        umfeld::g->tint_f(r, g, b, alpha);
    }

    void tint_f(const float gray, const float alpha) {
        if (g == nullptr) { return; }
        g->tint_f(gray, alpha);
    }

    void noTint() {
        if (g == nullptr) { return; }
        g->noTint();
    }

    void texture(PImage* img) {
        if (g == nullptr) { return; }
        g->texture(img);
    }

    void line(const float x1, const float y1, const float x2, const float y2) {
        if (g == nullptr) { return; }
        g->line(x1, y1, x2, y2);
    }

    void line(const float x1, const float y1, const float z1, const float x2, const float y2, const float z2) {
        if (g == nullptr) { return; }
        g->line(x1, y1, z1, x2, y2, z2);
    }

    void triangle(const float x1, const float y1, const float z1, const float x2, const float y2, const float z2, const float x3, const float y3, const float z3) {
        if (g == nullptr) { return; }
        g->triangle(x1, y1, z1, x2, y2, z2, x3, y3, z3);
    }

    void quad(const float x1, const float y1, const float z1, const float x2, const float y2, const float z2, const float x3, const float y3, const float z3, const float x4, const float y4, const float z4) {
        if (g == nullptr) { return; }
        g->quad(x1, y1, z1, x2, y2, z2, x3, y3, z3, x4, y4, z4);
    }

    void point(const float x, const float y, const float z) {
        if (g == nullptr) { return; }
        g->point(x, y, z);
    }

    void rect(const float x, const float y, const float width, const float height) {
        if (g == nullptr) { return; }
        g->rect(x, y, width, height);
    }

    void square(const float x, const float y, const float extent) {
        if (g == nullptr) { return; }
        g->square(x, y, extent);
    }

    void strokeWeight(const float weight) {
        if (g == nullptr) { return; }
        g->strokeWeight(weight);
    }

    /**
     *  can be MITER, BEVEL, ROUND, NONE, BEVEL_FAST or MITER_FAST
     * @param join
     */
    void strokeJoin(const int join) {
        if (g == nullptr) { return; }
        g->strokeJoin(join);
    }

    /**
     * can be PROJECT, ROUND, POINTED or SQUARE
     * @param cap
     */
    void strokeCap(const int cap) {
        if (g == nullptr) { return; }
        g->strokeCap(cap);
    }

    void vertex(const float x, const float y, const float z) {
        if (g == nullptr) { return; }
        g->vertex(x, y, z);
    }

    void vertex(const float x, const float y, const float u, const float v) {
        if (g == nullptr) { return; }
        g->vertex(x, y, u, v);
    }

    void vertex(const float x, const float y, const float z, const float u, const float v) {
        if (g == nullptr) { return; }
        g->vertex(x, y, z, u, v);
    }

    void textFont(PFont* font) {
        if (g == nullptr) { return; }
        g->textFont(font);
    }

    void textSize(const float size) {
        if (g == nullptr) { return; }
        g->textSize(size);
    }

    void text(const char* value, const float x, const float y, const float z) {
        text(std::string(value), x, y, z);
    }

    void text(const std::string& text, const float x, const float y, const float z) {
        if (g == nullptr) { return; }
        g->text(text, x, y, z);
    }

    float textWidth(const char c) {
        const auto text = std::string(1, c);
        return textWidth(text);
    }

    float textWidth(const std::string& text) {
        if (g == nullptr) {
            return 0.0f;
        }
        return g->textWidth(text);
    }

    void textAlign(const int alignX, const int alignY) {
        if (g == nullptr) { return; }
        g->textAlign(alignX, alignY);
    }

    float textAscent() {
        if (g == nullptr) {
            return 0.0f;
        }
        return g->textAscent();
    }

    float textDescent() {
        if (g == nullptr) {
            return 0.0f;
        }
        return g->textDescent();
    }

    void textLeading(const float leading) {
        if (g == nullptr) { return; }
        g->textLeading(leading);
    }

    void popMatrix() {
        if (g == nullptr) { return; }
        g->popMatrix();
    }

    void pushMatrix() {
        if (g == nullptr) { return; }
        g->pushMatrix();
    }
    void popStyle() {
        if (g == nullptr) { return; }
        g->popStyle();
    }

    void pushStyle() {
        if (g == nullptr) { return; }
        g->pushStyle();
    }

    void translate(const float x, const float y, const float z) {
        if (g == nullptr) { return; }
        g->translate(x, y, z);
    }

    void rotateX(const float angle) {
        if (g == nullptr) { return; }
        g->rotateX(angle);
    }

    void rotateY(const float angle) {
        if (g == nullptr) { return; }
        g->rotateY(angle);
    }

    void rotateZ(const float angle) {
        if (g == nullptr) { return; }
        g->rotateZ(angle);
    }

    void rotate(const float angle) {
        if (g == nullptr) { return; }
        g->rotate(angle);
    }

    void rotate(const float angle, const float x, const float y, const float z) {
        if (g == nullptr) { return; }
        g->rotate(angle, x, y, z);
    }

    void scale(const float x) {
        if (g == nullptr) { return; }
        g->scale(x);
    }

    void scale(const float x, const float y) {
        if (g == nullptr) { return; }
        g->scale(x, y);
    }

    void scale(const float x, const float y, const float z) {
        if (g == nullptr) { return; }
        g->scale(x, y, z);
    }

    void pixelDensity(const int density) {
        if (g == nullptr) {
            error("`pixelDensity` is only available after `settings()` has finished");
            return;
        }
        g->pixelDensity(density);
    }

    void rectMode(const int mode) {
        if (g == nullptr) { return; }
        g->rectMode(mode);
    }

    void ellipseMode(const int mode) {
        if (g == nullptr) { return; }
        g->ellipseMode(mode);
    }

    void blendMode(const BlendMode mode) {
        if (g == nullptr) { return; }
        g->blendMode(mode);
    }

    void box(const float size) {
        if (g == nullptr) { return; }
        g->box(size);
    }

    void box(const float width, const float height, const float depth) {
        if (g == nullptr) { return; }
        g->box(width, height, depth);
    }

    void sphere(const float size) {
        if (g == nullptr) { return; }
        g->sphere(size);
    }

    void sphere(const float width, const float height, const float depth) {
        if (g == nullptr) { return; }
        g->sphere(width, height, depth);
    }

    void sphereDetail(const int ures, const int vres) {
        if (g == nullptr) { return; }
        g->sphereDetail(ures, vres);
    }

    void sphereDetail(const int res) {
        if (g == nullptr) { return; }
        g->sphereDetail(res);
    }

    void mesh(VertexBuffer* mesh_shape) {
        if (g == nullptr) { return; }
        g->mesh(mesh_shape);
    }

    void shader(PShader* shader) {
        if (g == nullptr) { return; }
        g->shader(shader);
    }

    PShader* loadShader(const std::string& vertex_code, const std::string& fragment_code, const std::string& geometry_code) {
        if (g == nullptr) {
            error("`loadShader` is only available after `settings()` has finished");
            return nullptr;
        }
        return g->loadShader(vertex_code, fragment_code, geometry_code);
    }

    PShader* loadShader(const ShaderSource& shader_source) {
        return loadShader(shader_source.get_vertex_source(),
                          shader_source.get_fragment_source(),
                          shader_source.get_geometry_source());
    }

    void resetShader() {
        if (g == nullptr) { return; }
        g->resetShader();
    }

    void normal(const float x, const float y, const float z, const float w) {
        if (g == nullptr) { return; }
        g->normal(x, y, z, w);
    }

    void beginCamera() {
        if (g == nullptr) { return; }
        g->beginCamera();
    }

    void endCamera() {
        if (g == nullptr) { return; }
        g->endCamera();
    }

    void camera(const float eyeX, const float eyeY, const float eyeZ, const float centerX, const float centerY, const float centerZ, const float upX, const float upY, const float upZ) {
        if (g == nullptr) { return; }
        g->camera(eyeX, eyeY, eyeZ, centerX, centerY, centerZ, upX, upY, upZ);
    }

    void camera() {
        if (g == nullptr) { return; }
        g->camera();
    }

    void frustum(const float left, const float right, const float bottom, const float top, const float near, const float far) {
        if (g == nullptr) { return; }
        g->frustum(left, right, bottom, top, near, far);
    }

    void ortho() {
        if (g == nullptr) { return; }
        g->ortho();
    }

    void ortho(const float left, const float right, const float bottom, const float top, const float near, const float far) {
        if (g == nullptr) { return; }
        g->ortho(left, right, bottom, top, near, far);
    }

    void perspective() {
        if (g == nullptr) { return; }
        g->perspective();
    }

    void perspective(const float fovy, const float aspect, const float near, const float far) {
        if (g == nullptr) { return; }
        g->perspective(fovy, aspect, near, far);
    }

    void printCamera() {
        if (g == nullptr) { return; }
        g->printCamera();
    }

    void printProjection() {
        if (g == nullptr) { return; }
        g->printProjection();
    }

    float modelX(const float x, const float y, const float z) {
        if (g == nullptr) { return 0.0f; }
        return g->modelX(x, y, z);
    }

    float modelY(const float x, const float y, const float z) {
        if (g == nullptr) { return 0.0f; }
        return g->modelY(x, y, z);
    }

    float modelZ(const float x, const float y, const float z) {
        if (g == nullptr) { return 0.0f; }
        return g->modelZ(x, y, z);
    }

    float screenX(const float x, const float y, const float z) {
        if (g == nullptr) { return 0.0f; }
        return g->screenX(x, y, z);
    }

    float screenY(const float x, const float y, const float z) {
        if (g == nullptr) { return 0.0f; }
        return g->screenY(x, y, z);
    }

    float screenZ(const float x, const float y, const float z) {
        if (g == nullptr) { return 0.0f; }
        return g->screenZ(x, y, z);
    }

    void lights() {
        if (g == nullptr) { return; }
        g->lights();
    }

    void noLights() {
        if (g == nullptr) { return; }
        g->noLights();
    }

    void ambientLight(const float r, const float g_val, const float b, const float x, const float y, const float z) {
        if (g == nullptr) { return; }
        g->ambientLight(r, g_val, b, x, y, z);
    }

    void directionalLight(const float r, const float g_val, const float b, const float nx, const float ny, const float nz) {
        if (g == nullptr) { return; }
        g->directionalLight(r, g_val, b, nx, ny, nz);
    }

    void pointLight(const float r, const float g_val, const float b, const float x, const float y, const float z) {
        if (g == nullptr) { return; }
        g->pointLight(r, g_val, b, x, y, z);
    }

    void spotLight(const float r, const float g_val, const float b, const float x, const float y, const float z,
                   const float nx, const float ny, const float nz, const float angle, const float concentration) {
        if (g == nullptr) { return; }
        g->spotLight(r, g_val, b, x, y, z, nx, ny, nz, angle, concentration);
    }

    void lightFalloff(const float constant, const float linear, const float quadratic) {
        if (g == nullptr) { return; }
        g->lightFalloff(constant, linear, quadratic);
    }

    void lightSpecular(const float r, const float g_val, const float b) {
        if (g == nullptr) { return; }
        g->lightSpecular(r, g_val, b);
    }

    void ambient(const float r, const float g_val, const float b) {
        if (g == nullptr) { return; }
        g->ambient(r, g_val, b);
    }

    void specular(const float r, const float g_val, const float b) {
        if (g == nullptr) { return; }
        g->specular(r, g_val, b);
    }

    void emissive(const float r, const float g_val, const float b) {
        if (g == nullptr) { return; }
        g->emissive(r, g_val, b);
    }

    void shininess(const float s) {
        if (g == nullptr) { return; }
        g->shininess(s);
    }

    int displayDensity() {
        if (g == nullptr) { return 0; }
        return g->displayDensity();
    }

    /* additional */

    void flush() {
        if (g == nullptr) { return; }
        g->flush();
    }

    void debug_text(const std::string& text, const float x, const float y) {
        if (g == nullptr) { return; }
        g->debug_text(text, x, y);
    }

    struct DebugEntry {
        std::string label;
        std::string value;
    };

    struct DebugFrame {
        std::vector<DebugEntry> entries;
        glm::vec2               position;
    };

    static DebugFrame debug_frame;

    void debug_begin(float x, float y) {
        debug_frame.entries.clear();
        debug_frame.position = {x, y};
    }

    void debug_print(const std::string& label, const std::string& value) {
        debug_frame.entries.push_back({label, value});
    }

    void debug_end() {
        if (g == nullptr) { return; }
        float           y_offset     = 0.0f;
        constexpr float line_spacing = 10.0f;
        size_t          width        = 0;
        for (const auto& entry: debug_frame.entries) {
            if (entry.label.size() > width) {
                width = entry.label.size();
            }
        }
        for (const auto& entry: debug_frame.entries) {
            g->debug_text(format_label(entry.label, width) + entry.value, debug_frame.position.x, debug_frame.position.y + y_offset);
            y_offset += line_spacing;
        }
    }

    void texture_filter(const TextureFilter filter) {
        if (g == nullptr) { return; }
        g->texture_filter(filter);
    }

    void texture_wrap(const TextureWrap wrap) {
        if (g == nullptr) { return; }
        g->texture_wrap(wrap);
    }

    static void draw_glyph(const int ox, const int oy, const int pixel_size, const uint8_t rows[7]) {
        for (int r = 0; r < 7; r++) {
            const uint8_t m = rows[r];
            for (int c = 0; c < 5; c++) {
                if (m & 1 << (4 - c)) {
                    rect(ox + c * pixel_size, oy + r * pixel_size, pixel_size, pixel_size);
                }
            }
        }
    }

    // 5×7 glyphs (LSB-left masked across 5 bits)
    const uint8_t GLYPH_U[7] = {0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01110};
    const uint8_t GLYPH_M[7] = {0b10001, 0b11011, 0b10101, 0b10001, 0b10001, 0b10001, 0b10001};
    const uint8_t GLYPH_F[7] = {0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b10000};
    const uint8_t GLYPH_E[7] = {0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b11111};
    const uint8_t GLYPH_L[7] = {0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b11111};
    const uint8_t GLYPH_D[7] = {0b11110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b11110};

    void draw_umfeld(int x, const int y, const int pixel_size) {
        const int w = 5 * pixel_size, sp = 1 * pixel_size;
        draw_glyph(x, y, pixel_size, GLYPH_U);
        x += w + sp;
        draw_glyph(x, y, pixel_size, GLYPH_M);
        x += w + sp;
        draw_glyph(x, y, pixel_size, GLYPH_F);
        x += w + sp;
        draw_glyph(x, y, pixel_size, GLYPH_E);
        x += w + sp;
        draw_glyph(x, y, pixel_size, GLYPH_L);
        x += w + sp;
        draw_glyph(x, y, pixel_size, GLYPH_D);
    }
} // namespace umfeld