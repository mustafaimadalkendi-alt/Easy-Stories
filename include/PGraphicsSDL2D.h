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

namespace umfeld {
    class PGraphicsSDL2D final : public PGraphics {
        SDL_Renderer*      renderer{nullptr};
        SDL2DTextureCache* texture_cache{nullptr};
        SDL_Texture*       render_target{nullptr}; // non-null when this is an offscreen buffer

    public:
        explicit PGraphicsSDL2D(SDL_Renderer* renderer, bool render_to_offscreen) : PGraphics(true),
                                                                                     renderer(renderer),
                                                                                     texture_cache(new SDL2DTextureCache(renderer)) {
            this->render_to_offscreen = render_to_offscreen;
        }

        ~PGraphicsSDL2D() override {
            if (shape_renderer != nullptr) {
                delete shape_renderer;
                shape_renderer = nullptr;
            }
            if (render_target != nullptr) {
                SDL_DestroyTexture(render_target);
                render_target = nullptr;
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
            console("PGraphicsSDL2D initialized with size: ", width, "x", height);
            if (shape_renderer != nullptr) {
                delete shape_renderer;
                shape_renderer = nullptr;
            }
            shape_renderer = new UShapeRendererSDL2D(renderer, texture_cache);
            shape_renderer->init(this, {});

            if (render_to_offscreen) {
                if (render_target != nullptr) {
                    SDL_DestroyTexture(render_target);
                }
                render_target = SDL_CreateTexture(renderer,
                                                  SDL_PIXELFORMAT_RGBA8888,
                                                  SDL_TEXTUREACCESS_TARGET,
                                                  width, height);
                if (render_target == nullptr) {
                    error("PGraphicsSDL2D: failed to create render target texture: ", SDL_GetError());
                } else {
                    SDL_SetTextureBlendMode(render_target, SDL_BLENDMODE_BLEND);
                    console("PGraphicsSDL2D: render target texture created (", width, "x", height, ")");
                }
            }
        }

        void beginDraw() override {
            if (render_to_offscreen && render_target != nullptr) {
                SDL_SetRenderTarget(renderer, render_target);
            }
            PGraphics::beginDraw();
        }

        void endDraw() override {
            PGraphics::endDraw();
            if (render_to_offscreen && render_target != nullptr) {
                SDL_SetRenderTarget(renderer, nullptr);
            }
        }

        void texture(PImage* img) override {
            // NOTE can handle nullptr
            PGraphics::texture(img);
            texture_update_and_bind(img);
        }

        int texture_update_and_bind(PImage* img) override {
            if (texture_cache == nullptr) {
                return TEXTURE_NONE;
            }
            if (img == nullptr) {
                return TEXTURE_NONE;
            }
            // if img is another offscreen PGraphicsSDL2D, register its render target in our cache
            if (auto* pg = dynamic_cast<PGraphicsSDL2D*>(img)) {
                if (pg->render_target != nullptr) {
                    if (img->texture_id != TEXTURE_NOT_GENERATED) {
                        if (texture_cache->get(img->texture_id) != nullptr) {
                            return img->texture_id;
                        }
                        img->texture_id = TEXTURE_NOT_GENERATED; // not in our cache, re-register
                    }
                    return texture_cache->add_existing(img, pg->render_target);
                }
            }
            return texture_cache->add(img);
        }

        void upload_texture(PImage* img, const uint32_t* pixel_data, int width, int height, int offset_x, int offset_y) override {
            if (texture_cache == nullptr || img == nullptr) {
                return;
            }
            texture_cache->update(img);
        }

        void delete_texture(PImage* img) override {
            if (img == nullptr || img->texture_id == TEXTURE_NOT_GENERATED) {
                return;
            }
            if (texture_cache != nullptr) {
                texture_cache->remove(img->texture_id);
            }
            img->texture_id = TEXTURE_NOT_GENERATED;
        }

        std::string name() override { return render_to_offscreen ? "PGraphicsSDL2D (offscreen)" : "PGraphicsSDL2D"; }
    };
} // namespace umfeld
