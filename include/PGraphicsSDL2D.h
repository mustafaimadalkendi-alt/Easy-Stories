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

#include <SDL3/SDL.h>

#include "PGraphics.h"
#include "UShapeRendererSDL2D.h"

// TODO CLEAN UP!!!

namespace umfeld {

    class PGraphicsSDL2D final : public PGraphics {
        // TODO remove this
        void set_color_f(const ColorState& c) const {
            if (renderer == nullptr) {
                return;
            }
            SDL_SetRenderDrawColorFloat(renderer, c.r, c.g, c.b, c.a);
        }

    public:
        explicit PGraphicsSDL2D(SDL_Renderer* renderer) : PGraphics(true), renderer(renderer) {}

        // void strokeWeight(float weight) override {}

        void background_f(const float a, const float b, const float c, const float d = 1.0f) override {
            if (renderer == nullptr) {
                return;
            }
            SDL_SetRenderDrawColorFloat(renderer, a, b, c, d);
            SDL_RenderClear(renderer);
        }

        // void rect(const float x, const float y, const float width, const float height) override {
        //     if (renderer == nullptr) {
        //         return;
        //     }
        //     SDL_FRect r;
        //     r.x = x;
        //     r.y = y;
        //     r.w = width;
        //     r.h = height;
        //     if (color_stroke.active) {
        //         set_color_f(color_stroke);
        //         SDL_RenderRect(renderer, &r);
        //     }
        //     if (color_fill.active) {
        //         set_color_f(color_fill);
        //         SDL_RenderFillRect(renderer, &r);
        //     }
        // }

        // // TODO remove these in favour of begin-end shape
        // void line(const float x1, const float y1, const float x2, const float y2) override {
        //     if (renderer == nullptr) {
        //         return;
        //     }
        //     if (color_stroke.active) {
        //         set_color_f(color_stroke);
        //         SDL_RenderLine(renderer, x1, y1, x2, y2);
        //     }
        // }

        // TODO remove these in favour of begin-end shape
        void triangle(float x1, float y1, float z1, float x2, float y2, float z2, float x3, float y3, float z3) override {
            // TODO this is just a proof of concept
            // TODO implement z-coordinates
            // TODO implement texture
            if (color_fill.active) {
                SDL_Vertex vert[3];
                vert[0].position.x = x1;
                vert[0].position.y = y1;
                vert[0].color.r    = color_fill.r;
                vert[0].color.g    = color_fill.g;
                vert[0].color.b    = color_fill.b;
                vert[0].color.a    = color_fill.a;
                vert[1].position.x = x2;
                vert[1].position.y = y2;
                vert[1].color.r    = color_fill.r;
                vert[1].color.g    = color_fill.g;
                vert[1].color.b    = color_fill.b;
                vert[1].color.a    = color_fill.a;
                vert[2].position.x = x3;
                vert[2].position.y = y3;
                vert[2].color.r    = color_fill.r;
                vert[2].color.g    = color_fill.g;
                vert[2].color.b    = color_fill.b;
                vert[2].color.a    = color_fill.a;
                set_color_f(color_fill);
                SDL_RenderGeometry(renderer, nullptr, vert, 3, nullptr, 0);
            }
            if (color_stroke.active) {
                SDL_FPoint vert[4];
                vert[0].x = x1;
                vert[0].y = y1;
                vert[1].x = x2;
                vert[1].y = y2;
                vert[2].x = x3;
                vert[2].y = y3;
                vert[3].x = x1;
                vert[3].y = y1;
                set_color_f(color_stroke);
                SDL_RenderLines(renderer, vert, 4);
            }
        }

        // TODO remove these in favour of begin-end shape
        void point(const float x, const float y, float z = 0.0f) override {
            if (renderer == nullptr) {
                return;
            }
            if (color_stroke.active) {
                set_color_f(color_stroke);
                SDL_RenderPoint(renderer, x, y);
            }
        }

        // void beginShape(int shape = POLYGON) override {}
        // void endShape(bool close_shape = false) override {
        //     // SDL_RenderGeometryRaw(SDL_Renderer *renderer,
        //     //                                    SDL_Texture *texture,
        //     //                                    const float *xy, int xy_stride,
        //     //                                    const SDL_FColor *color, int color_stride,
        //     //                                    const float *uv, int uv_stride,
        //     //                                    int num_vertices,
        //     //                                    const void *indices, int num_indices, int size_indices);
        // }
        //
        // void vertex(float x, float y, float z = 0.0f) override {}
        // void vertex(float x, float y, float z, float u, float v) override {}
        // PFont* loadFont(const std::string& file, float size) override { return nullptr; }
        void textFont(PFont* font) override {}
        void textSize(float size) override {}
        void text(const char* value, const float x, const float y, float z = 0.0f) override {
            if (renderer == nullptr) {
                return;
            }
            if (color_fill.active) {
                set_color_f(color_fill);
                SDL_RenderDebugText(renderer, x, y, value);
            }
        }

        float textWidth(const std::string& text) override { return 0; }

        // PImage* loadImage(const std::string& filename, bool use_relative_path) override {
        //     // auto* img = new PImage(filename);
        //     //
        //     // // Create SDL texture (RGBA channels)
        //     // SDL_Texture* texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, TEXTURE_WIDTH, TEXTURE_HEIGHT);
        //     // if (!texture) {
        //     //     std::cerr << "Failed to create texture! SDL_Error: " << SDL_GetError() << std::endl;
        //     // }
        //     //
        //     // // Upload pixel data to the texture
        //     // SDL_UpdateTexture(texture, NULL, pixels, img->width * sizeof(uint32_t));
        //     //
        //     // // Draw the texture
        //     // SDL_RenderTexture(renderer, texture, NULL, NULL); // Fullscreen
        //     //
        //     return nullptr;
        // }

        void image(PImage* img, float x, float y, float w, float h) override {}
        void image(PImage* img, float x, float y) override {}
        void texture(PImage* img) override {}
        // void popMatrix() override {}
        // void pushMatrix() override {}
        // void translate(float x, float y, float z = 0.0f) override {}
        // void rotateX(float angle) override {}
        // void rotateY(float angle) override {}
        // void rotateZ(float angle) override {}
        // void rotate(float angle) override {}
        // void rotate(float angle, float x, float y, float z) override {}
        // void scale(float x) override {}
        // void scale(float x, float y) override {}
        // void scale(float x, float y, float z) override {}
        // void pixelDensity(int density) override {}
        // void hint(uint16_t property) override {}
        // void text_str(const std::string& text, float x, float y, float z = 0.0f) override {}
        // void beginDraw() override {}
        // void endDraw() override {}
        // void mesh(VertexBuffer* mesh_shape) override { /* TODO implement */ }

        void init(uint32_t* pixels, const int width, const int height) override {
            this->width  = width;
            this->height = height;
            // framebuffer.width  = width;
            // framebuffer.height = height;
            console("PGraphicsSDL2D initialized with size: ", width, "x", height);
            shape_renderer = new UShapeRendererSDL2D(renderer);
            shape_renderer->init(this, {});
        }

    private:
        SDL_Renderer* renderer;

        static constexpr int   ELLIPSE_NUM_SEGMENTS   = 32;
        [[maybe_unused]] float fPointSize             = 1;
        [[maybe_unused]] float fStrokeWeight          = 1;
        [[maybe_unused]] bool  fEnabledTextureInShape = false;
        [[maybe_unused]] bool  fShapeBegun            = false;
        [[maybe_unused]] int   fEllipseDetail         = 32;
        [[maybe_unused]] int   fBezierDetail          = 20;
        [[maybe_unused]] int   fPixelDensity          = 1;
        [[maybe_unused]] int   fPreviousFBO{};
    };
} // namespace umfeld
