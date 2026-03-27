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

#pragma once

#include <SDL3/SDL.h>
#include <unordered_map>
#include <unordered_set>

#include "PImage.h"

namespace umfeld {
    class SDL2DTextureCache {
        const SDL_PixelFormat                 SDL_PIXEL_FORMAT = SDL_PIXELFORMAT_ABGR8888; // correct: uint32_t 0xAABBGGRR = RGBA bytes in memory (little-endian)
        SDL_Renderer*                         renderer;
        int                                   texture_id_counter{1};
        std::unordered_map<int, SDL_Texture*> cache;        // O(1) lookup by texture_id
        std::unordered_set<int>               external_ids; // textures owned externally (not destroyed by cache)

        // memory management constants for constrained systems
#ifdef SYSTEM_PSP
        static constexpr size_t MAX_CACHED_TEXTURES = 64;    // Reduced for PSP
#else
        static constexpr size_t MAX_CACHED_TEXTURES = 256;   // Limit texture cache size
#endif
        static constexpr int    MAX_TEXTURE_ID      = 65535; // Prevent ID overflow

        // check if value is power of two
        static bool is_power_of_two(const int value) {
            return value > 0 && (value & (value - 1)) == 0;
        }

    public:
        explicit SDL2DTextureCache(SDL_Renderer* renderer) : renderer(renderer) {}

        ~SDL2DTextureCache() {
            // clean up all cached textures (skip externally-owned ones)
            for (auto& [id, texture]: cache) {
                if (texture && external_ids.find(id) == external_ids.end()) {
                    SDL_DestroyTexture(texture);
                }
            }
            cache.clear();
            external_ids.clear();
        }

        int add(PImage* image, const bool validate_cached = true) {
            if (image == nullptr) {
                return TEXTURE_NONE;
            }

            // check if already cached
            if (image->texture_id != TEXTURE_NOT_GENERATED) {
                if (validate_cached && cache.find(image->texture_id) != cache.end()) {
                    // already in cache, return existing ID
                    return image->texture_id;
                }
                // was removed from cache or validation skipped, reset for regeneration
                image->texture_id = TEXTURE_NOT_GENERATED;
            }

            // Safety check: prevent cache from growing unbounded on constrained systems
            if (cache.size() >= MAX_CACHED_TEXTURES) {
                // Cache is full
                // For now, clear the cache to allow new textures to be added.
                // This is a simple eviction strategy. A more sophisticated one would use LRU.
                warning_in_function_once("texture cache full (", MAX_CACHED_TEXTURES, "), clearing cache");
                for (auto& [id, tex]: cache) {
                    if (tex) {
                        SDL_DestroyTexture(tex);
                    }
                }
                cache.clear();
                // When cache is cleared, all previously generated texture IDs become invalid.
                // We MUST reset the counter to ensure we don't eventually overflow it,
                // and because PImage objects only know they need to re-add if their id is not in cache (if validate_cached=true)
                // or if we reset their id.
                texture_id_counter = 1;

#ifdef SYSTEM_PSP
                // Aggressively hint to the OS that we cleared memory if possible
                // (No direct way in SDL, but clearing cache is good)
#endif
            }

            // Safety check: prevent texture ID overflow
            if (texture_id_counter >= MAX_TEXTURE_ID) {
                // Reset counter and clear old textures to reclaim IDs
                // This is a rare edge case for long-running applications
                warning_in_function_once("texture ID counter overflow, clearing cache");
                for (auto& [id, tex]: cache) {
                    if (tex) {
                        SDL_DestroyTexture(tex);
                    }
                }
                cache.clear();
                texture_id_counter = 1;
            }

            // Check for power-of-two dimensions (required on PSP, recommended on other platforms)
            const int img_width  = static_cast<int>(image->width);
            const int img_height = static_cast<int>(image->height);
            if (!is_power_of_two(img_width) || !is_power_of_two(img_height)) {
#ifdef SYSTEM_PSP
                // PSP hardware requires POT textures - this will likely fail or render incorrectly
                warning_in_function_once("texture size ", img_width, "x", img_height, "px is not power-of-two. PSP requires POT textures (8,16,32,64,128,256,512).");
                return TEXTURE_NONE;
#endif
            }

#ifdef SYSTEM_PSP
            // PSP max texture size is 512x512
            if (img_width > 512 || img_height > 512) {
                warning_in_function_once("texture size ", img_width, "x", img_height, "px exceeds PSP maximum of 512x512.");
                return TEXTURE_NONE;
            }
#endif

            // create new texture
            SDL_Texture* texture = create_SDL_Texture_from_PImage(*image);
            if (texture) {
                const int id      = texture_id_counter++;
                image->texture_id = id;
                cache[id]         = texture;
                return id;
            }

            return TEXTURE_NONE;
        }

        SDL_Texture* get(const int texture_id) const {
            // TODO a little worried about performance here
            const auto it = cache.find(texture_id);
            return (it != cache.end()) ? it->second : nullptr;
        }

        void remove(const int texture_id) {
            const auto it = cache.find(texture_id);
            if (it != cache.end()) {
                if (it->second && external_ids.find(texture_id) == external_ids.end()) {
                    SDL_DestroyTexture(it->second);
                }
                cache.erase(it);
                external_ids.erase(texture_id);
            }
        }

        /**
         * Register an externally-owned SDL_Texture in the cache without taking ownership.
         * The caller is responsible for destroying the texture; the cache will not destroy it.
         * Returns the texture_id assigned (or existing id if already present).
         */
        int add_existing(PImage* image, SDL_Texture* sdl_texture) {
            if (image == nullptr || sdl_texture == nullptr) {
                return TEXTURE_NONE;
            }
            // already registered in this cache
            if (image->texture_id != TEXTURE_NOT_GENERATED) {
                if (cache.find(image->texture_id) != cache.end()) {
                    return image->texture_id;
                }
            }
            const int id      = texture_id_counter++;
            image->texture_id = id;
            cache[id]         = sdl_texture;
            external_ids.insert(id);
            return id;
        }

        void update(const PImage* image) const {
            if (image == nullptr || image->texture_id == TEXTURE_NOT_GENERATED) {
                return;
            }
            SDL_Texture* texture = get(image->texture_id);
            if (texture && image->pixels) {
                const int pitch = static_cast<int>(image->width) * sizeof(uint32_t);
                SDL_UpdateTexture(texture, nullptr, image->pixels, pitch);
            }
        }

        [[nodiscard]] size_t size() const { return cache.size(); }

        /**
         * Creates an SDL_Texture from a PImage.
         * Note: SDL_Texture lives on the GPU, so a copy is always required.
         * For frequent updates, consider using SDL_TEXTUREACCESS_STREAMING with SDL_LockTexture/SDL_UnlockTexture.
         * Caller must call SDL_DestroyTexture() when done.
         * @param image The source PImage
         * @return SDL_Texture pointer or nullptr on failure
         */
        SDL_Texture* create_SDL_Texture_from_PImage(const PImage& image) const {
            if (!renderer || !image.pixels || image.width <= 0 || image.height <= 0) {
                return nullptr;
            }

            const int _width  = static_cast<int>(image.width);
            const int _height = static_cast<int>(image.height);

            // create a streaming texture for potential future updates
            SDL_Texture* texture = SDL_CreateTexture(
                renderer,
                SDL_PIXEL_FORMAT,
                SDL_TEXTUREACCESS_STREAMING,
                _width, _height);

            if (!texture) {
                return nullptr;
            }

            // upload pixel data to texture
            const int pitch = _width * sizeof(uint32_t);
            if (!SDL_UpdateTexture(texture, nullptr, image.pixels, pitch)) {
                SDL_DestroyTexture(texture);
                return nullptr;
            }

            return texture;
        }
    };
} // namespace umfeld