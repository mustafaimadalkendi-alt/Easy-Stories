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

#include "PGraphicsOpenGL.h"
#include "UmfeldSDLOpenGL.h"

// ES2: PGraphicsOpenGL_ES_2_0 -- adapted from PGraphicsOpenGL_3 for OpenGL ES 2.0
// ES2: Key differences:
// ES2: - No MSAA (GL_TEXTURE_2D_MULTISAMPLE not available)
// ES2: - No PBOs (GL_PIXEL_PACK_BUFFER/GL_PIXEL_UNPACK_BUFFER not available in core ES 2.0)
// ES2: - No glBlitFramebuffer / GL_READ_FRAMEBUFFER / GL_DRAW_FRAMEBUFFER
// ES2: - No GL_SRGB8_ALPHA8 (sRGB requires GL_EXT_sRGB extension)
// ES2: - No glMapBufferRange (use glBufferSubData for uploads, glReadPixels for downloads)
// ES2: - Render framebuffer to screen via fullscreen textured quad (no blit)
// ES2: - No GL_DEPTH24_STENCIL8 in core (use GL_DEPTH_COMPONENT16 + separate stencil or OES extension)

namespace umfeld {
    class VertexBuffer;
    class PGraphicsOpenGL_ES_2_0 final : public PGraphicsOpenGL {
    public:
        explicit PGraphicsOpenGL_ES_2_0(bool render_to_offscreen);
        ~PGraphicsOpenGL_ES_2_0() override;

        /* --- OpenGL ES 2.0 specific implementation of shared methods --- */

        void render_framebuffer_to_screen(bool use_blit = false) override;
        bool read_framebuffer(std::vector<unsigned char>& pixels) override;
        bool read_framebuffer(std::vector<unsigned char>& pixels, bool use_logical_size) override;
        void store_fbo_state() override;
        void restore_fbo_state() override;
        void bind_fbo() override;
        void finish_fbo() override {}

        void upload_texture(PImage* img, const uint32_t* pixel_data, int width, int height, int offset_x, int offset_y) override;
        void download_texture(PImage* img) override;
        void upload_colorbuffer(uint32_t* pixels) override;
        void download_colorbuffer(uint32_t* pixels, bool immediate = false) override;
        void download_colorbuffer(uint32_t* pixels, int logical_w, int logical_h, bool immediate = false) override;

        void beginDraw() override;
        void endDraw() override;
        void texture(PImage* img) override;

        void init(uint32_t* pixels, int width, int height) override;
        void resize(int new_width, int new_height, PGraphics* graphics = nullptr) override;

        std::string name() override { return "PGraphicsOpenGL_ES_2_0"; }

        void hint(uint16_t property) override;

        /* --- standard drawing functions --- */

        void        shader(PShader* shader) override;
        PShader*    loadShader(const std::string& vertex_code, const std::string& fragment_code, const std::string& geometry_code = "") override;
        void        resetShader() override;
        void        lights() override;
        void        noLights() override;
        void        ambientLight(float r, float g, float b, float x = 0, float y = 0, float z = 0) override;
        void        directionalLight(float r, float g, float b, float nx, float ny, float nz) override;
        void        pointLight(float r, float g, float b, float x, float y, float z) override;
        void        spotLight(float r, float g, float b, float x, float y, float z, float nx, float ny, float nz, float angle, float concentration) override;
        void        lightFalloff(float constant, float linear, float quadratic) override;
        void        lightSpecular(float r, float g, float b) override;
        void        ambient(float r, float g, float b) override;
        void        specular(float r, float g, float b) override;
        void        emissive(float r, float g, float b) override;
        void        shininess(float s) override;
        static void ES2_add_line_quad(const Vertex& p0, const Vertex& p1, float thickness, std::vector<Vertex>& out);
        static void ES2_add_line_quad_and_bevel(const Vertex& p0, const Vertex& p1, const Vertex& p2, float thickness, std::vector<Vertex>& out);

    private:
        PShader* shader_fullscreen_texture{nullptr};
        int32_t  previously_bound_FBO{0};
        int32_t  previous_viewport[4]{};
        int32_t  previous_shader{0};

        // ES2: persistent FBO for reading pixels from a texture
        uint32_t texture_read_fbo{0};

        // ES2: fullscreen quad VBO for render_framebuffer_to_screen and OGL3_draw_fullscreen_texture
        uint32_t fullscreen_vbo{0};

        /* --- lights --- */

        void setLightPosition(int num, float x, float y, float z, bool directional);
        void setLightNormal(int num, float dx, float dy, float dz);
        void setLightAmbient(int num, float r, float g, float b);
        void setNoLightAmbient(int num);
        void setLightDiffuse(int num, float r, float g, float b);
        void setNoLightDiffuse(int num);
        void setLightSpecular(int num, float r, float g, float b);
        void setNoLightSpecular(int num);
        void setLightFalloff(int num, float constant, float linear, float quadratic);
        void setNoLightFalloff(int num);
        void setLightSpot(int num, float angle, float concentration);
        void setNoLightSpot(int num);

        /* --- OpenGL ES 2.0 specific methods --- */

        void        ES2_flip_pixel_buffer(uint32_t* pixels);
        static void ES2_flip_pixel_buffer_size(uint32_t* pixels, int w, int h);
        void        ES2_draw_fullscreen_texture(uint32_t texture_id) const;
        static void ES2_read_pixels(int width, int height, void* dst);
        void        ES2_read_pixels_from_texture(uint32_t texture_id, int width, int height, void* dst);
        void        ES2_init_fullscreen_quad();
    };
} // namespace umfeld
