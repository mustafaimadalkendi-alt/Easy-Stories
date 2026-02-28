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
#include <SDL3/SDL_camera.h>

#include "Umfeld.h"
#include "PImage.h"

namespace umfeld {
    class CaptureSDL : public PImage {
        static bool our_camera_initialized;
        SDL_Camera* camera_device = nullptr;

        static void intialize_sdl_camera_subsystem() {
            if (!our_camera_initialized) {
                if (!SDL_InitSubSystem(SDL_INIT_CAMERA)) {
                    error_in_function("couldn't initialize SDL camera: ", SDL_GetError());
                }
                our_camera_initialized = true;
            }
        }

        void update_image_properties(const int buffer_width, const int buffer_height) {
            const int length = buffer_width * buffer_height;
            if (length <= 0) {
                warning_in_function("invalid camera image size: ", buffer_width, "x", buffer_height);
            }
            pixels                = new uint32_t[length]{0x00000000};
            clean_up_pixel_buffer = true;
            width                 = static_cast<float>(buffer_width);
            height                = static_cast<float>(buffer_height);
        }

    public:
        float       fps    = 0.0f;
        std::string device = {};
        uint32_t    sdl_id = 0;

        static std::vector<std::string> list() {
            intialize_sdl_camera_subsystem();

            std::vector<std::string> camera_names;

            const SDL_CameraID* devices  = nullptr;
            int                 devcount = 0;

            devices = SDL_GetCameras(&devcount);
            if (devices == nullptr) {
                error_in_function("couldn't enumerate camera devices: ", SDL_GetError());
                return {};
            }
            if (devcount == 0) {
                error_in_function("couldn't find any camera devices.");
                return {};
            }

            console("found camera devices: ", devcount);
            for (int i = 0; i < devcount; ++i) {
                const char* name = SDL_GetCameraName(devices[i]);
                console("    camera ", i, ": ID=", devices[i], " name='", name ? name : "unknown", "'");

                int              format_count = 0;
                SDL_CameraSpec** camera_specs = SDL_GetCameraSupportedFormats(devices[i], &format_count);
                for (int j = 0; j < format_count; ++j) {
                    const SDL_CameraSpec* spec = camera_specs[j];
                    console("        format=", to_hex(static_cast<uint32_t>(spec->format)), " ", spec->width, "x", spec->height, " framerate=", spec->framerate_numerator, "/", spec->framerate_denominator);
                }

                camera_names.emplace_back(name ? name : "Unknown");
            }
            return camera_names;
        }

        bool open(const std::string& camera_name, const SDL_CameraSpec* camera_spec = nullptr) {
            intialize_sdl_camera_subsystem();

            SDL_CameraID* devices  = nullptr;
            int           devcount = 0;

            devices = SDL_GetCameras(&devcount);
            if (devices == nullptr) {
                console("couldn't enumerate camera devices: ", SDL_GetError());
                return false;
            }
            if (devcount == 0) {
                console("couldn't find any camera devices! Please connect a camera and try again.");
                return false;
            }

            console("found camera devices: ", devcount);
            for (int i = 0; i < devcount; ++i) {
                const char* name = SDL_GetCameraName(devices[i]);
                console("    camera ", i, ": ID=", devices[i], " name='", name ? name : "unknown", "'");
            }

            int    camera_index  = -1;
            Uint32 camera_sdl_id = 0;
            for (int i = 0; i < devcount; ++i) {
                if (equals(SDL_GetCameraName(devices[i]), camera_name)) {
                    camera_index  = i;
                    camera_sdl_id = devices[i];
                    break;
                }
            }

            if (camera_index == -1) {
                console("Couldn't find camera with name '", camera_name, "'!");
                SDL_free(devices);
                return false;
            }

            // just take the first thing we see in any format it wants.
            camera_device = SDL_OpenCamera(devices[camera_index], camera_spec);
            SDL_free(devices);

            if (camera_device == nullptr) {
                console("couldn't open camera: ", SDL_GetError());
                return false;
            }

            SDL_CameraSpec spec;
            if (!SDL_GetCameraFormat(camera_device, &spec)) {
                console("couldn't get camera format: ", SDL_GetError());
                return false;
            }
            console("camera opened with format=", to_hex(static_cast<uint32_t>(spec.format)), " ", spec.width, "x", spec.height, " framerate=", spec.framerate_numerator, "/", spec.framerate_denominator);
            update_image_properties(spec.width, spec.height);

            fps    = static_cast<float>(spec.framerate_numerator) / static_cast<float>(spec.framerate_denominator);
            device = camera_name;
            sdl_id = camera_sdl_id;

            return true;
        }

        bool close() {
            if (camera_device) {
                SDL_CloseCamera(camera_device);
                camera_device = nullptr;
                return true;
            }
            return false;
        }

        void shutdown() {
            if (camera_device) {
                SDL_CloseCamera(camera_device);
                camera_device = nullptr;
            }
            // SDL_QuitSubSystem(SDL_INIT_CAMERA);
        }

        bool update(PGraphics* graphics = g) {
            if (!our_camera_initialized) {
                return false;
            }
            if (!camera_device) {
                return false;
            }

            SDL_Surface* frame       = nullptr;
            SDL_Surface* latest      = nullptr;
            Uint64       timestampNS = 0;

            /* drain all buffered frames, keep only the last */
            while ((frame = SDL_AcquireCameraFrame(camera_device, &timestampNS)) != nullptr) {
                if (latest) {
                    SDL_ReleaseCameraFrame(camera_device, latest);
                }
                latest = frame;
            }

            /* process latest frame only */
            if (latest) {
                SDL_Surface* converted = SDL_ConvertSurface(latest, SDL_PIXELFORMAT_ABGR8888);
                if (converted) {
                    // ensure image matches converted size
                    if (static_cast<int>(width) != converted->w || static_cast<int>(height) != converted->h) {
                        delete[] pixels;
                        update_image_properties(converted->w, converted->h);
                    }
                    SDL_LockSurface(converted);
                    memcpy(pixels, converted->pixels, converted->w * converted->h * sizeof(uint32_t));
                    graphics->upload_texture(this, pixels, static_cast<int>(width), static_cast<int>(height), 0, 0);
                    // camera_image->update(graphics, static_cast<uint32_t*>(converted->pixels));
                    SDL_UnlockSurface(converted);
                } else {
                    warning("SDL_ConvertSurface failed: ", SDL_GetError());
                }
                SDL_DestroySurface(converted);
                SDL_ReleaseCameraFrame(camera_device, latest);
                return true;
            }
            return false;

            // Uint64       timestampNS = 0;
            // SDL_Surface* frame       = SDL_AcquireCameraFrame(camera_device, &timestampNS);
            // if (frame) {
            //     // convert the incoming surface to ABGR8888 which matches PImage's ABGR packing
            //     SDL_Surface* converted = SDL_ConvertSurface(frame, SDL_PIXELFORMAT_ABGR8888);
            //     if (converted) {
            //         // ensure image matches converted size
            //         if (static_cast<int>(width) != converted->w || static_cast<int>(height) != converted->h) {
            //             delete[] pixels;
            //             update_image_properties(converted->w, converted->h);
            //         }
            //         SDL_LockSurface(converted);
            //         memcpy(pixels, converted->pixels, converted->w * converted->h * sizeof(uint32_t));
            //         graphics->upload_texture(this, pixels, static_cast<int>(width), static_cast<int>(height), 0, 0);
            //         // camera_image->update(graphics, static_cast<uint32_t*>(converted->pixels));
            //         SDL_UnlockSurface(converted);
            //     } else {
            //         warning("SDL_ConvertSurface failed: ", SDL_GetError());
            //     }
            //     SDL_DestroySurface(converted);
            //     SDL_ReleaseCameraFrame(camera_device, frame);
            //     return true;
            // }
            // return false;
        }

        bool sdl_event(const SDL_Event& event) const {
            if (!our_camera_initialized) {
                return false;
            }
            if (camera_device == nullptr) {
                return false;
            }

            if (event.type == SDL_EVENT_CAMERA_DEVICE_APPROVED) {
                console("camera use approved by user: ID=", event.cdevice.which);
                if (event.cdevice.which == SDL_GetCameraID(camera_device)) {
                    console("  -> this camera was approved");
                }
            } else if (event.type == SDL_EVENT_CAMERA_DEVICE_DENIED) {
                console("camera use denied by user: ID=", event.cdevice.which);
                // } else {
                //     console("event: ", to_hex(event.type));
            } else if (event.type == SDL_EVENT_CAMERA_DEVICE_REMOVED) {
                console("camera device removed: ID=", event.cdevice.which);
                if (event.cdevice.which == SDL_GetCameraID(camera_device)) {
                    console("  -> this camera was removed");
                }
            } else if (event.type == SDL_EVENT_CAMERA_DEVICE_ADDED) {
                console("camera device added: ID=", event.cdevice.which);
            }
            return false;
        }
    };
} // namespace umfeld
