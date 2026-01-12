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
#include "SDL2DTextureCache.h"

// TODO CLEAN UP!!!

namespace umfeld {
    class PGraphicsSDL2D final : public PGraphics {
        // // TODO remove this
        // void set_color_f(const ColorState& c) const {
        //     if (renderer == nullptr) {
        //         return;
        //     }
        //     SDL_SetRenderDrawColorFloat(renderer, c.r, c.g, c.b, c.a);
        // }
        SDL_Renderer*      renderer{nullptr};
        SDL2DTextureCache* texture_cache{nullptr};

    public:
        explicit PGraphicsSDL2D(SDL_Renderer* renderer) : PGraphics(true),
                                                          renderer(renderer),
                                                          texture_cache(new SDL2DTextureCache(renderer)) {}

        ~PGraphicsSDL2D() override {
            if (shape_renderer != nullptr) {
                delete shape_renderer;
                shape_renderer = nullptr;
            }
            if (texture_cache != nullptr) {
                delete texture_cache;
                texture_cache = nullptr;
            }
        }

        void background_f(const float a, const float b, const float c, const float d = 1.0f) override {
            if (renderer == nullptr) {
                return;
            }
            SDL_SetRenderDrawColorFloat(renderer, a, b, c, d);
            SDL_RenderClear(renderer);
        }

        void init(uint32_t* pixels, const int width, const int height) override {
            this->width  = width;
            this->height = height;
            // framebuffer.width  = width;
            // framebuffer.height = height;
            console("PGraphicsSDL2D initialized with size: ", width, "x", height);
            if (shape_renderer != nullptr) {
                delete shape_renderer;
            }
            shape_renderer = new UShapeRendererSDL2D(renderer, texture_cache);
            shape_renderer->init(this, {});
        }

        void texture(PImage* img) override {
            PGraphics::texture(img);
            if (img != nullptr) {
                texture_update_and_bind(img);
            } else {
                texture_update_and_bind(nullptr);
            }
        }

        int texture_update_and_bind(PImage* img) override {
            if (texture_cache == nullptr) {
                return TEXTURE_NONE;
            }
            return texture_cache->add(img);
        }
    };
} // namespace umfeld
