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

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#define STB_IMAGE_RESIZE_IMPLEMENTATION
#include "stb_image_resize2.h"

#include "Umfeld.h"
#include "PImage.h"
#include "PGraphics.h"
#include "UmfeldFunctionsAdditional.h"

using namespace umfeld;

/* deep copy constructor */
PImage::PImage(const PImage& other)
    : width(other.width),
      height(other.height),
      pixels(nullptr),
      flip_y_texcoords(other.flip_y_texcoords),
      texture_id(TEXTURE_NOT_GENERATED), // we allocate our own buffer
      auto_generate_mipmap(other.auto_generate_mipmap),
      clean_up_pixel_buffer(true),
      texture_wrap(other.texture_wrap),
      texture_wrap_dirty(other.texture_wrap_dirty),
      texture_filter(other.texture_filter),
      texture_filter_dirty(other.texture_filter_dirty) { // do not copy GPU handle
    const int len = static_cast<int>(width * height);
    if (other.pixels && len > 0) {
        pixels = new uint32_t[len];
        std::memcpy(pixels, other.pixels, len * sizeof(uint32_t));
    }
}

PImage::PImage(const PImage* other) : PImage(other ? *other : PImage()) {}

// deep copy assignment
PImage& PImage::operator=(const PImage& other) {
    if (this == &other) {
        return *this;
    }
    // Release current
    if (pixels && clean_up_pixel_buffer) {
        delete[] pixels;
    }
    width  = other.width;
    height = other.height;

    const int len = static_cast<int>(width * height);
    pixels        = nullptr;
    if (other.pixels && len > 0) {
        pixels = new uint32_t[len];
        std::memcpy(pixels, other.pixels, len * sizeof(uint32_t));
    }

    auto_generate_mipmap  = other.auto_generate_mipmap;
    clean_up_pixel_buffer = true;
    texture_wrap          = other.texture_wrap;
    texture_wrap_dirty    = other.texture_wrap_dirty;
    texture_filter        = other.texture_filter;
    texture_filter_dirty  = other.texture_filter_dirty;
    flip_y_texcoords      = other.flip_y_texcoords;
    texture_id            = TEXTURE_NOT_GENERATED; // force re-upload if needed
    return *this;
}

// move constructor
PImage::PImage(PImage&& other) noexcept
    : width(other.width),
      height(other.height),
      pixels(other.pixels),
      flip_y_texcoords(other.flip_y_texcoords),
      texture_id(other.texture_id),
      auto_generate_mipmap(other.auto_generate_mipmap),
      clean_up_pixel_buffer(other.clean_up_pixel_buffer),
      texture_wrap(other.texture_wrap),
      texture_wrap_dirty(other.texture_wrap_dirty),
      texture_filter(other.texture_filter),
      texture_filter_dirty(other.texture_filter_dirty) {
    other.width = other.height  = 0;
    other.pixels                = nullptr;
    other.clean_up_pixel_buffer = false;
    other.texture_id            = TEXTURE_NOT_GENERATED;
}

// move assignment
PImage& PImage::operator=(PImage&& other) noexcept {
    if (this == &other) {
        return *this;
    }
    if (pixels && clean_up_pixel_buffer) {
        delete[] pixels;
    }
    width                 = other.width;
    height                = other.height;
    pixels                = other.pixels;
    auto_generate_mipmap  = other.auto_generate_mipmap;
    clean_up_pixel_buffer = other.clean_up_pixel_buffer;
    texture_wrap          = other.texture_wrap;
    texture_wrap_dirty    = other.texture_wrap_dirty;
    texture_filter        = other.texture_filter;
    texture_filter_dirty  = other.texture_filter_dirty;
    flip_y_texcoords      = other.flip_y_texcoords;
    texture_id            = other.texture_id;

    other.width = other.height  = 0;
    other.pixels                = nullptr;
    other.clean_up_pixel_buffer = false;
    other.texture_id            = TEXTURE_NOT_GENERATED;
    return *this;
}

/**
* @brief minimal constructor for PImage. does not initialize any data.
*/
PImage::PImage() : width(0),
                   height(0),
                   pixels(nullptr) {}

/**
 *
 * @param width image width in pixels
 * @param height image height in pixels
 */
PImage::PImage(const int width, const int height) : width(static_cast<float>(width)),
                                                    height(static_cast<float>(height)),
                                                    pixels(nullptr) {
    const int length = width * height;
    if (length <= 0) {
        return;
    }
    pixels                = new uint32_t[length]{0x00000000};
    clean_up_pixel_buffer = true;
    PImage::init(pixels, width, height);
}

PImage::PImage(const uint8_t* raw_byte_pixel_data, const int width, const int height, const uint8_t channels) : width(static_cast<float>(width)),
                                                                                                                height(static_cast<float>(height)),
                                                                                                                pixels(nullptr) {
    if (width <= 0 || height <= 0) {
        error("failed to create image. dimension is not valid: width=", width, ", height=", height, ". must be greater than 0");
        return;
    }
    if (raw_byte_pixel_data != nullptr) {
        const int requested_channels = channels;
        pixels                       = convert_bytes_to_pixels(static_cast<int>(this->width), static_cast<int>(this->height), channels, raw_byte_pixel_data);
        if (requested_channels != channels) {
            warning("unsupported image channels, defaulting to RGBA forcing 4 color channels.");
        }
        PImage::init(pixels, static_cast<int>(this->width), static_cast<int>(this->height));
    } else {
        error("failed to create image. raw byte data is null");
        return;
    }
}

PImage::PImage(const uint8_t* raw_byte_data, const uint32_t length) : width(0),
                                                                      height(0),
                                                                      pixels(nullptr) {
    int      _width              = 0;
    int      _height             = 0;
    int      _channels           = 0;
    uint8_t* raw_pixel_byte_data = stbi_load_from_memory(raw_byte_data, static_cast<int>(length), &_width, &_height, &_channels, 0);
    if (_width <= 0 || _height <= 0) {
        warning_in_function("failed to load image. dimension is not valid: width=", _width, ", height=", _height, ". should be greater than 0");
    }
    pixels = convert_bytes_to_pixels(_width, _height, _channels, raw_pixel_byte_data);
    PImage::init(pixels, _width, _height);
    stbi_image_free(raw_pixel_byte_data);
}

PImage::PImage(const std::string& filepath) : width(0),
                                              height(0),
                                              pixels(nullptr) {
    if (!file_exists(filepath)) {
        error("file not found: '", filepath, "'");
        return;
    }

    int      _width              = 0;
    int      _height             = 0;
    int      _channels           = 0;
    uint8_t* raw_pixel_byte_data = stbi_load(filepath.c_str(), &_width, &_height, &_channels, 0);
    if (raw_pixel_byte_data) {
        if (_width <= 0 || _height <= 0) {
            warning_in_function("failed to load image. dimension is not valid: width=", _width, ", height=", _height, ". should be greater than 0");
        }
        pixels = convert_bytes_to_pixels(_width, _height, _channels, raw_pixel_byte_data);
        PImage::init(pixels, _width, _height);
    } else {
        error("failed to load image: ", filepath);
    }
    stbi_image_free(raw_pixel_byte_data);
}

PImage::~PImage() {
    if (pixels != nullptr && clean_up_pixel_buffer) {
        delete[] pixels;
        pixels = nullptr;
    }
    // if (sdl_texture != nullptr) {
    //     SDL_DestroyTexture(sdl_texture);
    //     sdl_texture = nullptr;
    // }
    texture_id = TEXTURE_NOT_GENERATED; // reset texture ID
}

uint32_t* PImage::convert_bytes_to_pixels(const int width, const int height, const int channels, const uint8_t* data) {
    if (channels != 4 && channels != 3) {
        error("unsupported image channels, defaulting to RGBA forcing 4 color channels. this might fail ...");
    }

    const auto pixels = new uint32_t[width * height];
    if (channels == 4) {
        for (int i = 0; i < width * height; ++i) {
            const int j = i * channels;
            // NOTE RGBA order
            pixels[i] = color_pack_i(data[j + 0], data[j + 1], data[j + 2], data[j + 3]);
        }
    } else if (channels == 3) {
        for (int i = 0; i < width * height; ++i) {
            const int j = i * channels;
            // NOTE RGB order
            pixels[i] = color_pack_i(data[j + 0], data[j + 1], data[j + 2]);
        }
    } else {
        warning("unsupported image channels: ", channels, ". defaulting to 4 channels ( RGBA )");
    }

    return pixels;
}

void PImage::init(uint32_t* pixels,
                  const int width,
                  const int height) {
    if (pixels == nullptr) {
        warning(format_label("PImage::init()"), "pixel buffer is not initialized ( might be intentional )");
    }
    this->pixels = pixels;
    this->width  = static_cast<float>(width);
    this->height = static_cast<float>(height);
}

void PImage::resize(const int width, const int height, PGraphics* graphics) {
    if (width <= 0 && height <= 0) {
        warning_in_function("invalid dimensions for resize: width=", width, ", height=", height, ". one must be greater than 0");
        return;
    }

    if (width == static_cast<int>(this->width) && height == static_cast<int>(this->height)) {
        return; // no resize needed
    }

    const auto      new_width       = static_cast<float>(width);
    const auto      new_height      = static_cast<float>(height);
    const float     previous_width  = this->width;
    const float     previous_height = this->height;
    const uint32_t* previous_pixels = this->pixels;

    // compute dimension from ratio
    if (width <= 0 || height <= 0) {
        if (width <= 0) {
            this->width  = previous_width * (new_height / previous_height);
            this->height = new_height;
        } else {
            this->width  = new_width;
            this->height = previous_height * (new_width / previous_width);
        }
    } else {
        this->width  = new_width;
        this->height = new_height;
    }

    /*
     EASY API CALLS:
     Easy API downsamples w/Mitchell filter, upsamples w/cubic interpolation, clamps to edge.

     stbir_resize_uint8_srgb( input_pixels,  input_w,  input_h,  input_stride_in_bytes,
                              output_pixels, output_w, output_h, output_stride_in_bytes,
                              pixel_layout_enum )

     stbir_resize_uint8_linear( input_pixels,  input_w,  input_h,  input_stride_in_bytes,
                                output_pixels, output_w, output_h, output_stride_in_bytes,
                                pixel_layout_enum )

     stbir_resize_float_linear( input_pixels,  input_w,  input_h,  input_stride_in_bytes,
                                output_pixels, output_w, output_h, output_stride_in_bytes,
                                pixel_layout_enum )

     If you pass NULL or zero for the output_pixels, we will allocate the output buffer
     for you and return it from the function (free with free() or STBIR_FREE).
     As a special case, XX_stride_in_bytes of 0 means packed continuously in memory.
     */
    if (!clean_up_pixel_buffer) {
        warning_in_function_once("resizing an image that does not own its pixel buffer. ",
                                 "this might cause memory leak if the original buffer, "
                                 "is not managed properly. ",
                                 "resized pixel buffer is now owned by this image.");
    }
    const bool previous_owned = clean_up_pixel_buffer;
    const int  new_w          = static_cast<int>(this->width);
    const int  new_h          = static_cast<int>(this->height);
    this->pixels              = new uint32_t[new_w * new_h];
    clean_up_pixel_buffer     = true;

    auto map_stbir_filter = [](const ImageFilterMode mode) {
        switch (mode) {
            case IMAGE_RESIZE_FILTER_BOX: return STBIR_FILTER_BOX;
            case IMAGE_RESIZE_FILTER_TRIANGLE: return STBIR_FILTER_TRIANGLE;
            case IMAGE_RESIZE_FILTER_CUBICBSPLINE: return STBIR_FILTER_CUBICBSPLINE;
            case IMAGE_RESIZE_FILTER_CATMULLROM: return STBIR_FILTER_CATMULLROM;
            case IMAGE_RESIZE_FILTER_MITCHELL: return STBIR_FILTER_MITCHELL;
            case IMAGE_RESIZE_FILTER_POINT_SAMPLE: return STBIR_FILTER_POINT_SAMPLE;
            default: return STBIR_FILTER_MITCHELL;
        }
    };

    const stbir_filter filter_type_native = map_stbir_filter(this->resize_filter_mode);

    stbir_resize(
        previous_pixels, static_cast<int>(previous_width), static_cast<int>(previous_height), 0,
        this->pixels, new_w, new_h, 0,
        STBIR_RGBA, STBIR_TYPE_UINT8_SRGB,
        STBIR_EDGE_CLAMP, filter_type_native);

    if (previous_owned && previous_pixels != nullptr) {
        delete[] previous_pixels;
    }

    // free the old GPU texture so it is not leaked, then force re-allocation at new dimensions
    PGraphics* active_graphics = (graphics != nullptr) ? graphics : g;
    if (active_graphics != nullptr) {
        active_graphics->delete_texture(this);
    } else {
        texture_id = TEXTURE_NOT_GENERATED;
    }

    if (graphics == nullptr) {
        update_full_internal(g);
    } else {
        update_full_internal(graphics);
    }
}

static float clamp(const float x) {
    return (x < 0 ? 0 : x) > 1 ? 1 : x;
}

void PImage::update_f(PGraphics*   graphics,
                      const float* pixel_data, // NOTE this is the float version of pixel data, i.e. [0.0, 1.0] range
                      const int    width,
                      const int    height,
                      const int    offset_x,
                      const int    offset_y) {
    /* NOTE pixel data must be 4 times the length of pixels */
    const int             length = width * height;
    std::vector<uint32_t> _pixels(length);
    // TODO test conversion
    warning_in_function_once("PImage::update() might mix up colors due to different color formats ( RGBA <-> ABGR )");
    for (int i = 0; i < width * height; ++i) {
        const int j = i * 4;
        _pixels[i]  = color_pack_f(clamp(pixel_data[j + 0]),
                                   clamp(pixel_data[j + 1]),
                                   clamp(pixel_data[j + 2]),
                                   clamp(pixel_data[j + 3]));
    }
    update(graphics, _pixels.data(), width, height, offset_x, offset_y);
}

void PImage::update_full_internal(PGraphics* graphics) {
    if (graphics == nullptr) {
        return;
    }
    if (!pixels) {
        error("pixel array not initialized");
        return;
    }
    graphics->upload_texture(this,
                             pixels,
                             static_cast<int>(width), static_cast<int>(height),
                             0, 0);
}

void PImage::update(PGraphics* graphics, const uint32_t* pixel_data) {
    update(graphics, pixel_data, static_cast<int>(this->width), static_cast<int>(this->height), 0, 0);
}

void PImage::updatePixels(PGraphics* graphics) {
    update(graphics, pixels, static_cast<int>(this->width), static_cast<int>(this->height), 0, 0);
}

void PImage::updatePixels() {
    if (g == nullptr) { return; }
    updatePixels(g);
}

void PImage::updatePixels(PGraphics* graphics, const int x, const int y, const int w, const int h) {
    if (!pixels) {
        error("pixel array not initialized");
        return;
    }

    if (x < 0 || y < 0 || x + w > static_cast<int>(this->width) || y + h > static_cast<int>(this->height)) {
        return;
    }

    const int length  = w * h;
    auto*     mPixels = new uint32_t[length];
    for (int i = 0; i < length; ++i) {
        const int src_index = (y + i / w) * static_cast<int>(this->width) + (x + i % w);
        mPixels[i]          = pixels[src_index];
    }
    update(graphics, mPixels, w, h, x, y);
    delete[] mPixels;
}

void PImage::loadPixels(PGraphics* graphics) {
    if (graphics == nullptr) { return; }
    graphics->download_texture(this);
}

void PImage::loadPixels() {
    if (g == nullptr) { return; }
    loadPixels(g);
}

void PImage::clear(PGraphics* graphics, const color_t background_color) {
    if (pixels == nullptr) {
        error_in_function("pixel array not initialized");
        return;
    }
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int dest_index = x + y * width;
            pixels[dest_index]   = background_color;
        }
    }
    updatePixels(graphics);
}

void PImage::clear(color_t background_color) {
    if (g == nullptr) { return; }
    clear(g, background_color);
}

void PImage::clear() {
    if (g == nullptr) { return; }
    clear(g, DEFAULT_BACKGROUND_CLEAR_COLOR);
}

void PImage::update(PGraphics*      graphics,
                    const uint32_t* pixel_data,
                    const int       width,
                    const int       height,
                    const int       offset_x,
                    const int       offset_y) {
    if (!pixel_data) {
        error("invalid pixel data");
        return;
    }
    if (!pixels) {
        error("pixel array not initialized");
        return;
    }

    /* copy subregion `pixel_data` with offset into `pixels` */

    // Ensure the region is within bounds
    if (offset_x < 0 || offset_y < 0 ||
        offset_x + width > static_cast<int>(this->width) ||
        offset_y + height > static_cast<int>(this->height)) {
        error("subregion is out of bounds");
        return;
    }

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int src_index  = y * width + x;
            const int dest_index = (offset_y + y) * static_cast<int>(this->width) + (offset_x + x);
            pixels[dest_index]   = pixel_data[src_index];
        }
    }

    graphics->upload_texture(this, pixel_data, width, height, offset_x, offset_y);
}

PImage PImage::convert_SDL_Surface_to_PImage(SDL_Surface* surface) {
    if (!surface) {
        return PImage(); // Return empty image if surface is null
    }

    const int width  = surface->w;
    const int height = surface->h;
    // constexpr int format = 4; // TODO used to be 'SDL_PIXELFORMAT_RGBA8888;' but needs to be '4' // Assuming default RGBA channels

    PImage image(width, height);

    // Convert surface to the correct channels if necessary
    SDL_Surface* convertedSurface = SDL_ConvertSurface(surface, SDL_PIXELFORMAT_ABGR8888);
    if (!convertedSurface) {
        return PImage(); // Conversion failed, return empty image
    }

    // Copy pixels
    std::memcpy(image.pixels, convertedSurface->pixels, static_cast<size_t>(width) * static_cast<size_t>(height) * sizeof(uint32_t));

    SDL_DestroySurface(convertedSurface); // Clean up converted surface

    return image;
}

/**
  * Creates a new SDL_Surface with its own pixel buffer
  * Copies the pixel data from PImage to the surface
  * The returned surface is independent - safe to use even after PImage is modified/destroyed
  * Caller must call SDL_DestroySurface() when done (this will free the copied buffer)
  * @param image
  * @return
  */
SDL_Surface* PImage::copy_PImage_to_SDL_Surface(const PImage& image) {
    if (!image.pixels || image.width <= 0 || image.height <= 0) {
        return nullptr;
    }

    // Create SDL surface with the correct channels
    SDL_Surface* surface = SDL_CreateSurface(
        static_cast<int>(image.width),
        static_cast<int>(image.height),
        SDL_PIXELFORMAT_ABGR8888);
    if (!surface) {
        return nullptr;
    }

    // Copy pixel data into the surface
    std::memcpy(surface->pixels, image.pixels, static_cast<size_t>(image.width) * static_cast<size_t>(image.height) * sizeof(uint32_t));

    return surface;
}

/**
  * Creates an SDL_Surface that shares the existing image.pixels buffer (zero-copy)
  * More efficient - no memory allocation or copying
  * Important caveat: The PImage.pixels buffer must remain valid while the surface is in use
  * When calling SDL_DestroySurface(), it will not free the pixel buffer (since it was externally provided)
  * @param image
  * @return
  */
SDL_Surface* PImage::convert_PImage_to_SDL_Surface(const PImage& image) {
    if (!image.pixels || image.width <= 0 || image.height <= 0) {
        return nullptr;
    }

    const int w     = static_cast<int>(image.width);
    const int h     = static_cast<int>(image.height);
    const int pitch = w * static_cast<int>(sizeof(uint32_t)); // bytes per row

    // Create an SDL surface that shares the existing pixel buffer (no copy).
    // The caller must ensure `image.pixels` remains valid while the surface is used.
    SDL_Surface* surface = SDL_CreateSurfaceFrom(
        w, h,
        SDL_PIXELFORMAT_ABGR8888,
        image.pixels,
        pitch);

    return surface;
}
