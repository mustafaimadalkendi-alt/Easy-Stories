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

#ifdef OPENGL_ES_2_0

#include <vector>

#include "UmfeldSDLOpenGL.h"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "Umfeld.h"
#include "PGraphicsOpenGLConstants.h"
#include "PGraphicsOpenGL.h"
#include "PGraphicsOpenGL_ES_2_0.h"
#include "Vertex.h"
#include "Geometry.h"
#include "VertexBuffer.h"
#include "PShader.h"
#include "ShaderSourceColorES2.h"
#include "ShaderSourceColorLightsES2.h"
#include "ShaderSourceFullscreenES2.h"
#include "ShaderSourceLineES2.h"
#include "ShaderSourcePointES2.h"
#include "ShaderSourceTextureES2.h"
#include "ShaderSourceTextureLightsES2.h"
#include "UShapeRendererOpenGL_ES_2_0.h"

#if UMFELD_DEBUG_PGRAPHICS_OPENGL_3_ERRORS
#define UMFELD_PGRAPHICS_ES2_CHECK_ERRORS(msg) \
    do {                                       \
        PGraphicsOpenGL::OGL_check_error(msg); \
    } while (0)
#else
#define UMFELD_PGRAPHICS_ES2_CHECK_ERRORS(msg)
#endif

using namespace umfeld;

PGraphicsOpenGL_ES_2_0::PGraphicsOpenGL_ES_2_0(const bool render_to_offscreen) : PImage(0, 0) {
    this->render_to_offscreen = render_to_offscreen;
    PGraphicsOpenGL::blendMode(BLEND);
}

PGraphicsOpenGL_ES_2_0::~PGraphicsOpenGL_ES_2_0() {
    if (texture_read_fbo) { glDeleteFramebuffers(1, &texture_read_fbo); texture_read_fbo = 0; }
    if (fullscreen_vbo)   { glDeleteBuffers(1, &fullscreen_vbo);        fullscreen_vbo   = 0; }
}

// ES2: line quad generation is identical to OGL3 version
void PGraphicsOpenGL_ES_2_0::ES2_add_line_quad(const Vertex& p0, const Vertex& p1, float thickness, std::vector<Vertex>& out) {
    glm::vec3         dir = p1.position - p0.position;
    glm::aligned_vec4 normal(dir, thickness);
    Vertex            v0, v1, v2, v3;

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

    out.push_back(v0);
    out.push_back(v1);
    out.push_back(v2);
    out.push_back(v2);
    out.push_back(v1);
    out.push_back(v3);
}

void PGraphicsOpenGL_ES_2_0::ES2_add_line_quad_and_bevel(const Vertex& p0, const Vertex& p1, const Vertex& p2, float thickness, std::vector<Vertex>& out) {
    glm::vec3         dir = p1.position - p0.position;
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

    out.push_back(v0);
    out.push_back(v1);
    out.push_back(v2);
    out.push_back(v2);
    out.push_back(v1);
    out.push_back(v3);

    // bevel triangles
    glm::vec3         dir_next = p2.position - p1.position;
    glm::aligned_vec4 normal_prev(dir, thickness);
    glm::aligned_vec4 normal_next(dir_next, thickness);

    Vertex bv0, bv1, bv2;
    bv0.position = p1.position;
    bv1.position = p1.position;
    bv2.position = p1.position;
    bv0.color = p1.color;
    bv1.color = p1.color;
    bv2.color = p1.color;
    bv0.normal = glm::vec4(0, 0, 0, 0);
    bv1.normal = normal_prev;
    bv2.normal = normal_next;
    out.push_back(bv0);
    out.push_back(bv1);
    out.push_back(bv2);

    Vertex bv3, bv4, bv5;
    bv3.position = p1.position;
    bv4.position = p1.position;
    bv5.position = p1.position;
    bv3.color = p1.color;
    bv4.color = p1.color;
    bv5.color = p1.color;
    normal_prev.w = -thickness;
    normal_next.w = -thickness;
    bv3.normal = glm::vec4(0, 0, 0, 0);
    bv4.normal = normal_next;
    bv5.normal = normal_prev;
    out.push_back(bv3);
    out.push_back(bv4);
    out.push_back(bv5);
}

/* --- UTILITIES --- */

void PGraphicsOpenGL_ES_2_0::beginDraw() {
    if (render_to_offscreen) {
        store_fbo_state();
    }
    noLights();
    resetShader();
    PGraphicsOpenGL::beginDraw();
    texture(nullptr);
}

void PGraphicsOpenGL_ES_2_0::endDraw() {
    PGraphicsOpenGL::endDraw();
}

void PGraphicsOpenGL_ES_2_0::texture(PImage* img) {
    PGraphics::texture(img);
    if (img != nullptr) {
        texture_update_and_bind(img);
    } else {
        texture_update_and_bind(nullptr);
    }
}

void PGraphicsOpenGL_ES_2_0::render_framebuffer_to_screen(const bool use_blit) {
    // ES2: no glBlitFramebuffer available -- always render via fullscreen textured quad
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);

    ES2_draw_fullscreen_texture(framebuffer.texture_id);
}

void PGraphicsOpenGL_ES_2_0::hint(const uint16_t property) {
    PGraphics::hint(property);
    // ES2: GL_LINE_SMOOTH and GL_LINE_SMOOTH_HINT are not available in OpenGL ES 2.0
    switch (property) {
        case ENABLE_SMOOTH_LINES:
        case DISABLE_SMOOTH_LINES:
            // ES2: line smoothing not supported in ES 2.0
            break;
        default:
            break;
    }
}

void PGraphicsOpenGL_ES_2_0::upload_texture(PImage*         img,
                                            const uint32_t* pixel_data,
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

    if (width <= 0 || height <= 0) {
        error_in_function("invalid width or height");
        return;
    }

    if (offset_x < 0 || offset_y < 0 || offset_x + width > img->width || offset_y + height > img->height) {
        error_in_function("parameters exceed image dimensions");
        return;
    }

    if (img->texture_id < TEXTURE_VALID_ID) {
        OGL_generate_and_upload_image_as_texture(img);
        console_in_function(": texture has not been initialized yet ... trying to initialize");
        if (img->texture_id < TEXTURE_VALID_ID) {
            error_in_function("failed to create texture");
            return;
        }
        console("texture is now initialized.");
        if (offset_x > 0 || offset_y > 0) {
            console_in_function(": offset was ignored (WIP)");
        }
        return;
    }

    const int tmp_bound_texture = get_current_texture_id();
    OGL_bind_texture(img->texture_id);

    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexSubImage2D(GL_TEXTURE_2D,
                    0, offset_x, offset_y,
                    width, height,
                    UMFELD_DEFAULT_EXTERNAL_PIXEL_FORMAT,
                    UMFELD_DEFAULT_TEXTURE_PIXEL_TYPE,
                    pixel_data);

    if (img->get_auto_generate_mipmap()) {
        glGenerateMipmap(GL_TEXTURE_2D); // ES2: glGenerateMipmap is available in ES 2.0
    }

    OGL_bind_texture(tmp_bound_texture);
}

void PGraphicsOpenGL_ES_2_0::download_texture(PImage* img) {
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
    // ES2: no glGetTexImage; attach texture to FBO and use glReadPixels
    ES2_read_pixels_from_texture(static_cast<GLuint>(img->texture_id), img->width, img->height, img->pixels);
}

void PGraphicsOpenGL_ES_2_0::init(uint32_t* pixels, const int width, const int height) {
    this->width        = width;
    this->height       = height;
    framebuffer.width  = width;
    framebuffer.height = height;
    framebuffer.msaa   = false; // ES2: no MSAA support

    if (render_to_offscreen) {
        glGenFramebuffers(1, &framebuffer.id);
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer.id);
        glGenTextures(1, &framebuffer.texture_id);

        glBindTexture(GL_TEXTURE_2D, framebuffer.texture_id);
        glTexImage2D(GL_TEXTURE_2D,
                     0,
                     UMFELD_DEFAULT_INTERNAL_PIXEL_FORMAT,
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

        // ES2: depth buffer -- use GL_DEPTH_COMPONENT16 (core ES 2.0)
        GLuint depthBuffer;
        glGenRenderbuffers(1, &depthBuffer);
        glBindRenderbuffer(GL_RENDERBUFFER, depthBuffer);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT16, framebuffer.width, framebuffer.height);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depthBuffer);

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            error_in_function("framebuffer is not complete!");
        }

        glViewport(0, 0, framebuffer.width, framebuffer.height);
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glBindTexture(GL_TEXTURE_2D, 0);
        texture_id = framebuffer.texture_id;
    } else {
        GLuint _buffer_texture_id;
        glGenTextures(1, &_buffer_texture_id);
        glBindTexture(GL_TEXTURE_2D, _buffer_texture_id);
        glTexImage2D(GL_TEXTURE_2D, 0,
                     UMFELD_DEFAULT_INTERNAL_PIXEL_FORMAT,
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
    const auto            shape_renderer_es2 = new UShapeRendererOpenGL_ES_2_0();
    std::vector<PShader*> shader_batch_programs(NUM_SHADER_PROGRAMS);
    // ES2: use ES 2.0 shader sources
    shader_batch_programs[SHADER_PROGRAM_COLOR]          = loadShader(shader_source_color_es2.get_vertex_source(), shader_source_color_es2.get_fragment_source());
    shader_batch_programs[SHADER_PROGRAM_TEXTURE]        = loadShader(shader_source_texture_es2.get_vertex_source(), shader_source_texture_es2.get_fragment_source());
    shader_batch_programs[SHADER_PROGRAM_COLOR_LIGHTS]   = loadShader(shader_source_color_lights_es2.get_vertex_source(), shader_source_color_lights_es2.get_fragment_source());
    shader_batch_programs[SHADER_PROGRAM_TEXTURE_LIGHTS] = loadShader(shader_source_texture_lights_es2.get_vertex_source(), shader_source_texture_lights_es2.get_fragment_source());
    shader_batch_programs[SHADER_PROGRAM_POINT]          = loadShader(shader_source_point_es2.get_vertex_source(), shader_source_point_es2.get_fragment_source());
    shader_batch_programs[SHADER_PROGRAM_LINE]           = loadShader(shader_source_line_es2.get_vertex_source(), shader_source_line_es2.get_fragment_source());
    shape_renderer_es2->init(this, shader_batch_programs);
    shape_renderer = shape_renderer_es2;

    shader_fullscreen_texture = loadShader(shader_source_fullscreen_es2.get_vertex_source(), shader_source_fullscreen_es2.get_fragment_source());

    // ES2: init fullscreen quad VBO for render_framebuffer_to_screen
    ES2_init_fullscreen_quad();

    if constexpr (sizeof(Vertex) != 64) {
        warning("Vertex struct must be 64 bytes");
    }
}

void PGraphicsOpenGL_ES_2_0::resize(const int new_width, const int new_height, PGraphics* /*graphics*/) {
    if (new_width <= 0 || new_height <= 0) {
        error_in_function("invalid size for resize: ", new_width, " x ", new_height);
        return;
    }

    if (render_to_offscreen) {
        store_fbo_state();
    }

    this->width        = new_width;
    this->height       = new_height;
    framebuffer.width  = new_width;
    framebuffer.height = new_height;

    if (render_to_offscreen) {
        if (framebuffer.id == 0) {
            glGenFramebuffers(1, &framebuffer.id);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer.id);

        if (framebuffer.texture_id == 0) {
            glGenTextures(1, &framebuffer.texture_id);
        }

        glBindTexture(GL_TEXTURE_2D, framebuffer.texture_id);
        glTexImage2D(GL_TEXTURE_2D,
                     0,
                     UMFELD_DEFAULT_INTERNAL_PIXEL_FORMAT,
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

        // ES2: depth buffer
        GLuint depthBuffer;
        glGenRenderbuffers(1, &depthBuffer);
        glBindRenderbuffer(GL_RENDERBUFFER, depthBuffer);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT16, framebuffer.width, framebuffer.height);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depthBuffer);
        glBindTexture(GL_TEXTURE_2D, 0);

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            error_in_function("framebuffer is not complete after resize!");
        }

        glViewport(0, 0, framebuffer.width, framebuffer.height);
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        texture_id = framebuffer.texture_id;
        restore_fbo_state();
    } else {
        if (texture_id == 0) {
            GLuint _buffer_texture_id;
            glGenTextures(1, &_buffer_texture_id);
            texture_id = _buffer_texture_id;
        }
        glBindTexture(GL_TEXTURE_2D, texture_id);
        glTexImage2D(GL_TEXTURE_2D, 0,
                     UMFELD_DEFAULT_INTERNAL_PIXEL_FORMAT,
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
        glViewport(0, 0, new_width, new_height);
    }
}

/* additional */

PShader* PGraphicsOpenGL_ES_2_0::loadShader(const std::string& vertex_code, const std::string& fragment_code, const std::string& geometry_code) {
    // ES2: geometry shaders are not supported -- geometry_code is ignored
    if (!geometry_code.empty()) {
        warning("OpenGL ES 2.0 does not support geometry shaders -- ignoring geometry shader code");
    }
    const auto shader = new PShader();
    const bool result = shader->load(vertex_code, fragment_code, "");
    if (!result) {
        error_in_function("failed to load shader: \n\n", vertex_code, "\n\n", fragment_code);
        delete shader;
        return nullptr;
    }
    // ES2: bind attribute locations after linking (must re-link if needed)
    // ES2: attribute locations are bound by convention matching Vertex struct
    GLuint prog = shader->get_program_id();
    glBindAttribLocation(prog, Vertex::ATTRIBUTE_LOCATION_POSITION, "a_position");
    glBindAttribLocation(prog, Vertex::ATTRIBUTE_LOCATION_NORMAL, "a_normal");
    glBindAttribLocation(prog, Vertex::ATTRIBUTE_LOCATION_COLOR, "a_color");
    glBindAttribLocation(prog, Vertex::ATTRIBUTE_LOCATION_TEXCOORD, "a_tex_coord");
    // ES2: re-link after binding attribute locations
    glLinkProgram(prog);
    return shader;
}

void PGraphicsOpenGL_ES_2_0::shader(PShader* shader) {
    if (shader != nullptr) {
        glUseProgram(shader->get_program_id());
    }
    PGraphics::shader(shader);
}

void PGraphicsOpenGL_ES_2_0::resetShader() {
    PGraphics::resetShader();
    glUseProgram(0);
}

bool PGraphicsOpenGL_ES_2_0::read_framebuffer(std::vector<unsigned char>& pixels, const bool use_logical_size) {
    const int d     = displayDensity();
    const int out_w = (use_logical_size && d > 1) ? static_cast<int>(width)  : framebuffer.width;
    const int out_h = (use_logical_size && d > 1) ? static_cast<int>(height) : framebuffer.height;
    pixels.resize(static_cast<size_t>(out_w) * out_h * DEFAULT_BYTES_PER_PIXELS);

    // ES2: bind FBO directly and read pixels synchronously
    if (render_to_offscreen) {
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer.id);
    } else {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }
    ES2_read_pixels(out_w, out_h, pixels.data());
    if (render_to_offscreen) { glBindFramebuffer(GL_FRAMEBUFFER, framebuffer.id); }
    return true;
}

bool PGraphicsOpenGL_ES_2_0::read_framebuffer(std::vector<unsigned char>& pixels) {
    return read_framebuffer(pixels, false);
}

void PGraphicsOpenGL_ES_2_0::store_fbo_state() {
    if (render_to_offscreen) {
        glGetIntegerv(GL_CURRENT_PROGRAM, &previous_shader);
        glGetIntegerv(GL_VIEWPORT, previous_viewport);
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previously_bound_FBO);
    } else {
        warning_in_function_once("store_fbo_state() requires render_to_offscreen to be true.");
    }
}

void PGraphicsOpenGL_ES_2_0::bind_fbo() {
    if (render_to_offscreen) {
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer.id);
    } else {
        warning_in_function_once("bind_fbo() requires render_to_offscreen to be true.");
    }
}

void PGraphicsOpenGL_ES_2_0::restore_fbo_state() {
    if (render_to_offscreen) {
        glBindFramebuffer(GL_FRAMEBUFFER, previously_bound_FBO);
        glViewport(previous_viewport[0], previous_viewport[1], previous_viewport[2], previous_viewport[3]);
        glUseProgram(previous_shader);
    } else {
        warning_in_function_once("restore_fbo_state() requires render_to_offscreen to be true.");
    }
}

/* --- LIGHTS --- */

void PGraphicsOpenGL_ES_2_0::noLights() {
    lights_enabled                             = false;
    lightingState.lightCount                   = 0;
    lightingState.currentLightSpecular         = glm::vec3(0.0f);
    lightingState.currentLightFalloffConstant  = 1.0f;
    lightingState.currentLightFalloffLinear    = 0.0f;
    lightingState.currentLightFalloffQuadratic = 0.0f;
    resetShader();
}

void PGraphicsOpenGL_ES_2_0::lights() {
    lights_enabled = true;
    ambient(0.5f, 0.5f, 0.5f);
    specular(0.5f, 0.5f, 0.5f);
    emissive(0.1f, 0.1f, 0.1f);
    shininess(64.0f);
    lightFalloff(1, 0, 0);
    lightSpecular(0, 0, 0);
    ambientLight(128 / 255.0f, 128 / 255.0f, 128 / 255.0f);
    directionalLight(128 / 255.0f, 128 / 255.0f, 128 / 255.0f, 0, 0, 1);
}

void PGraphicsOpenGL_ES_2_0::ambientLight(const float r, const float g, const float b, const float x, const float y, const float z) {
    lights_enabled = true;
    if (lightingState.lightCount >= lightingState.MAX_LIGHTS) { return; }
    lightingState.lightType[lightingState.lightCount] = LightingState::AMBIENT;
    setLightPosition(lightingState.lightCount, x, y, z, false);
    setLightNormal(lightingState.lightCount, 0, 0, 0);
    setLightAmbient(lightingState.lightCount, r, g, b);
    setNoLightDiffuse(lightingState.lightCount);
    setNoLightSpecular(lightingState.lightCount);
    setNoLightSpot(lightingState.lightCount);
    setLightFalloff(lightingState.lightCount, lightingState.currentLightFalloffConstant,
                    lightingState.currentLightFalloffLinear, lightingState.currentLightFalloffQuadratic);
    lightingState.lightCount++;
}

void PGraphicsOpenGL_ES_2_0::directionalLight(const float r, const float g, const float b, const float nx, const float ny, const float nz) {
    lights_enabled = true;
    if (lightingState.lightCount >= lightingState.MAX_LIGHTS) { return; }
    lightingState.lightType[lightingState.lightCount] = LightingState::DIRECTIONAL;
    setLightPosition(lightingState.lightCount, 0, 0, 0, true);
    setLightNormal(lightingState.lightCount, nx, ny, nz);
    setNoLightAmbient(lightingState.lightCount);
    setLightDiffuse(lightingState.lightCount, r, g, b);
    setLightSpecular(lightingState.lightCount, lightingState.currentLightSpecular.r,
                     lightingState.currentLightSpecular.g, lightingState.currentLightSpecular.b);
    setNoLightSpot(lightingState.lightCount);
    setNoLightFalloff(lightingState.lightCount);
    lightingState.lightCount++;
}

void PGraphicsOpenGL_ES_2_0::pointLight(const float r, const float g, const float b, const float x, const float y, const float z) {
    lights_enabled = true;
    if (lightingState.lightCount >= lightingState.MAX_LIGHTS) { return; }
    lightingState.lightType[lightingState.lightCount] = LightingState::POINT;
    setLightPosition(lightingState.lightCount, x, y, z, false);
    setLightNormal(lightingState.lightCount, 0, 0, 0);
    setNoLightAmbient(lightingState.lightCount);
    setLightDiffuse(lightingState.lightCount, r, g, b);
    setLightSpecular(lightingState.lightCount, lightingState.currentLightSpecular.r,
                     lightingState.currentLightSpecular.g, lightingState.currentLightSpecular.b);
    setNoLightSpot(lightingState.lightCount);
    setLightFalloff(lightingState.lightCount, lightingState.currentLightFalloffConstant,
                    lightingState.currentLightFalloffLinear, lightingState.currentLightFalloffQuadratic);
    lightingState.lightCount++;
}

void PGraphicsOpenGL_ES_2_0::spotLight(const float r, const float g, const float b, const float x, const float y, const float z,
                                       const float nx, const float ny, const float nz, const float angle, const float concentration) {
    lights_enabled = true;
    if (lightingState.lightCount >= lightingState.MAX_LIGHTS) { return; }
    lightingState.lightType[lightingState.lightCount] = LightingState::SPOT;
    setLightPosition(lightingState.lightCount, x, y, z, false);
    setLightNormal(lightingState.lightCount, nx, ny, nz);
    setNoLightAmbient(lightingState.lightCount);
    setLightDiffuse(lightingState.lightCount, r, g, b);
    setLightSpecular(lightingState.lightCount, lightingState.currentLightSpecular.r,
                     lightingState.currentLightSpecular.g, lightingState.currentLightSpecular.b);
    setLightSpot(lightingState.lightCount, angle, concentration);
    setLightFalloff(lightingState.lightCount, lightingState.currentLightFalloffConstant,
                    lightingState.currentLightFalloffLinear, lightingState.currentLightFalloffQuadratic);
    lightingState.lightCount++;
}

void PGraphicsOpenGL_ES_2_0::lightFalloff(const float constant, const float linear, const float quadratic) {
    lightingState.currentLightFalloffConstant  = constant;
    lightingState.currentLightFalloffLinear    = linear;
    lightingState.currentLightFalloffQuadratic = quadratic;
}

void PGraphicsOpenGL_ES_2_0::lightSpecular(const float r, const float g, const float b) {
    lightingState.currentLightSpecular = glm::vec3(r, g, b);
}

void PGraphicsOpenGL_ES_2_0::ambient(const float r, const float g, const float b) { lightingState.ambient = glm::vec4(r, g, b, 1.0f); }
void PGraphicsOpenGL_ES_2_0::specular(const float r, const float g, const float b) { lightingState.specular = glm::vec4(r, g, b, 1.0f); }
void PGraphicsOpenGL_ES_2_0::emissive(const float r, const float g, const float b) { lightingState.emissive = glm::vec4(r, g, b, 1.0f); }
void PGraphicsOpenGL_ES_2_0::shininess(const float s) { lightingState.shininess = s; }

void PGraphicsOpenGL_ES_2_0::setLightPosition(const int num, const float x, const float y, const float z, const bool directional) {
    lightingState.lightPositions[num] = glm::vec4(x, y, z, directional ? 0.0f : 1.0f);
}
void PGraphicsOpenGL_ES_2_0::setLightNormal(const int num, const float dx, const float dy, const float dz) {
    glm::vec3 normal(dx, dy, dz);
    if (glm::length(normal) > 0.0f) { normal = glm::normalize(normal); }
    lightingState.lightNormals[num] = normal;
}
void PGraphicsOpenGL_ES_2_0::setLightAmbient(const int num, const float r, const float g, const float b) { lightingState.lightAmbientColors[num] = glm::vec3(r, g, b); }
void PGraphicsOpenGL_ES_2_0::setNoLightAmbient(const int num) { lightingState.lightAmbientColors[num] = glm::vec3(0.0f); }
void PGraphicsOpenGL_ES_2_0::setLightDiffuse(const int num, const float r, const float g, const float b) { lightingState.lightDiffuseColors[num] = glm::vec3(r, g, b); }
void PGraphicsOpenGL_ES_2_0::setNoLightDiffuse(const int num) { lightingState.lightDiffuseColors[num] = glm::vec3(0.0f); }
void PGraphicsOpenGL_ES_2_0::setLightSpecular(const int num, const float r, const float g, const float b) { lightingState.lightSpecularColors[num] = glm::vec3(r, g, b); }
void PGraphicsOpenGL_ES_2_0::setNoLightSpecular(const int num) { lightingState.lightSpecularColors[num] = glm::vec3(0.0f); }
void PGraphicsOpenGL_ES_2_0::setLightFalloff(const int num, const float constant, const float linear, const float quadratic) { lightingState.lightFalloffCoeffs[num] = glm::vec3(constant, linear, quadratic); }
void PGraphicsOpenGL_ES_2_0::setNoLightFalloff(const int num) { lightingState.lightFalloffCoeffs[num] = glm::vec3(1.0f, 0.0f, 0.0f); }
void PGraphicsOpenGL_ES_2_0::setLightSpot(const int num, const float angle, const float concentration) { lightingState.lightSpotParams[num] = glm::vec2(std::max(0.0f, std::cos(angle)), concentration); }
void PGraphicsOpenGL_ES_2_0::setNoLightSpot(const int num) { lightingState.lightSpotParams[num] = glm::vec2(-1.0f, 0.0f); }

void PGraphicsOpenGL_ES_2_0::upload_colorbuffer(uint32_t* pixels) {
    if (pixels == nullptr) {
        error_in_function("pixels pointer is null, cannot upload color buffer.");
        return;
    }

    if (render_to_offscreen) {
        // ES2: no PBO path -- direct glTexSubImage2D upload
        ES2_flip_pixel_buffer(pixels);

        push_texture_id();
        OGL_bind_texture(framebuffer.texture_id);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0,
                        framebuffer.width, framebuffer.height,
                        UMFELD_DEFAULT_EXTERNAL_PIXEL_FORMAT,
                        UMFELD_DEFAULT_TEXTURE_PIXEL_TYPE,
                        pixels);
        pop_texture_id();

        ES2_flip_pixel_buffer(pixels); // flip back
    } else {
        push_texture_id();
        OGL_bind_texture(texture_id);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0,
                        this->framebuffer.width,
                        this->framebuffer.height,
                        UMFELD_DEFAULT_EXTERNAL_PIXEL_FORMAT,
                        UMFELD_DEFAULT_TEXTURE_PIXEL_TYPE,
                        pixels);
        ES2_draw_fullscreen_texture(texture_id);
        pop_texture_id();
    }
}

void PGraphicsOpenGL_ES_2_0::ES2_read_pixels(const int width, const int height, void* dst) {
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(0, 0, width, height,
                 UMFELD_DEFAULT_EXTERNAL_PIXEL_FORMAT,
                 UMFELD_DEFAULT_TEXTURE_PIXEL_TYPE,
                 dst);
}

void PGraphicsOpenGL_ES_2_0::download_colorbuffer(uint32_t* pixels, const bool immediate) {
    if (pixels == nullptr) { error_in_function("pixels pointer is null."); return; }
    // ES2: always synchronous -- no PBO support
    if (render_to_offscreen) {
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer.id);
    } else {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }
    ES2_read_pixels(framebuffer.width, framebuffer.height, pixels);
    if (render_to_offscreen) { glBindFramebuffer(GL_FRAMEBUFFER, framebuffer.id); }
    ES2_flip_pixel_buffer(pixels);
}

void PGraphicsOpenGL_ES_2_0::download_colorbuffer(uint32_t* pixels, const int logical_w, const int logical_h, const bool immediate) {
    if (pixels == nullptr) { error_in_function("pixels pointer is null."); return; }
    // ES2: no GPU-side downscale (no glBlitFramebuffer) -- read at physical size, caller must downscale
    if (logical_w != framebuffer.width || logical_h != framebuffer.height) {
        warning_in_function("ES 2.0 does not support GPU-side downscale in download_colorbuffer; reading at physical size");
    }
    download_colorbuffer(pixels, immediate);
}

void PGraphicsOpenGL_ES_2_0::ES2_read_pixels_from_texture(const GLuint texture_id, const int width, const int height, void* dst) {
    if (texture_read_fbo == 0) { glGenFramebuffers(1, &texture_read_fbo); }
    glBindFramebuffer(GL_FRAMEBUFFER, texture_read_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture_id, 0);
    ES2_read_pixels(width, height, dst);
    glBindFramebuffer(GL_FRAMEBUFFER, render_to_offscreen ? static_cast<GLuint>(framebuffer.id) : 0);
}

void PGraphicsOpenGL_ES_2_0::ES2_flip_pixel_buffer_size(uint32_t* pixels, const int w, const int h) {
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

void PGraphicsOpenGL_ES_2_0::ES2_flip_pixel_buffer(uint32_t* pixels) {
    const int d = displayDensity();
    ES2_flip_pixel_buffer_size(pixels,
                               static_cast<int>(width) * d,
                               static_cast<int>(height) * d);
}

void PGraphicsOpenGL_ES_2_0::ES2_init_fullscreen_quad() {
    // ES2: create a VBO for a fullscreen quad (two triangles)
    // ES2: no gl_VertexID in ES 2.0, so we must supply vertex data
    // positions in NDC, tex coords with Y-flip for framebuffer rendering
    const float quad_data[] = {
        // pos.x, pos.y, uv.x, uv.y
        -1.0f, -1.0f,  0.0f, 0.0f,
         1.0f, -1.0f,  1.0f, 0.0f,
        -1.0f,  1.0f,  0.0f, 1.0f,
         1.0f, -1.0f,  1.0f, 0.0f,
         1.0f,  1.0f,  1.0f, 1.0f,
        -1.0f,  1.0f,  0.0f, 1.0f,
    };
    glGenBuffers(1, &fullscreen_vbo);
    glBindBuffer(GL_ARRAY_BUFFER, fullscreen_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad_data), quad_data, GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void PGraphicsOpenGL_ES_2_0::ES2_draw_fullscreen_texture(const GLuint texture_id) const {
    if (shader_fullscreen_texture == nullptr || fullscreen_vbo == 0) {
        return;
    }
    shader_fullscreen_texture->use();

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture_id);
    const GLint loc = glGetUniformLocation(shader_fullscreen_texture->get_program_id(), "u_texture_unit");
    if (loc >= 0) {
        glUniform1i(loc, 0);
    }

    // ES2: bind fullscreen quad VBO and set attributes manually
    glBindBuffer(GL_ARRAY_BUFFER, fullscreen_vbo);

    // ES2: get attribute locations from the fullscreen shader
    const GLuint prog    = shader_fullscreen_texture->get_program_id();
    const GLint  posLoc  = glGetAttribLocation(prog, "a_position");
    const GLint  uvLoc   = glGetAttribLocation(prog, "a_tex_coord");

    if (posLoc >= 0) {
        glEnableVertexAttribArray(posLoc);
        glVertexAttribPointer(posLoc, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(0));
    }
    if (uvLoc >= 0) {
        glEnableVertexAttribArray(uvLoc);
        glVertexAttribPointer(uvLoc, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(2 * sizeof(float)));
    }

    glDrawArrays(GL_TRIANGLES, 0, 6);

    if (posLoc >= 0) { glDisableVertexAttribArray(posLoc); }
    if (uvLoc >= 0) { glDisableVertexAttribArray(uvLoc); }
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

#endif // OPENGL_ES_2_0
