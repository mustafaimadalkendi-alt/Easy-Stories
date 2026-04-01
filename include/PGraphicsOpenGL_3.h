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

namespace umfeld {
    class VertexBuffer;
    class PGraphicsOpenGL_3 final : public PGraphicsOpenGL {
    public:
        explicit PGraphicsOpenGL_3(bool render_to_offscreen);
        ~PGraphicsOpenGL_3() override;

        /* --- OpenGL 3.3 specific implementation of shared methods --- */

        void render_framebuffer_to_screen(bool use_blit = false) override;
        bool read_framebuffer(std::vector<unsigned char>& pixels) override;
        bool read_framebuffer(std::vector<unsigned char>& pixels, bool use_logical_size) override;
        bool read_framebuffer_pbo(std::vector<unsigned char>& pixels, bool use_logical_size);
        void store_fbo_state() override;
        void restore_fbo_state() override;
        void bind_fbo() override;
        void finish_fbo() override {}

        void upload_texture(PImage* img, const uint32_t* pixel_data, int width, int height, int offset_x, int offset_y) override;
        void download_texture(PImage* img) override;
        void upload_colorbuffer(uint32_t* pixels) override;
        // download into physical-size buffer (default, no scaling)
        void download_colorbuffer(uint32_t* pixels, bool immediate = false) override;
        // download with GPU-side downscale into logical-size buffer
        void download_colorbuffer(uint32_t* pixels, int logical_w, int logical_h, bool immediate = false) override;

        void beginDraw() override;
        void endDraw() override;
        void texture(PImage* img) override;

        void init(uint32_t* pixels, int width, int height) override;
        void resize(int new_width, int new_height, PGraphics* graphics = nullptr) override;

        std::string name() override {
#if defined(OPENGL_ES_3_0)
            return "PGraphicsOpenGL_ES_3_0";
#elif defined(OPENGL_3_3_CORE)
            return "PGraphicsOpenGL_3";
#else
            return "Unknown";
#endif
        }

        void hint(uint16_t property) override;
        void pass(PShader* shader) override;

        /* --- standard drawing functions --- */

        // void     mesh(VertexBuffer* mesh_shape) override;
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
        static void OGL3_add_line_quad(const Vertex& p0, const Vertex& p1, float thickness, std::vector<Vertex>& out);
        static void OGL3_add_line_quad_and_bevel(const Vertex& p0, const Vertex& p1, const Vertex& p2, float thickness, std::vector<Vertex>& out);

    private:
        struct RenderBatch {
            int      start_index;
            int      num_vertices;
            uint32_t texture_id;

            RenderBatch(const int start, const int count, const uint32_t texID)
                : start_index(start), num_vertices(count), texture_id(texID) {}
        };

        static constexpr bool    CREATE_SRGB_FBO                        = false; // TODO sRGB is WIP
        static uint32_t          pixel_format_to_gl_internal(PixelFormat fmt);
        static constexpr bool    RENDER_POINT_AS_CIRCLE                 = true;
        static constexpr bool    RENDER_PRIMITVES_AS_SHAPES             = true;
        static constexpr uint8_t NUM_FILL_VERTEX_ATTRIBUTES_XYZ_RGBA_UV = 9;
        static constexpr uint8_t NUM_STROKE_VERTEX_ATTRIBUTES_XYZ_RGBA  = 7;
        PShader*                 shader_fullscreen_texture{nullptr};
        GLuint                   fbo_depth_buffer{0};      // non-MSAA renderbuffer (owned, deleted in destructor)
        GLuint                   fbo_msaa_depth_buffer{0}; // MSAA renderbuffer (owned, deleted in destructor)
        int32_t                  previously_bound_read_FBO = 0;
        int32_t                  previously_bound_draw_FBO = 0;
        int32_t                  previous_viewport[4]{};
        int32_t                  previous_shader{0};

        // persistent resolve FBO for MSAA readback (cached to avoid per-call alloc)
        uint32_t resolve_fbo{0};
        uint32_t resolve_tex{0};
        int      resolve_w{0};
        int      resolve_h{0};

        // persistent FBO for OGL3_read_pixels_from_texture — re-attached per call, never reallocated
        uint32_t texture_read_fbo{0};

        // logical-size FBO for GPU-side downscale readback (used when displayDensity > 1)
        uint32_t logical_fbo{0};
        uint32_t logical_tex{0};
        int      logical_fbo_w{0};
        int      logical_fbo_h{0};

        // double-buffered pack PBOs for async download_colorbuffer (loadPixels path)
        static constexpr int PBO_COUNT = 2;
        uint32_t             pack_pbo[PBO_COUNT]{0, 0};
        int                  pack_pbo_index{0};
        int                  pack_pbo_w{0};
        int                  pack_pbo_h{0};
        bool                 pack_pbo_pending{false};

        // separate double-buffered PBOs for async saveFrame path (independent of loadPixels)
        uint32_t save_pbo[PBO_COUNT]{0, 0};
        int      save_pbo_index{0};
        int      save_pbo_w{0};
        int      save_pbo_h{0};
        bool     save_pbo_pending{false};

        // unpack PBO for async upload_colorbuffer (non-MSAA path)
        uint32_t unpack_pbo{0};
        int      unpack_pbo_w{0};
        int      unpack_pbo_h{0};

        // double-buffered pack PBOs for async download_texture (PImage::loadPixels path)
        uint32_t tex_pack_pbo[PBO_COUNT]{0, 0};
        int      tex_pack_pbo_index{0};
        int      tex_pack_pbo_w{0};
        int      tex_pack_pbo_h{0};
        bool     tex_pack_pbo_pending{false};

        // cached intermediate texture for MSAA upload_colorbuffer path
        uint32_t msaa_upload_tex{0};
        int      msaa_upload_w{0};
        int      msaa_upload_h{0};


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

        /* --- OpenGL 3.3 specific methods --- */

        // void        OGL3_update_shader_matrices(PShader* shader) const;
        // static void OGL3_reset_shader_matrices(PShader* shader);
        void        OGL3_flip_pixel_buffer(uint32_t* pixels);
        static void OGL3_flip_pixel_buffer_size(uint32_t* pixels, int w, int h);
        void        OGL3_draw_fullscreen_texture(uint32_t texture_id) const;

        // unified pixel readback helpers — all paths funnel through these
        static void OGL3_read_pixels(int width, int height, void* dst);
        void        OGL3_resolve_msaa_and_read(int width, int height, void* dst);
        void        OGL3_read_pixels_from_texture(uint32_t texture_id, int width, int height, void* dst);

        // PBO lifecycle helpers
        void OGL3_ensure_pack_pbos(int width, int height);
        void OGL3_ensure_save_pbos(int width, int height);
        void OGL3_ensure_unpack_pbo(int width, int height);
        void OGL3_ensure_tex_pack_pbos(int width, int height);
        void OGL3_pbo_download_texture(GLuint texture_id, int w, int h, void* dst, bool immediate);
        void OGL3_ensure_resolve_fbo(int width, int height);
        void OGL3_ensure_logical_fbo(int logical_w, int logical_h);
        void OGL3_destroy_pbos();

        // shared readback helpers used by both download_colorbuffer and read_framebuffer
        // binds the correct source FBO (resolving MSAA and/or blitting to logical size),
        // returns the dimensions of the bound read-ready FBO
        void OGL3_prepare_read_fbo(int out_w, int out_h);
        // PBO async/sync readback — assumes the correct FBO is already bound
        void OGL3_pbo_readback(uint32_t* dst, int w, int h, bool immediate);
    };
} // namespace umfeld
