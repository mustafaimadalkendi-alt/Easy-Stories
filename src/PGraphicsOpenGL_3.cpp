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

#if defined(OPENGL_3_3_CORE) || defined(OPENGL_ES_3_0)

#include <vector>

#include "UmfeldSDLOpenGL.h"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "Umfeld.h"
#include "PGraphicsOpenGLConstants.h"
#include "PGraphicsOpenGL.h"
#include "PGraphicsOpenGL_3.h"
#include "Vertex.h"
#include "Geometry.h"
#include "VertexBuffer.h"
#include "PShader.h"
#include "ShaderSourceColor.h"
#include "ShaderSourceColorLights.h"
#include "ShaderSourceFullscreen.h"
#include "ShaderSourceLine.h"
#include "ShaderSourcePoint.h"
#include "ShaderSourceTexture.h"
#include "ShaderSourceTextureLights.h"
#include "ShaderSourceInstanced.h"
#include "UShapeRendererOpenGL_3.h"

#if UMFELD_DEBUG_PGRAPHICS_OPENGL_3_ERRORS
#define UMFELD_PGRAPHICS_OPENGL_3_CHECK_ERRORS(msg) \
    do {                                            \
        PGraphicsOpenGL::OGL_check_error(msg);      \
    } while (0)
#else
#define UMFELD_PGRAPHICS_OPENGL_3_CHECK_ERRORS(msg)
#endif

using namespace umfeld;

PGraphicsOpenGL_3::PGraphicsOpenGL_3(const bool render_to_offscreen) : PImage(0, 0) {
    this->render_to_offscreen = render_to_offscreen;
    PGraphicsOpenGL::blendMode(BLEND); // NOTE set blend mode once
}

PGraphicsOpenGL_3::~PGraphicsOpenGL_3() {
    // delete shape renderer and the batch shaders it owns
    delete shape_renderer;
    shape_renderer = nullptr;
    // delete fullscreen shader
    delete shader_fullscreen_texture;
    shader_fullscreen_texture = nullptr;
    // delete depth/stencil renderbuffers (IDs tracked as members to avoid leaking on resize)
    if (fbo_depth_buffer) {
        glDeleteRenderbuffers(1, &fbo_depth_buffer);
        fbo_depth_buffer = 0;
    }
    if (fbo_msaa_depth_buffer) {
        glDeleteRenderbuffers(1, &fbo_msaa_depth_buffer);
        fbo_msaa_depth_buffer = 0;
    }
    if (resolve_fbo) {
        glDeleteFramebuffers(1, &resolve_fbo);
        resolve_fbo = 0;
    }
    if (resolve_tex) {
        glDeleteTextures(1, &resolve_tex);
        resolve_tex = 0;
    }
    if (logical_fbo) {
        glDeleteFramebuffers(1, &logical_fbo);
        logical_fbo = 0;
    }
    if (logical_tex) {
        glDeleteTextures(1, &logical_tex);
        logical_tex = 0;
    }
    if (texture_read_fbo) {
        glDeleteFramebuffers(1, &texture_read_fbo);
        texture_read_fbo = 0;
    }
    OGL3_destroy_pbos();
    if (save_pbo[0]) {
        glDeleteBuffers(PBO_COUNT, save_pbo);
        save_pbo[0] = save_pbo[1] = 0;
    }
    if (msaa_upload_tex) {
        glDeleteTextures(1, &msaa_upload_tex);
        msaa_upload_tex = 0;
    }
}

void PGraphicsOpenGL_3::OGL3_add_line_quad(const Vertex& p0, const Vertex& p1, float thickness, std::vector<Vertex>& out) {
#define OPTIMIZE_LINE_QUAD
#ifdef OPTIMIZE_LINE_QUAD
    // glm::vec3 dir = glm::normalize(p1 - p0);
    glm::vec3 dir = p1.position - p0.position; // NOTE no need to normalize, the shader will do it

    // The shader will use this direction to compute screen-space offset
    glm::aligned_vec4 normal(dir, thickness);
    // glm::aligned_vec4 color(0.5f, 0.85f, 1.0f, 1.0f); // or pass in if needed

    // glm::aligned_vec4 pos0(p0.position);
    // glm::aligned_vec4 pos1(p1.position);

    // These 6 vertices form two triangles of the line quad
    Vertex v0, v1, v2, v3;

    v0.position = p0.position;
    v1.position = p1.position;
    v2.position = p0.position;
    v3.position = p1.position;

    v0.normal = normal;
    v1.normal = normal;
    normal.w  = -thickness;
    v2.normal = normal;
    v3.normal = normal;

    v0.color = p0.color;
    v1.color = p1.color;
    v2.color = p0.color;
    v3.color = p1.color;

    // Add first triangle
    out.push_back(v0);
    out.push_back(v1);
    out.push_back(v2);

    // Add second triangle
    out.push_back(v2);
    out.push_back(v1);
    out.push_back(v3);
#else
    // Calculate direction vector (shader will normalize)
    const glm::vec3 dir = p1.position - p0.position;

    // Pre-allocate space for 6 vertices to avoid multiple reallocations
    out.reserve(out.size() + 6);

    // Create normals with positive and negative thickness
    const glm::aligned_vec4 normal_pos(dir, thickness);
    const glm::aligned_vec4 normal_neg(dir, -thickness);

    // Emplace vertices directly to avoid temporary objects
    // First triangle: v0, v1, v2
    out.emplace_back(p0.position, normal_pos, p0.color);
    out.emplace_back(p1.position, normal_pos, p1.color);
    out.emplace_back(p0.position, normal_neg, p0.color);

    // Second triangle: v2, v1, v3
    out.emplace_back(p0.position, normal_neg, p0.color);
    out.emplace_back(p1.position, normal_pos, p1.color);
    out.emplace_back(p1.position, normal_neg, p1.color);
#endif
}

void PGraphicsOpenGL_3::OGL3_add_line_quad_and_bevel(const Vertex& p0, const Vertex& p1, const Vertex& p2, float thickness, std::vector<Vertex>& out) {
    glm::vec3         dir = p1.position - p0.position; // NOTE no need to normalize, the shader will do it
    glm::aligned_vec4 normal(dir, thickness);
    Vertex            v0, v1, v2, v3;

    v0.position = p0.position;
    v1.position = p1.position;
    v2.position = p0.position;
    v3.position = p1.position;

    v0.color = p0.color;
    v1.color = p1.color;
    v2.color = p0.color;
    v3.color = p1.color;

    v0.normal = normal;
    v1.normal = normal;
    normal.w  = -thickness;
    v2.normal = normal;
    v3.normal = normal;

    // Add first triangle
    out.push_back(v0);
    out.push_back(v1);
    out.push_back(v2);

    // Add second triangle
    out.push_back(v2);
    out.push_back(v1);
    out.push_back(v3);

    // add bevel triangles
    glm::vec3         dir_next = p2.position - p1.position;
    glm::aligned_vec4 normal_prev(dir, thickness);
    glm::aligned_vec4 normal_next(dir_next, thickness);

    // Bevel triangle 1: junction point + two positive extensions
    Vertex bv0, bv1, bv2;
    bv0.position = p1.position;
    bv1.position = p1.position;
    bv2.position = p1.position;

    bv0.color = p1.color;
    bv1.color = p1.color;
    bv2.color = p1.color;

    bv0.normal = glm::vec4(0, 0, 0, 0); // Junction point (no offset)
    bv1.normal = normal_prev;           // Extension along previous line
    bv2.normal = normal_next;           // Extension along next line

    out.push_back(bv0);
    out.push_back(bv1);
    out.push_back(bv2);

    // Bevel triangle 2: junction point + two negative extensions
    Vertex bv3, bv4, bv5;
    bv3.position = p1.position;
    bv4.position = p1.position;
    bv5.position = p1.position;

    bv3.color = p1.color;
    bv4.color = p1.color;
    bv5.color = p1.color;

    normal_prev.w = -thickness;
    normal_next.w = -thickness;

    bv3.normal = glm::vec4(0, 0, 0, 0); // Junction point (no offset)
    bv4.normal = normal_next;           // Extension along next line (negative side)
    bv5.normal = normal_prev;           // Extension along previous line (negative side)

    out.push_back(bv3);
    out.push_back(bv4);
    out.push_back(bv5);
}

/* --- UTILITIES --- */

void PGraphicsOpenGL_3::beginDraw() {
    if (render_to_offscreen) {
        store_fbo_state();
    }
    noLights();
    resetShader();
    PGraphicsOpenGL::beginDraw();
    texture(nullptr);
}

void PGraphicsOpenGL_3::endDraw() {
    PGraphicsOpenGL::endDraw();
}

void PGraphicsOpenGL_3::texture(PImage* img) {
    PGraphics::texture(img);
    if (img != nullptr) {
        texture_update_and_bind(img);
    } else {
        texture_update_and_bind(nullptr);
    }
}

void PGraphicsOpenGL_3::render_framebuffer_to_screen(const bool use_blit) {
    if (use_blit) {
        // NOTE modern OpenGL framebuffer rendering method
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffer.id);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        glBlitFramebuffer(0, 0, framebuffer.width, framebuffer.height,
                          0, 0, framebuffer.width, framebuffer.height,
                          GL_COLOR_BUFFER_BIT, GL_LINEAR); // TODO maybe GL_NEAREST is enough
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    } else {
        // resolve MSAA into a plain 2D texture if needed
        GLuint src_tex = framebuffer.texture_id;
        if (framebuffer.msaa) {
            OGL3_ensure_resolve_fbo(framebuffer.width, framebuffer.height);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffer.id);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, resolve_fbo);
            glBlitFramebuffer(0, 0, framebuffer.width, framebuffer.height,
                              0, 0, framebuffer.width, framebuffer.height,
                              GL_COLOR_BUFFER_BIT, GL_NEAREST);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
            src_tex = resolve_tex;
        }

        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        GLboolean depth_was_enabled = glIsEnabled(GL_DEPTH_TEST);
        GLboolean blend_was_enabled = glIsEnabled(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);

        OGL3_draw_fullscreen_texture(src_tex);

        if (depth_was_enabled) { glEnable(GL_DEPTH_TEST); }
        if (blend_was_enabled) { glEnable(GL_BLEND); }
    }
}

void PGraphicsOpenGL_3::hint(const uint16_t property) {
    PGraphics::hint(property);
    switch (property) {
        case ENABLE_SMOOTH_LINES:
#if !defined(OPENGL_ES_3_0) && !defined(OPENGL_ES_2_0)
            glEnable(GL_LINE_SMOOTH);
            glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
#endif
            break;
        case DISABLE_SMOOTH_LINES:
#if !defined(OPENGL_ES_3_0) && !defined(OPENGL_ES_2_0)
            glDisable(GL_LINE_SMOOTH);
            glHint(GL_LINE_SMOOTH_HINT, GL_FASTEST);
#endif
            break;
        default:
            break;
    }
}

void PGraphicsOpenGL_3::upload_texture(PImage*         img,
                                       const uint32_t* pixel_data, // TODO why does it not use img->pixels?
                                       const int       width,
                                       const int       height,
                                       const int       offset_x,
                                       const int       offset_y) {
    if (img == nullptr) {
        error_in_function("image is nullptr.");
        return;
    }

    if (pixel_data == nullptr) {
        error_in_function("pixel data is nullptr");
        return;
    }

    // check if the provided width, height, and offsets are within the valid range
    if (width <= 0 || height <= 0) {
        error_in_function("invalid width or height");
        return;
    }

    if (offset_x < 0 || offset_y < 0 || offset_x + width > img->width || offset_y + height > img->height) {
        error_in_function("parameters exceed image dimensions");
        return;
    }

    if (img->texture_id < TEXTURE_VALID_ID) {
        OGL_generate_and_upload_image_as_texture(img); // NOTE texture binding and unbinding is handled here properly
        console_in_function(": texture has not been initialized yet … trying to initialize");
        if (img->texture_id < TEXTURE_VALID_ID) {
            error_in_function("failed to create texture");
            return;
        }
        if (offset_x > 0 || offset_y > 0) {
            console_in_function(": offset was ignored (WIP)");
        }
        return; // NOTE this should be fine, as the texture is now initialized
    }

    const int tmp_bound_texture = get_current_texture_id();
    OGL_bind_texture(img->texture_id);

#ifndef UMFELD_OPENGL_ES_2_0
    if (offset_x > 0 || offset_y > 0 || width < static_cast<int>(img->width) || height < static_cast<int>(img->height)) {
        glPixelStorei(GL_UNPACK_ROW_LENGTH,  static_cast<GLint>(img->width));
        glPixelStorei(GL_UNPACK_SKIP_ROWS,   offset_y);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS, offset_x);
    }
#endif

    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexSubImage2D(GL_TEXTURE_2D,
                    0, offset_x, offset_y,
                    width, height,
                    UMFELD_DEFAULT_EXTERNAL_PIXEL_FORMAT,
                    UMFELD_DEFAULT_TEXTURE_PIXEL_TYPE,
                    pixel_data);

#ifndef UMFELD_OPENGL_ES_2_0
    glPixelStorei(GL_UNPACK_ROW_LENGTH,  0); // restore defaults
    glPixelStorei(GL_UNPACK_SKIP_ROWS,   0);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
#endif

    if (img->get_auto_generate_mipmap()) {
        glGenerateMipmap(GL_TEXTURE_2D); // NOTE this works on macOS … but might not work on all platforms
    }

    OGL_bind_texture(tmp_bound_texture);
}

void PGraphicsOpenGL_3::download_texture(PImage* img) {
    if (img == nullptr) {
        error_in_function("image is nullptr");
        return;
    }
    if (img->pixels == nullptr) {
        error_in_function("pixel data is nullptr");
        return;
    }
    if (img->texture_id < TEXTURE_VALID_ID) {
        error_in_function("texture has not been initialized yet");
        return;
    }
    OGL3_pbo_download_texture(static_cast<GLuint>(img->texture_id), img->width, img->height, img->pixels, /*immediate=*/false);
}

uint32_t PGraphicsOpenGL_3::pixel_format_to_gl_internal(const PixelFormat fmt) {
    if (CREATE_SRGB_FBO) { return GL_SRGB8_ALPHA8; }
    switch (fmt) {
        case PixelFormat::RGBA16F: return GL_RGBA16F;
        case PixelFormat::RGBA32F: return GL_RGBA32F;
        case PixelFormat::RGBA8:
        default: return UMFELD_DEFAULT_INTERNAL_PIXEL_FORMAT;
    }
}

void PGraphicsOpenGL_3::init(uint32_t* pixels, const int width, const int height) {
    const int msaa_samples = antialiasing; // TODO not cool to take this from Umfeld

    this->width        = width;
    this->height       = height;
    framebuffer.width  = width;
    framebuffer.height = height;
    framebuffer.msaa   = render_to_offscreen && msaa_samples > 1;

    const uint32_t internal_target_format = pixel_format_to_gl_internal(pixel_format);

    if (render_to_offscreen) {
        glGenFramebuffers(1, &framebuffer.id);
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer.id);
        glGenTextures(1, &framebuffer.texture_id);

#ifdef OPENGL_ES_3_0
        if (framebuffer.msaa) {
            warning("MSAA not supported in OpenGL ES 3.0 ... disabling MSAA.");
            framebuffer.msaa = false;
        }
#endif

        if (framebuffer.msaa) {
            console("using multisample anti-aliasing (MSAA)");

            GLint maxSamples;
            glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
            console(format_label("Max supported MSAA samples"), maxSamples);

#if !defined(OPENGL_ES_3_0) && !defined(OPENGL_ES_2_0)
            const int samples = std::min(msaa_samples, maxSamples); // Number of MSAA samples
            console(format_label("number of used MSAA samples"), samples);
            glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, framebuffer.texture_id); // NOTE no need to use `OGL_bind_texture()`
            UMFELD_PGRAPHICS_OPENGL_3_CHECK_ERRORS("glBindTexture");
            glTexImage2DMultisample(GL_TEXTURE_2D_MULTISAMPLE,
                                    samples,
                                    internal_target_format,
                                    framebuffer.width,
                                    framebuffer.height,
                                    GL_TRUE);
            UMFELD_PGRAPHICS_OPENGL_3_CHECK_ERRORS("glTexImage2DMultisample");
            glFramebufferTexture2D(GL_FRAMEBUFFER,
                                   GL_COLOR_ATTACHMENT0,
                                   GL_TEXTURE_2D_MULTISAMPLE,
                                   framebuffer.texture_id, 0);
            UMFELD_PGRAPHICS_OPENGL_3_CHECK_ERRORS("glFramebufferTexture2D");
            // Create Multisampled Depth Buffer (ID stored in member to allow cleanup)
            glGenRenderbuffers(1, &fbo_msaa_depth_buffer);
            glBindRenderbuffer(GL_RENDERBUFFER, fbo_msaa_depth_buffer);
            glRenderbufferStorageMultisample(GL_RENDERBUFFER,
                                             samples,
                                             GL_DEPTH24_STENCIL8,
                                             framebuffer.width,
                                             framebuffer.height);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER,
                                      GL_DEPTH_ATTACHMENT,
                                      GL_RENDERBUFFER,
                                      fbo_msaa_depth_buffer);
#endif // !defined(OPENGL_ES_3_0) && !defined(OPENGL_ES_2_0)
        } else {
            glBindTexture(GL_TEXTURE_2D, framebuffer.texture_id); // NOTE no need to use `OGL_bind_texture()`
            glTexImage2D(GL_TEXTURE_2D,
                         0,
                         internal_target_format,
                         framebuffer.width,
                         framebuffer.height,
                         0,
                         UMFELD_DEFAULT_EXTERNAL_PIXEL_FORMAT,
                         UMFELD_DEFAULT_TEXTURE_PIXEL_TYPE,
                         nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glFramebufferTexture2D(GL_FRAMEBUFFER,
                                   GL_COLOR_ATTACHMENT0,
                                   GL_TEXTURE_2D,
                                   framebuffer.texture_id,
                                   0);
            // Create non-MSAA Depth Buffer (ID stored in member to allow cleanup)
            glGenRenderbuffers(1, &fbo_depth_buffer);
            glBindRenderbuffer(GL_RENDERBUFFER, fbo_depth_buffer);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, framebuffer.width, framebuffer.height);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, fbo_depth_buffer);
        }

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            error_in_function("framebuffer is not complete!");
        }

        glViewport(0, 0, framebuffer.width, framebuffer.height);
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
#if !defined(OPENGL_ES_3_0) && !defined(OPENGL_ES_2_0)
        if (framebuffer.msaa) {
            glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, 0); // NOTE no need to use `OGL_bind_texture()`
        } else {
            glBindTexture(GL_TEXTURE_2D, 0); // NOTE no need to use `OGL_bind_texture()`
        }
#else
        glBindTexture(GL_TEXTURE_2D, 0);
#endif
        texture_id = framebuffer.texture_id; // TODO maybe get rid of one of the texture_id variables
    } else {
        GLuint _buffer_texture_id;
        glGenTextures(1, &_buffer_texture_id);
        glBindTexture(GL_TEXTURE_2D, _buffer_texture_id); // NOTE no need to use `OGL_bind_texture()`
        glTexImage2D(GL_TEXTURE_2D, 0,
                     internal_target_format,
                     width, height,
                     0,
                     UMFELD_DEFAULT_EXTERNAL_PIXEL_FORMAT,
                     UMFELD_DEFAULT_TEXTURE_PIXEL_TYPE,
                     nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        texture_id = _buffer_texture_id;
    }

    /* initialize shape renderer */
    const auto            shape_renderer_ogl3 = new UShapeRendererOpenGL_3();
    std::vector<PShader*> shader_batch_programs(NUM_SHADER_PROGRAMS);
    shader_batch_programs[SHADER_PROGRAM_COLOR]             = loadShader(shader_source_color.get_vertex_source(), shader_source_color.get_fragment_source());
    shader_batch_programs[SHADER_PROGRAM_TEXTURE]           = loadShader(shader_source_texture.get_vertex_source(), shader_source_texture.get_fragment_source());
    shader_batch_programs[SHADER_PROGRAM_COLOR_LIGHTS]      = loadShader(shader_source_color_lights.get_vertex_source(), shader_source_color_lights.get_fragment_source());
    shader_batch_programs[SHADER_PROGRAM_TEXTURE_LIGHTS]    = loadShader(shader_source_texture_lights.get_vertex_source(), shader_source_texture_lights.get_fragment_source());
    shader_batch_programs[SHADER_PROGRAM_POINT]             = loadShader(shader_source_point.get_vertex_source(), shader_source_point.get_fragment_source());
    shader_batch_programs[SHADER_PROGRAM_LINE]              = loadShader(shader_source_line.get_vertex_source(), shader_source_line.get_fragment_source());
    shader_batch_programs[SHADER_PROGRAM_INSTANCED_COLOR]   = loadShader(shader_source_instanced_color.get_vertex_source(), shader_source_instanced_color.get_fragment_source());
    shader_batch_programs[SHADER_PROGRAM_INSTANCED_TEXTURE] = loadShader(shader_source_instanced_texture.get_vertex_source(), shader_source_instanced_texture.get_fragment_source());
    shape_renderer_ogl3->init(this, shader_batch_programs);
    shape_renderer = shape_renderer_ogl3;

    shader_fullscreen_texture = loadShader(shader_source_fullscreen.get_vertex_source(), shader_source_fullscreen.get_fragment_source());

    if constexpr (sizeof(Vertex) != 64) {
        // ReSharper disable once CppDFAUnreachableCode
        warning("Vertex struct must be 64 bytes");
    }
}

void PGraphicsOpenGL_3::resize(const int new_width, const int new_height, PGraphics* /*graphics*/) {
    if (new_width <= 0 || new_height <= 0) {
        error_in_function("invalid size for resize: ", new_width, " x ", new_height);
        return;
    }

    // Save previous GL state if we manage an offscreen FBO
    if (render_to_offscreen) {
        store_fbo_state();
    }

    // Update logical sizes
    this->width        = new_width;
    this->height       = new_height;
    framebuffer.width  = new_width;
    framebuffer.height = new_height;

    const uint32_t internal_target_format = pixel_format_to_gl_internal(pixel_format);

    // Recreate color target(s)
    if (render_to_offscreen) {
        // Recreate framebuffer resources
        if (framebuffer.id == 0) {
            glGenFramebuffers(1, &framebuffer.id);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer.id);

        // Recreate color texture
        if (framebuffer.texture_id == 0) {
            glGenTextures(1, &framebuffer.texture_id);
        }

#ifdef OPENGL_ES_3_0
        if (framebuffer.msaa) {
            warning("MSAA not supported in OpenGL ES 3.0 ... disabling MSAA on resize.");
            framebuffer.msaa = false;
        }
#endif

        if (framebuffer.msaa) {
#if !defined(OPENGL_ES_3_0) && !defined(OPENGL_ES_2_0)
            glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, framebuffer.texture_id);
            GLint maxSamples;
            glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
            const int samples = std::min(antialiasing, maxSamples);
            glTexImage2DMultisample(GL_TEXTURE_2D_MULTISAMPLE,
                                    samples,
                                    internal_target_format,
                                    framebuffer.width,
                                    framebuffer.height,
                                    GL_TRUE);
            glFramebufferTexture2D(GL_FRAMEBUFFER,
                                   GL_COLOR_ATTACHMENT0,
                                   GL_TEXTURE_2D_MULTISAMPLE,
                                   framebuffer.texture_id, 0);
            // Depth/stencil renderbuffer: delete old one then recreate (ID tracked in member)
            if (fbo_msaa_depth_buffer) {
                glDeleteRenderbuffers(1, &fbo_msaa_depth_buffer);
                fbo_msaa_depth_buffer = 0;
            }
            glGenRenderbuffers(1, &fbo_msaa_depth_buffer);
            glBindRenderbuffer(GL_RENDERBUFFER, fbo_msaa_depth_buffer);
            glRenderbufferStorageMultisample(GL_RENDERBUFFER,
                                             samples,
                                             GL_DEPTH24_STENCIL8,
                                             framebuffer.width,
                                             framebuffer.height);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER,
                                      GL_DEPTH_ATTACHMENT,
                                      GL_RENDERBUFFER,
                                      fbo_msaa_depth_buffer);
            glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, 0);
#endif
        } else {
            glBindTexture(GL_TEXTURE_2D, framebuffer.texture_id);
            glTexImage2D(GL_TEXTURE_2D,
                         0,
                         internal_target_format,
                         framebuffer.width,
                         framebuffer.height,
                         0,
                         UMFELD_DEFAULT_EXTERNAL_PIXEL_FORMAT,
                         UMFELD_DEFAULT_TEXTURE_PIXEL_TYPE,
                         nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glFramebufferTexture2D(GL_FRAMEBUFFER,
                                   GL_COLOR_ATTACHMENT0,
                                   GL_TEXTURE_2D,
                                   framebuffer.texture_id,
                                   0);

            // Depth/stencil renderbuffer: delete old one then recreate (ID tracked in member)
            if (fbo_depth_buffer) {
                glDeleteRenderbuffers(1, &fbo_depth_buffer);
                fbo_depth_buffer = 0;
            }
            glGenRenderbuffers(1, &fbo_depth_buffer);
            glBindRenderbuffer(GL_RENDERBUFFER, fbo_depth_buffer);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, framebuffer.width, framebuffer.height);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, fbo_depth_buffer);
            glBindTexture(GL_TEXTURE_2D, 0);
        }

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            error_in_function("framebuffer is not complete after resize!");
        }

        // Clear new target and set viewport to new size
        glViewport(0, 0, framebuffer.width, framebuffer.height);
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // Unbind FBO; restore previous state
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        texture_id = framebuffer.texture_id;
        restore_fbo_state();
    } else {
        // On-screen: recreate backing texture used for blits/draws
        if (texture_id == 0) {
            GLuint _buffer_texture_id;
            glGenTextures(1, &_buffer_texture_id);
            texture_id = _buffer_texture_id;
        }
        glBindTexture(GL_TEXTURE_2D, texture_id);
        glTexImage2D(GL_TEXTURE_2D, 0,
                     internal_target_format,
                     new_width, new_height,
                     0,
                     UMFELD_DEFAULT_EXTERNAL_PIXEL_FORMAT,
                     UMFELD_DEFAULT_TEXTURE_PIXEL_TYPE,
                     nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D, 0);

        // Update viewport for immediate rendering paths
        glViewport(0, 0, new_width, new_height);
    }

    // Optional: update projection dependent data if needed (client code may also call perspective/ortho)
    // resetShader(); // ensure no stale program bound if caller expects default state
}

/* additional */

PShader* PGraphicsOpenGL_3::loadShader(const std::string& vertex_code, const std::string& fragment_code, const std::string& geometry_code) {
    const auto shader = new PShader();
    const bool result = shader->load(vertex_code, fragment_code, geometry_code);
    if (!result) {
        error_in_function("failed to load shader: \n\n", vertex_code, "\n\n", fragment_code, "\n\n", geometry_code);
        delete shader;
        return nullptr;
    }
    return shader;
}

void PGraphicsOpenGL_3::shader(PShader* shader) {
    if (shader != nullptr) {
        glUseProgram(shader->get_program_id());
    }
    PGraphics::shader(shader);
}

void PGraphicsOpenGL_3::resetShader() {
    PGraphics::resetShader();
    glUseProgram(0);
}

bool PGraphicsOpenGL_3::read_framebuffer(std::vector<unsigned char>& pixels, const bool use_logical_size) {
    const int d     = displayDensity();
    const int out_w = (use_logical_size && d > 1) ? static_cast<int>(width) : framebuffer.width;
    const int out_h = (use_logical_size && d > 1) ? static_cast<int>(height) : framebuffer.height;
    pixels.resize(static_cast<size_t>(out_w) * out_h * DEFAULT_BYTES_PER_PIXELS);
    OGL3_prepare_read_fbo(out_w, out_h);
    OGL3_read_pixels(out_w, out_h, pixels.data());
    if (render_to_offscreen) { glBindFramebuffer(GL_FRAMEBUFFER, framebuffer.id); }
    return true;
}

bool PGraphicsOpenGL_3::read_framebuffer(std::vector<unsigned char>& pixels) {
    return read_framebuffer(pixels, false);
}

bool PGraphicsOpenGL_3::read_framebuffer_pbo(std::vector<unsigned char>& pixels, const bool use_logical_size) {
    // Double-buffered async PBO readback for saveFrame:
    //   frame N  : glReadPixels → save_pbo[write]  (DMA into PBO, returns immediately)
    //   frame N+1: map save_pbo[read] → memcpy     (DMA done, map is instant)
    // Net cost to draw(): OGL3_prepare_read_fbo + glReadPixels(nullptr) + memcpy of prev frame.
    // 1-frame latency: saved image is always one frame behind — imperceptible for recording.

    const int d     = displayDensity();
    const int out_w = (use_logical_size && d > 1) ? static_cast<int>(width) : framebuffer.width;
    const int out_h = (use_logical_size && d > 1) ? static_cast<int>(height) : framebuffer.height;

    OGL3_ensure_save_pbos(out_w, out_h);
    OGL3_prepare_read_fbo(out_w, out_h);

    const int write_idx = save_pbo_index;
    const int read_idx  = 1 - write_idx;

    // issue async DMA into the write-side PBO — returns immediately
    glBindBuffer(GL_PIXEL_PACK_BUFFER, save_pbo[write_idx]);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(0, 0, out_w, out_h, UMFELD_DEFAULT_EXTERNAL_PIXEL_FORMAT, UMFELD_DEFAULT_TEXTURE_PIXEL_TYPE, nullptr);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);

    if (render_to_offscreen) { glBindFramebuffer(GL_FRAMEBUFFER, framebuffer.id); }

    const size_t buf_size    = static_cast<size_t>(out_w) * out_h * DEFAULT_BYTES_PER_PIXELS;
    const bool   was_pending = save_pbo_pending;
    pixels.resize(buf_size);

    const int row_bytes_save = out_w * DEFAULT_BYTES_PER_PIXELS;
    if (save_pbo_pending) {
        // steady state: map the read-side PBO (DMA completed last frame)
        glBindBuffer(GL_PIXEL_PACK_BUFFER, save_pbo[read_idx]);
        const void* src = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, static_cast<GLsizeiptr>(buf_size),
                                           GL_MAP_READ_BIT | GL_MAP_UNSYNCHRONIZED_BIT);
        if (src) {
            for (int row = 0; row < out_h; ++row) {
                memcpy(pixels.data() + (out_h - 1 - row) * row_bytes_save,
                       static_cast<const uint8_t*>(src) + row * row_bytes_save,
                       row_bytes_save);
            }
            glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
        }
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    } else {
        // first call only: synchronous read, apply flip, seed both PBO slots
        std::vector<uint32_t> tmp(static_cast<size_t>(out_w) * out_h);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        OGL3_read_pixels(out_w, out_h, tmp.data());
        for (int row = 0; row < out_h; ++row) {
            memcpy(pixels.data() + (out_h - 1 - row) * row_bytes_save,
                   reinterpret_cast<const uint8_t*>(tmp.data()) + row * row_bytes_save,
                   row_bytes_save);
        }
        for (int i = 0; i < PBO_COUNT; ++i) {
            glBindBuffer(GL_PIXEL_PACK_BUFFER, save_pbo[i]);
            glBufferSubData(GL_PIXEL_PACK_BUFFER, 0, static_cast<GLsizeiptr>(buf_size), tmp.data());
        }
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    }

    save_pbo_pending = true;
    save_pbo_index   = read_idx;
    // return value: true = steady-state (pixels are from previous frame, PBO path)
    //               false = first call (pixels are from current frame, sync warm-up)
    return was_pending;
}

void PGraphicsOpenGL_3::store_fbo_state() {
    if (render_to_offscreen) {
        glGetIntegerv(GL_CURRENT_PROGRAM, &previous_shader);
        glGetIntegerv(GL_VIEWPORT, previous_viewport);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &previously_bound_read_FBO);
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &previously_bound_draw_FBO);
    } else {
        warning_in_function_once("store_fbo_state() requires render_to_offscreen to be true.");
    }
}

void PGraphicsOpenGL_3::bind_fbo() {
    if (render_to_offscreen) {
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer.id);
    } else {
        warning_in_function_once("bind_fbo() requires render_to_offscreen to be true.");
    }
}

void PGraphicsOpenGL_3::restore_fbo_state() {
    if (render_to_offscreen) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, previously_bound_read_FBO);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, previously_bound_draw_FBO);
        glViewport(previous_viewport[0], previous_viewport[1], previous_viewport[2], previous_viewport[3]);
        glUseProgram(previous_shader);
    } else {
        warning_in_function_once("restore_fbo_state() requires render_to_offscreen to be true.");
    }
}

/* --- LIGHTS --- */

void PGraphicsOpenGL_3::noLights() {
    lights_enabled                             = false;
    lightingState.lightCount                   = 0;
    lightingState.currentLightSpecular         = glm::vec3(0.0f);
    lightingState.currentLightFalloffConstant  = 1.0f;
    lightingState.currentLightFalloffLinear    = 0.0f;
    lightingState.currentLightFalloffQuadratic = 0.0f;
    resetShader();
}

void PGraphicsOpenGL_3::lights() {
    lights_enabled = true;
    // Matches Processing defaults exactly:
    //   ambientLight(128, 128, 128)
    //   directionalLight(128, 128, 128, 0, 0, -1)
    //   lightFalloff(1, 0, 0)
    //   lightSpecular(0, 0, 0)
    // NOTE: lights() intentionally does NOT set material properties
    //       (ambient, specular, emissive, shininess). Those are user responsibilities.
    lightFalloff(1, 0, 0);
    lightSpecular(0, 0, 0);
    ambientLight(128, 128, 128);
    directionalLight(128, 128, 128, 0, 0, -1);
}

void PGraphicsOpenGL_3::ambientLight(const float r, const float g, const float b, const float x, const float y, const float z) {
    lights_enabled = true;
    if (lightingState.lightCount >= lightingState.MAX_LIGHTS) {
        return;
    }

    glm::vec4 c;
    interpret_color_mode(c, r, g, b, color_mode_state.range.a);

    lightingState.lightType[lightingState.lightCount] = LightingState::AMBIENT;

    setLightPosition(lightingState.lightCount, x, y, z, false);
    setLightNormal(lightingState.lightCount, 0, 0, 0);

    setLightAmbient(lightingState.lightCount, c.r, c.g, c.b);
    setNoLightDiffuse(lightingState.lightCount);
    setNoLightSpecular(lightingState.lightCount);
    setNoLightSpot(lightingState.lightCount);
    setLightFalloff(lightingState.lightCount, lightingState.currentLightFalloffConstant,
                    lightingState.currentLightFalloffLinear,
                    lightingState.currentLightFalloffQuadratic);

    lightingState.lightCount++;
}

void PGraphicsOpenGL_3::directionalLight(const float r, const float g, const float b, const float nx, const float ny, const float nz) {
    lights_enabled = true;
    if (lightingState.lightCount >= lightingState.MAX_LIGHTS) {
        return;
    }

    glm::vec4 c;
    interpret_color_mode(c, r, g, b, color_mode_state.range.a);

    lightingState.lightType[lightingState.lightCount] = LightingState::DIRECTIONAL;

    setLightPosition(lightingState.lightCount, 0, 0, 0, true); // directional = true
    setLightNormal(lightingState.lightCount, nx, ny, nz);

    setNoLightAmbient(lightingState.lightCount);
    setLightDiffuse(lightingState.lightCount, c.r, c.g, c.b);
    setLightSpecular(lightingState.lightCount,
                     lightingState.currentLightSpecular.r,
                     lightingState.currentLightSpecular.g,
                     lightingState.currentLightSpecular.b);
    setNoLightSpot(lightingState.lightCount);
    setNoLightFalloff(lightingState.lightCount);

    lightingState.lightCount++;
}

void PGraphicsOpenGL_3::pointLight(const float r, const float g, const float b, const float x, const float y, const float z) {
    lights_enabled = true;
    if (lightingState.lightCount >= lightingState.MAX_LIGHTS) {
        return;
    }

    glm::vec4 c;
    interpret_color_mode(c, r, g, b, color_mode_state.range.a);

    lightingState.lightType[lightingState.lightCount] = LightingState::POINT;

    setLightPosition(lightingState.lightCount, x, y, z, false);
    setLightNormal(lightingState.lightCount, 0, 0, 0);

    setNoLightAmbient(lightingState.lightCount);
    setLightDiffuse(lightingState.lightCount, c.r, c.g, c.b);
    setLightSpecular(lightingState.lightCount,
                     lightingState.currentLightSpecular.r,
                     lightingState.currentLightSpecular.g,
                     lightingState.currentLightSpecular.b);
    setNoLightSpot(lightingState.lightCount);
    setLightFalloff(lightingState.lightCount,
                    lightingState.currentLightFalloffConstant,
                    lightingState.currentLightFalloffLinear,
                    lightingState.currentLightFalloffQuadratic);

    lightingState.lightCount++;
}

void PGraphicsOpenGL_3::spotLight(const float r, const float g, const float b, const float x, const float y, const float z,
                                  const float nx, const float ny, const float nz, const float angle, const float concentration) {
    lights_enabled = true;
    if (lightingState.lightCount >= lightingState.MAX_LIGHTS) {
        return;
    }

    glm::vec4 c;
    interpret_color_mode(c, r, g, b, color_mode_state.range.a);

    lightingState.lightType[lightingState.lightCount] = LightingState::SPOT;

    setLightPosition(lightingState.lightCount, x, y, z, false);
    setLightNormal(lightingState.lightCount, nx, ny, nz);

    setNoLightAmbient(lightingState.lightCount);
    setLightDiffuse(lightingState.lightCount, c.r, c.g, c.b);
    setLightSpecular(lightingState.lightCount,
                     lightingState.currentLightSpecular.r,
                     lightingState.currentLightSpecular.g,
                     lightingState.currentLightSpecular.b);
    setLightSpot(lightingState.lightCount, angle, concentration);
    setLightFalloff(lightingState.lightCount,
                    lightingState.currentLightFalloffConstant,
                    lightingState.currentLightFalloffLinear,
                    lightingState.currentLightFalloffQuadratic);

    lightingState.lightCount++;
}

void PGraphicsOpenGL_3::lightFalloff(const float constant, const float linear, const float quadratic) {
    lightingState.currentLightFalloffConstant  = constant;
    lightingState.currentLightFalloffLinear    = linear;
    lightingState.currentLightFalloffQuadratic = quadratic;
}

void PGraphicsOpenGL_3::lightSpecular(const float r, const float g, const float b) {
    glm::vec4 c;
    interpret_color_mode(c, r, g, b, color_mode_state.range.a);
    lightingState.currentLightSpecular = glm::vec3(c.r, c.g, c.b);
}

void PGraphicsOpenGL_3::ambient(const float r, const float g, const float b) {
    glm::vec4 c;
    interpret_color_mode(c, r, g, b, color_mode_state.range.a);
    lightingState.ambient = glm::vec4(c.r, c.g, c.b, 1.0f);
}

void PGraphicsOpenGL_3::specular(const float r, const float g, const float b) {
    glm::vec4 c;
    interpret_color_mode(c, r, g, b, color_mode_state.range.a);
    lightingState.specular = glm::vec4(c.r, c.g, c.b, 1.0f);
}

void PGraphicsOpenGL_3::emissive(const float r, const float g, const float b) {
    glm::vec4 c;
    interpret_color_mode(c, r, g, b, color_mode_state.range.a);
    lightingState.emissive = glm::vec4(c.r, c.g, c.b, 1.0f);
}

void PGraphicsOpenGL_3::shininess(const float s) {
    lightingState.shininess = s;
}

void PGraphicsOpenGL_3::setLightPosition(const int num, const float x, const float y, const float z, const bool directional) {
    // Transform to view/eye space so the shader lighting equations are in a consistent space
    const glm::vec4 worldPos(x, y, z, directional ? 0.0f : 1.0f);
    lightingState.lightPositions[num] = view_matrix * worldPos;
}

void PGraphicsOpenGL_3::setLightNormal(const int num, const float dx, const float dy, const float dz) {
    glm::vec3 normal(dx, dy, dz);
    if (glm::length(normal) > 0.0f) {
        // Transform direction by the view matrix (upper-left 3x3; no translation for directions)
        normal = glm::normalize(glm::mat3(view_matrix) * normal);
    }
    lightingState.lightNormals[num] = normal;
}

void PGraphicsOpenGL_3::setLightAmbient(const int num, const float r, const float g, const float b) {
    lightingState.lightAmbientColors[num] = glm::vec3(r, g, b);
}

void PGraphicsOpenGL_3::setNoLightAmbient(const int num) {
    lightingState.lightAmbientColors[num] = glm::vec3(0.0f);
}

void PGraphicsOpenGL_3::setLightDiffuse(const int num, const float r, const float g, const float b) {
    lightingState.lightDiffuseColors[num] = glm::vec3(r, g, b);
}

void PGraphicsOpenGL_3::setNoLightDiffuse(const int num) {
    lightingState.lightDiffuseColors[num] = glm::vec3(0.0f);
}

void PGraphicsOpenGL_3::setLightSpecular(const int num, const float r, const float g, const float b) {
    lightingState.lightSpecularColors[num] = glm::vec3(r, g, b);
}

void PGraphicsOpenGL_3::setNoLightSpecular(const int num) {
    lightingState.lightSpecularColors[num] = glm::vec3(0.0f);
}

void PGraphicsOpenGL_3::setLightFalloff(const int num, const float constant, const float linear, const float quadratic) {
    lightingState.lightFalloffCoeffs[num] = glm::vec3(constant, linear, quadratic);
}

void PGraphicsOpenGL_3::setNoLightFalloff(const int num) {
    lightingState.lightFalloffCoeffs[num] = glm::vec3(1.0f, 0.0f, 0.0f);
}

void PGraphicsOpenGL_3::setLightSpot(const int num, const float angle, const float concentration) {
    lightingState.lightSpotParams[num] = glm::vec2(std::max(0.0f, std::cos(angle)), concentration);
}

void PGraphicsOpenGL_3::setNoLightSpot(const int num) {
    lightingState.lightSpotParams[num] = glm::vec2(-1.0f, 0.0f); // -1 disables spotlight
}

void PGraphicsOpenGL_3::upload_colorbuffer(uint32_t* pixels) {
    if (pixels == nullptr) {
        error_in_function("pixels pointer is null, cannot upload color buffer.");
        return;
    }

    if (render_to_offscreen) {
        if (!framebuffer.msaa) {
            // --- non-MSAA: async upload via unpack PBO ---
            OGL3_ensure_unpack_pbo(framebuffer.width, framebuffer.height);

            const GLsizeiptr buf_size = static_cast<GLsizeiptr>(framebuffer.width) * framebuffer.height * DEFAULT_BYTES_PER_PIXELS;

            glBindBuffer(GL_PIXEL_UNPACK_BUFFER, unpack_pbo);
            // orphan the buffer to avoid pipeline stalls, then upload
            glBufferData(GL_PIXEL_UNPACK_BUFFER, buf_size, nullptr, GL_STREAM_DRAW);
            void* dst = glMapBufferRange(GL_PIXEL_UNPACK_BUFFER, 0, buf_size,
                                         GL_MAP_WRITE_BIT | GL_MAP_INVALIDATE_BUFFER_BIT);
            if (dst) {
                const int row_bytes = framebuffer.width * DEFAULT_BYTES_PER_PIXELS;
                for (int row = 0; row < framebuffer.height; ++row) {
                    memcpy(static_cast<uint8_t*>(dst) + row * row_bytes,
                           pixels + (framebuffer.height - 1 - row) * framebuffer.width,
                           row_bytes);
                }
                glUnmapBuffer(GL_PIXEL_UNPACK_BUFFER);
            }

            push_texture_id();
            OGL_bind_texture(framebuffer.texture_id);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0,
                            framebuffer.width, framebuffer.height,
                            UMFELD_DEFAULT_EXTERNAL_PIXEL_FORMAT,
                            UMFELD_DEFAULT_TEXTURE_PIXEL_TYPE,
                            nullptr); // nullptr → reads from the bound unpack PBO
            glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
            pop_texture_id();
            // NOTE: no flip calls — pixels[] is never mutated

        } else {
            // --- MSAA: draw pixels into the MSAA FBO via a cached intermediate texture ---
            const int w = framebuffer.width;
            const int h = framebuffer.height;

            // (re)create the intermediate texture only when dimensions change
            if (msaa_upload_tex == 0 || msaa_upload_w != w || msaa_upload_h != h) {
                if (msaa_upload_tex) { glDeleteTextures(1, &msaa_upload_tex); }
                glGenTextures(1, &msaa_upload_tex);
                glBindTexture(GL_TEXTURE_2D, msaa_upload_tex);
                glTexImage2D(GL_TEXTURE_2D, 0,
                             UMFELD_DEFAULT_INTERNAL_PIXEL_FORMAT,
                             w, h, 0,
                             UMFELD_DEFAULT_EXTERNAL_PIXEL_FORMAT,
                             UMFELD_DEFAULT_TEXTURE_PIXEL_TYPE,
                             nullptr);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glBindTexture(GL_TEXTURE_2D, 0);
                msaa_upload_w = w;
                msaa_upload_h = h;
            }

            // upload pixels to the cached intermediate texture
            glBindTexture(GL_TEXTURE_2D, msaa_upload_tex);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0,
                            w, h,
                            UMFELD_DEFAULT_EXTERNAL_PIXEL_FORMAT,
                            UMFELD_DEFAULT_TEXTURE_PIXEL_TYPE,
                            pixels);
            glBindTexture(GL_TEXTURE_2D, 0);

            store_fbo_state();
            bind_fbo();
            glViewport(0, 0, w, h);

            push_texture_id();
            OGL_bind_texture(msaa_upload_tex);
            OGL3_draw_fullscreen_texture(msaa_upload_tex);
            pop_texture_id();

            restore_fbo_state();
        }
    } else {
        push_texture_id();
        OGL_bind_texture(texture_id);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0,
                        this->framebuffer.width,
                        this->framebuffer.height,
                        UMFELD_DEFAULT_EXTERNAL_PIXEL_FORMAT,
                        UMFELD_DEFAULT_TEXTURE_PIXEL_TYPE,
                        pixels);
        OGL3_draw_fullscreen_texture(texture_id);
        pop_texture_id();
    }
}

void PGraphicsOpenGL_3::OGL3_read_pixels(const int width, const int height, void* dst) {
    // lowest-level readback: assumes the correct FBO is already bound
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(0, 0, width, height,
                 UMFELD_DEFAULT_EXTERNAL_PIXEL_FORMAT,
                 UMFELD_DEFAULT_TEXTURE_PIXEL_TYPE,
                 dst);
}

void PGraphicsOpenGL_3::download_colorbuffer(uint32_t* pixels, const bool immediate) {
    if (pixels == nullptr) {
        error_in_function("pixels pointer is null.");
        return;
    }
    OGL3_prepare_read_fbo(framebuffer.width, framebuffer.height);
    OGL3_pbo_readback(pixels, framebuffer.width, framebuffer.height, immediate);
}

void PGraphicsOpenGL_3::download_colorbuffer(uint32_t* pixels, const int logical_w, const int logical_h, const bool immediate) {
    if (pixels == nullptr) {
        error_in_function("pixels pointer is null.");
        return;
    }
    // if no downscale needed, use the physical path
    if (logical_w == framebuffer.width && logical_h == framebuffer.height) {
        download_colorbuffer(pixels, immediate);
        return;
    }
    OGL3_prepare_read_fbo(logical_w, logical_h);
    OGL3_pbo_readback(pixels, logical_w, logical_h, immediate);
}

void PGraphicsOpenGL_3::OGL3_prepare_read_fbo(const int out_w, const int out_h) {
    // Binds the correct FBO for reading at the requested output dimensions:
    //   - if out == physical: bind framebuffer.id (or resolve MSAA first)
    //   - if out < physical:  resolve MSAA if needed, then blit → logical_fbo via GL_LINEAR
    // After this call the correct FBO is bound as GL_FRAMEBUFFER, ready for glReadPixels.

    const int phys_w = framebuffer.width;
    const int phys_h = framebuffer.height;

    if (out_w == phys_w && out_h == phys_h) {
        // physical size path — resolve MSAA if needed, then bind source directly
        if (render_to_offscreen) {
            if (framebuffer.msaa) {
                OGL3_ensure_resolve_fbo(phys_w, phys_h);
                glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(framebuffer.id));
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER, resolve_fbo);
                glBlitFramebuffer(0, 0, phys_w, phys_h, 0, 0, phys_w, phys_h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
                glBindFramebuffer(GL_FRAMEBUFFER, resolve_fbo);
            } else {
                glBindFramebuffer(GL_FRAMEBUFFER, framebuffer.id);
            }
        } else {
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
        }
    } else {
        // logical size path — resolve MSAA → src_fbo, then blit to logical_fbo at out size
        GLuint src_fbo;
        if (render_to_offscreen) {
            if (framebuffer.msaa) {
                OGL3_ensure_resolve_fbo(phys_w, phys_h);
                glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(framebuffer.id));
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER, resolve_fbo);
                glBlitFramebuffer(0, 0, phys_w, phys_h, 0, 0, phys_w, phys_h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
                src_fbo = resolve_fbo;
            } else {
                src_fbo = static_cast<GLuint>(framebuffer.id);
            }
        } else {
            src_fbo = 0;
        }
        OGL3_ensure_logical_fbo(out_w, out_h);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, src_fbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, logical_fbo);
        glBlitFramebuffer(0, 0, phys_w, phys_h, 0, 0, out_w, out_h, GL_COLOR_BUFFER_BIT, GL_LINEAR);
        glBindFramebuffer(GL_FRAMEBUFFER, logical_fbo);
    }
}

void PGraphicsOpenGL_3::OGL3_pbo_readback(uint32_t* dst, const int w, const int h, const bool immediate) {
    // Reads pixels from the currently bound FBO into dst.
    // immediate=true : synchronous glReadPixels — current-frame accurate, ~1ms stall
    // immediate=false: double-buffered async PBO — 1-frame latency, near-zero stall

    if (immediate) {
        std::vector<uint32_t> tmp(static_cast<size_t>(w) * h);
        OGL3_read_pixels(w, h, tmp.data());
        if (render_to_offscreen) { glBindFramebuffer(GL_FRAMEBUFFER, framebuffer.id); }
        const int row_bytes = w * DEFAULT_BYTES_PER_PIXELS;
        for (int row = 0; row < h; ++row) {
            memcpy(reinterpret_cast<uint8_t*>(dst) + (h - 1 - row) * row_bytes,
                   reinterpret_cast<const uint8_t*>(tmp.data()) + row * row_bytes,
                   row_bytes);
        }
        return;
    }

    OGL3_ensure_pack_pbos(w, h);
    const int write_idx = pack_pbo_index;
    const int read_idx  = 1 - write_idx;

    // issue async DMA into the write-side PBO — returns immediately
    glBindBuffer(GL_PIXEL_PACK_BUFFER, pack_pbo[write_idx]);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(0, 0, w, h, UMFELD_DEFAULT_EXTERNAL_PIXEL_FORMAT, UMFELD_DEFAULT_TEXTURE_PIXEL_TYPE, nullptr);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);

    // map the read-side PBO (written last frame — DMA guaranteed complete after 1 frame)
    const size_t buf_size = static_cast<size_t>(w) * h * DEFAULT_BYTES_PER_PIXELS;
    const int    row_bytes = w * DEFAULT_BYTES_PER_PIXELS;
    if (pack_pbo_pending) {
        glBindBuffer(GL_PIXEL_PACK_BUFFER, pack_pbo[read_idx]);
        const void* src = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, static_cast<GLsizeiptr>(buf_size),
                                           GL_MAP_READ_BIT | GL_MAP_UNSYNCHRONIZED_BIT);
        if (src) {
            for (int row = 0; row < h; ++row) {
                memcpy(reinterpret_cast<uint8_t*>(dst) + (h - 1 - row) * row_bytes,
                       static_cast<const uint8_t*>(src) + row * row_bytes,
                       row_bytes);
            }
            glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
        }
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    } else {
        // first call only: synchronous read from the FBO bound by OGL3_prepare_read_fbo
        // (logical_fbo for retina d>1, framebuffer for d=1) — must NOT re-bind framebuffer.id before this
        std::vector<uint32_t> tmp(static_cast<size_t>(w) * h);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        OGL3_read_pixels(w, h, tmp.data());
        for (int row = 0; row < h; ++row) {
            memcpy(reinterpret_cast<uint8_t*>(dst) + (h - 1 - row) * row_bytes,
                   reinterpret_cast<const uint8_t*>(tmp.data()) + row * row_bytes,
                   row_bytes);
        }
        for (int i = 0; i < PBO_COUNT; ++i) {
            glBindBuffer(GL_PIXEL_PACK_BUFFER, pack_pbo[i]);
            glBufferSubData(GL_PIXEL_PACK_BUFFER, 0, static_cast<GLsizeiptr>(buf_size), tmp.data());
        }
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    }

    // restore FBO binding after all reads are complete
    if (render_to_offscreen) { glBindFramebuffer(GL_FRAMEBUFFER, framebuffer.id); }

    pack_pbo_pending = true;
    pack_pbo_index   = read_idx;
    // NOTE: final OGL3_flip_pixel_buffer_size is removed — flip is absorbed into the copy above
}

void PGraphicsOpenGL_3::OGL3_resolve_msaa_and_read(const int width, const int height, void* dst) {
    OGL3_ensure_resolve_fbo(width, height);

    glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(framebuffer.id));
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, resolve_fbo);
    glBlitFramebuffer(0, 0, width, height,
                      0, 0, width, height,
                      GL_COLOR_BUFFER_BIT, GL_NEAREST);

    glBindFramebuffer(GL_FRAMEBUFFER, resolve_fbo);
    OGL3_read_pixels(width, height, dst);
}

void PGraphicsOpenGL_3::OGL3_ensure_resolve_fbo(const int width, const int height) {
    if (resolve_fbo != 0 && resolve_w == width && resolve_h == height) { return; }

    if (resolve_fbo) {
        glDeleteFramebuffers(1, &resolve_fbo);
        resolve_fbo = 0;
    }
    if (resolve_tex) {
        glDeleteTextures(1, &resolve_tex);
        resolve_tex = 0;
    }

    glGenTextures(1, &resolve_tex);
    glBindTexture(GL_TEXTURE_2D, resolve_tex);
    glTexImage2D(GL_TEXTURE_2D, 0,
                 UMFELD_DEFAULT_INTERNAL_PIXEL_FORMAT,
                 width, height,
                 0, UMFELD_DEFAULT_EXTERNAL_PIXEL_FORMAT,
                 UMFELD_DEFAULT_TEXTURE_PIXEL_TYPE,
                 nullptr);
    glBindTexture(GL_TEXTURE_2D, 0);

    glGenFramebuffers(1, &resolve_fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, resolve_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, resolve_tex, 0);

    resolve_w = width;
    resolve_h = height;
}

void PGraphicsOpenGL_3::OGL3_ensure_logical_fbo(const int logical_w, const int logical_h) {
    if (logical_fbo != 0 && logical_fbo_w == logical_w && logical_fbo_h == logical_h) { return; }

    if (logical_fbo) {
        glDeleteFramebuffers(1, &logical_fbo);
        logical_fbo = 0;
    }
    if (logical_tex) {
        glDeleteTextures(1, &logical_tex);
        logical_tex = 0;
    }

    glGenTextures(1, &logical_tex);
    glBindTexture(GL_TEXTURE_2D, logical_tex);
    glTexImage2D(GL_TEXTURE_2D, 0,
                 UMFELD_DEFAULT_INTERNAL_PIXEL_FORMAT,
                 logical_w, logical_h,
                 0, UMFELD_DEFAULT_EXTERNAL_PIXEL_FORMAT,
                 UMFELD_DEFAULT_TEXTURE_PIXEL_TYPE,
                 nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);

    glGenFramebuffers(1, &logical_fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, logical_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, logical_tex, 0);

    logical_fbo_w = logical_w;
    logical_fbo_h = logical_h;
}

void PGraphicsOpenGL_3::OGL3_ensure_pack_pbos(const int width, const int height) {
    if (pack_pbo[0] != 0 && pack_pbo_w == width && pack_pbo_h == height) { return; }

    if (pack_pbo[0]) {
        glDeleteBuffers(PBO_COUNT, pack_pbo);
        pack_pbo[0] = pack_pbo[1] = 0;
    }
    pack_pbo_pending = false;
    pack_pbo_index   = 0;

    const GLsizeiptr size = static_cast<GLsizeiptr>(width) * height * DEFAULT_BYTES_PER_PIXELS;
    glGenBuffers(PBO_COUNT, pack_pbo);
    for (int i = 0; i < PBO_COUNT; ++i) {
        glBindBuffer(GL_PIXEL_PACK_BUFFER, pack_pbo[i]);
        glBufferData(GL_PIXEL_PACK_BUFFER, size, nullptr, GL_STREAM_READ);
    }
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);

    pack_pbo_w = width;
    pack_pbo_h = height;
}

void PGraphicsOpenGL_3::OGL3_ensure_tex_pack_pbos(const int width, const int height) {
    if (tex_pack_pbo[0] != 0 && tex_pack_pbo_w == width && tex_pack_pbo_h == height) { return; }

    if (tex_pack_pbo[0]) {
        glDeleteBuffers(PBO_COUNT, tex_pack_pbo);
        tex_pack_pbo[0] = tex_pack_pbo[1] = 0;
    }
    tex_pack_pbo_pending = false;
    tex_pack_pbo_index   = 0;

    const GLsizeiptr size = static_cast<GLsizeiptr>(width) * height * DEFAULT_BYTES_PER_PIXELS;
    glGenBuffers(PBO_COUNT, tex_pack_pbo);
    for (int i = 0; i < PBO_COUNT; ++i) {
        glBindBuffer(GL_PIXEL_PACK_BUFFER, tex_pack_pbo[i]);
        glBufferData(GL_PIXEL_PACK_BUFFER, size, nullptr, GL_STREAM_READ);
    }
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);

    tex_pack_pbo_w = width;
    tex_pack_pbo_h = height;
}

void PGraphicsOpenGL_3::OGL3_pbo_download_texture(const GLuint texture_id,
                                                   const int    w,
                                                   const int    h,
                                                   void*        dst,
                                                   const bool   immediate) {
    // Attach the texture to the persistent texture_read_fbo for readback.
    if (texture_read_fbo == 0) { glGenFramebuffers(1, &texture_read_fbo); }
    glBindFramebuffer(GL_FRAMEBUFFER, texture_read_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture_id, 0);

    if (immediate) {
        // Synchronous path — current-frame accurate, GPU stall
        std::vector<uint32_t> tmp(static_cast<size_t>(w) * h);
        OGL3_read_pixels(w, h, tmp.data());
        glBindFramebuffer(GL_FRAMEBUFFER, render_to_offscreen ? static_cast<GLuint>(framebuffer.id) : 0);
        const int row_bytes = w * DEFAULT_BYTES_PER_PIXELS;
        for (int row = 0; row < h; ++row) {
            memcpy(static_cast<uint8_t*>(dst) + (h - 1 - row) * row_bytes,
                   reinterpret_cast<const uint8_t*>(tmp.data()) + row * row_bytes,
                   row_bytes);
        }
        return;
    }

    OGL3_ensure_tex_pack_pbos(w, h);
    const int write_idx = tex_pack_pbo_index;
    const int read_idx  = 1 - write_idx;

    // Issue async DMA into the write-side PBO — returns immediately
    glBindBuffer(GL_PIXEL_PACK_BUFFER, tex_pack_pbo[write_idx]);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(0, 0, w, h, UMFELD_DEFAULT_EXTERNAL_PIXEL_FORMAT, UMFELD_DEFAULT_TEXTURE_PIXEL_TYPE, nullptr);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);

    glBindFramebuffer(GL_FRAMEBUFFER, render_to_offscreen ? static_cast<GLuint>(framebuffer.id) : 0);

    const size_t buf_size = static_cast<size_t>(w) * h * DEFAULT_BYTES_PER_PIXELS;
    const int    row_bytes = w * DEFAULT_BYTES_PER_PIXELS;

    if (tex_pack_pbo_pending) {
        // Steady state: map the read-side PBO (written last frame — DMA complete)
        glBindBuffer(GL_PIXEL_PACK_BUFFER, tex_pack_pbo[read_idx]);
        const void* src = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, static_cast<GLsizeiptr>(buf_size),
                                           GL_MAP_READ_BIT | GL_MAP_UNSYNCHRONIZED_BIT);
        if (src) {
            for (int row = 0; row < h; ++row) {
                memcpy(static_cast<uint8_t*>(dst) + (h - 1 - row) * row_bytes,
                       static_cast<const uint8_t*>(src) + row * row_bytes,
                       row_bytes);
            }
            glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
        }
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    } else {
        // First call only: warm both PBO slots synchronously
        std::vector<uint32_t> tmp(static_cast<size_t>(w) * h);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        OGL3_read_pixels(w, h, tmp.data());
        // Flip into dst
        for (int row = 0; row < h; ++row) {
            memcpy(static_cast<uint8_t*>(dst) + (h - 1 - row) * row_bytes,
                   reinterpret_cast<const uint8_t*>(tmp.data()) + row * row_bytes,
                   row_bytes);
        }
        // Seed both PBO slots with the raw (unflipped) data for future DMA comparisons
        for (int i = 0; i < PBO_COUNT; ++i) {
            glBindBuffer(GL_PIXEL_PACK_BUFFER, tex_pack_pbo[i]);
            glBufferSubData(GL_PIXEL_PACK_BUFFER, 0, static_cast<GLsizeiptr>(buf_size), tmp.data());
        }
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    }

    tex_pack_pbo_pending = true;
    tex_pack_pbo_index   = read_idx;
}

void PGraphicsOpenGL_3::OGL3_ensure_save_pbos(const int width, const int height) {
    if (save_pbo[0] != 0 && save_pbo_w == width && save_pbo_h == height) { return; }

    if (save_pbo[0]) {
        glDeleteBuffers(PBO_COUNT, save_pbo);
        save_pbo[0] = save_pbo[1] = 0;
    }
    save_pbo_pending = false;
    save_pbo_index   = 0;

    const GLsizeiptr size = static_cast<GLsizeiptr>(width) * height * DEFAULT_BYTES_PER_PIXELS;
    glGenBuffers(PBO_COUNT, save_pbo);
    for (int i = 0; i < PBO_COUNT; ++i) {
        glBindBuffer(GL_PIXEL_PACK_BUFFER, save_pbo[i]);
        glBufferData(GL_PIXEL_PACK_BUFFER, size, nullptr, GL_STREAM_READ);
    }
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);

    save_pbo_w = width;
    save_pbo_h = height;
}

void PGraphicsOpenGL_3::OGL3_ensure_unpack_pbo(const int width, const int height) {
    if (unpack_pbo != 0 && unpack_pbo_w == width && unpack_pbo_h == height) { return; }

    if (unpack_pbo) {
        glDeleteBuffers(1, &unpack_pbo);
        unpack_pbo = 0;
    }

    const GLsizeiptr size = static_cast<GLsizeiptr>(width) * height * DEFAULT_BYTES_PER_PIXELS;
    glGenBuffers(1, &unpack_pbo);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, unpack_pbo);
    glBufferData(GL_PIXEL_UNPACK_BUFFER, size, nullptr, GL_STREAM_DRAW);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);

    unpack_pbo_w = width;
    unpack_pbo_h = height;
}

void PGraphicsOpenGL_3::OGL3_destroy_pbos() {
    if (pack_pbo[0]) {
        glDeleteBuffers(PBO_COUNT, pack_pbo);
        pack_pbo[0] = pack_pbo[1] = 0;
    }
    if (unpack_pbo) {
        glDeleteBuffers(1, &unpack_pbo);
        unpack_pbo = 0;
    }
    if (tex_pack_pbo[0]) {
        glDeleteBuffers(PBO_COUNT, tex_pack_pbo);
        tex_pack_pbo[0] = tex_pack_pbo[1] = 0;
    }
    pack_pbo_pending     = false;
    tex_pack_pbo_pending = false;
}

void PGraphicsOpenGL_3::OGL3_read_pixels_from_texture(const GLuint texture_id, const int width, const int height, void* dst) {
    // Use a persistent FBO — created once, re-attached to each texture.
    // glFramebufferTexture2D is inexpensive; glGenFramebuffers/glDeleteFramebuffers every call is not.
    if (texture_read_fbo == 0) { glGenFramebuffers(1, &texture_read_fbo); }
    glBindFramebuffer(GL_FRAMEBUFFER, texture_read_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture_id, 0);
    OGL3_read_pixels(width, height, dst);
    glBindFramebuffer(GL_FRAMEBUFFER, render_to_offscreen ? static_cast<GLuint>(framebuffer.id) : 0);
}

void PGraphicsOpenGL_3::OGL3_flip_pixel_buffer_size(uint32_t* pixels, const int w, const int h) {
    const size_t sz  = w * sizeof(uint32_t);
    const auto   tmp = static_cast<uint32_t*>(alloca(sz));
    for (int y = 0; y < h / 2; ++y) {
        uint32_t* row_top = pixels + y * w;
        uint32_t* row_bot = pixels + (h - 1 - y) * w;
        memcpy(tmp, row_top, sz);
        memcpy(row_top, row_bot, sz);
        memcpy(row_bot, tmp, sz);
    }
}

void PGraphicsOpenGL_3::OGL3_flip_pixel_buffer(uint32_t* pixels) {
    const int d = displayDensity();
    OGL3_flip_pixel_buffer_size(pixels,
                                static_cast<int>(width) * d,
                                static_cast<int>(height) * d);
}

void PGraphicsOpenGL_3::OGL3_draw_fullscreen_texture(const GLuint texture_id) const {
    if (shader_fullscreen_texture == nullptr) {
        return;
    }
    shader_fullscreen_texture->use();
    shader_fullscreen_texture->set_texture("u_texture_unit", texture_id, 0);
    // VAO must be bound in core profile
    static GLuint empty_VAO = 0;
    if (empty_VAO == 0) {
        glGenVertexArrays(1, &empty_VAO);
    }
    glBindVertexArray(empty_VAO);
    glDrawArrays(GL_TRIANGLES, 0, 3); // single fullscreen triangle
    glBindVertexArray(0);
}

void PGraphicsOpenGL_3::pass(PShader* sh) {
    if (sh == nullptr) { return; }
    static GLuint empty_VAO = 0;
    if (empty_VAO == 0) {
        glGenVertexArrays(1, &empty_VAO);
    }
    sh->use();
    glBindVertexArray(empty_VAO);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
}

#endif // UMFELD_PGRAPHICS_OPENGLV33_CPP