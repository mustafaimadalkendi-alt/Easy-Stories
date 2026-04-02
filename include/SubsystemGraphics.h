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

#include "UmfeldSDLOpenGL.h" // TODO move to cpp implementation
#include "Umfeld.h"

namespace umfeld {
    inline void print_available_displays() {
        int                  count       = 0;
        const SDL_DisplayID* display_ids = SDL_GetDisplays(&count);
        console("available displays: ");
        for (int i = 0; i < count; ++i) {
            SDL_DisplayID display_ = display_ids[i];
            console("   (", display_, ") ", SDL_GetDisplayName(display_));
        }
    }

    inline void set_fullscreen(SDL_Window* window,
                               const bool  fullscreen,
                               const int   width   = 0,
                               const int   height  = 0,
                               const int   display = DEFAULT) {
        // /**
        // * The structure that defines a display mode.
        // *
        // * \since This struct is available since SDL 3.2.0.
        // *
        // * \sa SDL_GetFullscreenDisplayModes
        // * \sa SDL_GetDesktopDisplayMode
        // * \sa SDL_GetCurrentDisplayMode
        // * \sa SDL_SetWindowFullscreenMode
        // * \sa SDL_GetWindowFullscreenMode
        // */
        // typedef struct SDL_DisplayMode
        // {
        //     SDL_DisplayID displayID;        /**< the display this mode is associated with */
        //     SDL_PixelFormat format;         /**< pixel format */
        //     int w;                          /**< width */
        //     int h;                          /**< height */
        //     float pixel_density;            /**< scale converting size to pixels (e.g. a 1920x1080 mode with 2.0 scale would have 3840x2160 pixels) */
        //     float refresh_rate;             /**< refresh rate (or 0.0f for unspecified) */
        //     int refresh_rate_numerator;     /**< precise refresh rate numerator (or 0 for unspecified) */
        //     int refresh_rate_denominator;   /**< precise refresh rate denominator */
        //
        //     SDL_DisplayModeData *internal;  /**< Private */
        //
        // } SDL_DisplayMode;

        static int windowed_w = 0;
        static int windowed_h = 0;

        if (!fullscreen) {
            // restore windowed mode using the saved pre-fullscreen size
            const int restore_w = windowed_w > 0 ? windowed_w : static_cast<int>(umfeld::width);
            const int restore_h = windowed_h > 0 ? windowed_h : static_cast<int>(umfeld::height);
            console("switching to windowed: ", restore_w, "×", restore_h);
            SDL_SetWindowFullscreen(window, false);
            SDL_SetWindowSize(window, restore_w, restore_h);
            umfeld::width  = restore_w;
            umfeld::height = restore_h;
            return;
        }

        // save current windowed size before entering fullscreen
        windowed_w = static_cast<int>(umfeld::width);
        windowed_h = static_cast<int>(umfeld::height);

        print_available_displays();

        const SDL_DisplayID display_id = display == DEFAULT ? SDL_GetPrimaryDisplay() : display;
        const int           target_w   = width > 0 ? width : static_cast<int>(umfeld::width);
        const int           target_h   = height > 0 ? height : static_cast<int>(umfeld::height);

        // SDL3 requires a mode pointer returned by SDL (with internal data populated).
        // Enumerate available fullscreen modes and find the closest match.
        int                    count     = 0;
        SDL_DisplayMode**      modes     = SDL_GetFullscreenDisplayModes(display_id, &count);
        const SDL_DisplayMode* best_mode = nullptr;
        if (modes && count > 0) {
            int best_diff = INT_MAX;
            for (int i = 0; i < count; ++i) {
                const int diff = abs(modes[i]->w - target_w) + abs(modes[i]->h - target_h);
                if (diff < best_diff) {
                    best_diff = diff;
                    best_mode = modes[i];
                }
            }
        }

        if (best_mode) {
            console("switching to fullscreen: (", display_id, ") ", best_mode->w, "×", best_mode->h);
            umfeld::width  = best_mode->w;
            umfeld::height = best_mode->h;
        } else {
            console("switching to fullscreen: (", display_id, ") desktop mode (no matching mode found for ", target_w, "×", target_h, ")");
            umfeld::width  = target_w;
            umfeld::height = target_h;
        }
        SDL_SetWindowFullscreenMode(window, best_mode); // nullptr = desktop mode
        SDL_SetWindowFullscreen(window, true);
        SDL_free(modes);
    }

    inline void center_display(SDL_Window* window) {
        int mDisplayLocation;
        if (config.display() == DEFAULT) {
            mDisplayLocation = SDL_WINDOWPOS_CENTERED;
        } else {
            int mNumDisplays = 0;
            SDL_GetDisplays(&mNumDisplays);
            if (config.display() >= mNumDisplays) {
                error("display index '", config.display(), "' out of range. ",
                      mNumDisplays, " display", mNumDisplays > 1 ? "s are" : " is",
                      " available. using default display.");
                mDisplayLocation = SDL_WINDOWPOS_CENTERED;
            } else {
                mDisplayLocation = SDL_WINDOWPOS_CENTERED_DISPLAY(config.display());
            }
        }
        SDL_SetWindowPosition(window, mDisplayLocation, mDisplayLocation);
    }
} // namespace umfeld