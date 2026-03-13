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

#ifndef DISABLE_OPENGL

#include "UmfeldSDLOpenGL.h"
#include "UShape.h"
#include "UShapeRenderer.h"
#include "PShader.h"
#include "PGraphics.h"
#include "UmfeldFunctionsGraphics.h"

// ES2: This is the OpenGL ES 2.0 shape renderer.
// ES2: Key differences from UShapeRendererOpenGL_3:
// ES2: - No VAOs: vertex attribute state is manually set before every draw call
// ES2: - No UBOs: model matrices are uploaded as individual uniforms (u_model_matrix)
// ES2: - No glVertexAttribIPointer: transform_id and userdata attributes are skipped
// ES2: - No batched multi-transform rendering: each shape is drawn individually
// ES2: - Attribute locations are bound explicitly via glBindAttribLocation

namespace umfeld {

    class UShapeRendererOpenGL_ES_2_0 final : public UShapeRenderer {
    public:
        // ES2: no per-vertex transform_id, always use fallback model matrix
        static constexpr uint16_t FALLBACK_MODEL_MATRIX_ID = 0;

        enum ShapeCenterComputeStrategy {
            ZERO_CENTER,
            AXIS_ALIGNED_BOUNDING_BOX,
            CENTER_OF_MASS,
        };

        ~UShapeRendererOpenGL_ES_2_0() override {}
        void init(PGraphics* g, const std::vector<PShader*>& shader_programs) override;
        void submit_shape(UShape& s) override;
        void flush(const glm::mat4& view_matrix, const glm::mat4& projection_matrix) override;
        void set_shader_program(PShader* shader, ShaderProgramType shader_role) override;

    private:
        static constexpr int      DEFAULT_NUM_TEXTURES = 16;
        static constexpr uint32_t NO_SHADER_PROGRAM    = -1;

        struct TextureBatch {
            std::vector<UShape*> shapes;
            uint32_t             max_vertices{0};
            uint16_t             texture_id{TEXTURE_NONE};
        };

        struct FrameState {
            GLuint        cached_texture_id{UINT32_MAX};
            ShaderProgram cached_shader_program{.id = NO_SHADER_PROGRAM};
            bool          cached_transparent_shape_enabled{false};
            bool          cached_require_buffer_resize{false};
            uint32_t      cached_max_vertices_per_draw{0};
            uint32_t      draw_calls_per_frame{0};
            LightingState last_lighting_state{};
            bool          last_lighting_state_valid{false};

            void reset() {
                cached_texture_id                = UINT32_MAX;
                cached_shader_program            = {.id = NO_SHADER_PROGRAM};
                cached_transparent_shape_enabled = false;
                cached_require_buffer_resize     = false;
                cached_max_vertices_per_draw     = 0;
                draw_calls_per_frame             = 0;
                last_lighting_state_valid        = false;
            }
        };

        GLuint                     vbo = 0;
        // ES2: no VAO (default_vao) -- attribute state is set manually before each draw
        // ES2: no UBO (ubo) -- model matrices uploaded via glUniformMatrix4fv
        ShaderProgram              shader_color{};
        ShaderProgram              shader_texture{};
        ShaderProgram              shader_color_lights{};
        ShaderProgram              shader_texture_lights{};
        ShaderProgram              shader_point{};
        ShaderProgram              shader_line{};
        std::vector<UShape>        shapes;
        ShapeCenterComputeStrategy shape_center_compute_strategy = ZERO_CENTER;
        FrameState                 frame_state_cache{};

        std::vector<Vertex>    current_vertex_buffer;
        std::vector<UShape*>   opaque_custom_shapes;
        std::vector<UShape*>   transparent_shapes;
        std::unordered_map<GLuint, TextureBatch> flat_shape_batches;
        std::unordered_map<GLuint, TextureBatch> light_shape_batches;
        int                        frame_total_shapes_count{0};
        int                        frame_flat_shapes_count{0};
        int                        frame_light_shapes_count{0};
        int                        frame_transparent_shapes_count{0};
        int                        frame_opaque_shapes_count{0};
        int                        frame_textured_shapes_count{0};
        int                        frame_point_shapes_count{0};
        int                        frame_line_shapes_count{0};

        void                 init_shaders(const std::vector<PShader*>& shader_programms);
        void                 init_buffers();
        void                 computeShapeCenter(UShape& s) const;
        static void          enable_depth_testing();
        void                 OGL_enable_blending() const;
        static void          OGL_disable_blending();
        static void          enable_depth_buffer_writing();
        static void          disable_depth_buffer_writing();
        static void          disable_depth_testing();
        void                 prepare_next_flush_frame();
        // ES2: manual vertex attribute binding before each draw call
        void                 bind_vertex_attributes() const;
        void                 enable_flat_shaders_and_bind_texture(GLuint& current_shader_program_id, unsigned texture_id) const;
        void                 enable_light_shaders_and_bind_texture(GLuint& current_shader_program_id, unsigned texture_id) const;
        static bool          uniform_exists(const GLuint loc) { return loc != ShaderUniforms::NOT_FOUND; }
        void                 set_per_frame_default_shader_uniforms(const glm::mat4& view_projection_matrix, const glm::mat4& view_matrix) const;
        static void          set_light_uniforms(const ShaderUniforms& uniforms, const LightingState& lighting);
        void                 update_line_shader_uniforms(const glm::mat4& view_matrix, const glm::mat4& projection_matrix) const;
        const ShaderProgram& get_shader_program_cached() const;
        bool                 use_shader_program_cached(const ShaderProgram& required_shader_program);
        static bool          set_uniform_model_matrix(const UShape& shape, const ShaderProgram& shader_program);
        void                 OGL_set_point_size_and_line_width(const UShape& shape) const;
        static bool          uniform_available(const GLuint loc) { return loc != ShaderUniforms::UNINITIALIZED && loc != ShaderUniforms::NOT_FOUND; }
        void                 flush_shapes_z_order(const std::vector<UShape>& point_shapes, const std::vector<UShape>& line_shapes, std::vector<UShape>& triangulated_shapes, const glm::mat4& view_matrix, const glm::mat4& projection_matrix);
        void                 flush_shapes_submission_order(const std::vector<UShape>& shapes, const glm::mat4& view_matrix, const glm::mat4& projection_matrix);
        void                 flush_immediately(const std::vector<UShape>& shapes, const glm::mat4& view_matrix, const glm::mat4& projection_matrix);
        void                 process_shapes_z_order(std::vector<UShape>& processed_point_shapes, std::vector<UShape>& processed_line_shapes, std::vector<UShape>& processed_triangle_shapes);
        void                 process_shapes_submission_order(std::vector<UShape>& processed_shapes);
        static void          convert_point_shape_to_triangles(std::vector<UShape>& processed_triangle_shapes, UShape& point_shape);
        static void          convert_point_shape_for_shader(std::vector<UShape>& processed_point_shapes, UShape& point_shape);
        void                 process_point_shape_z_order(std::vector<UShape>& processed_triangle_shapes, std::vector<UShape>& processed_point_shapes, UShape& point_shape) const;
        void                 process_point_shape_submission_order(std::vector<UShape>& processed_shape_batch, UShape& point_shape) const;
        void                 convert_stroke_shape_to_triangles_2D(std::vector<UShape>& processed_triangle_shapes, UShape& stroke_shape) const;
        static void          convert_stroke_shape_to_triangles_3D_tube(std::vector<UShape>& processed_triangle_shapes, UShape& stroke_shape);
        static void          convert_stroke_shape_for_native(UShape& stroke_shape);
        static void          process_stroke_shape_for_line_shader(UShape& stroke_shape, std::vector<Vertex>& line_vertices);
        static void          convert_stroke_shape_for_line_shader(std::vector<UShape>& processed_line_shapes, UShape& stroke_shape);
        static void          convert_stroke_shape_for_barycentric_shader(std::vector<UShape>& processed_line_shapes, UShape& stroke_shape);
        void                 emit_stroke_shapes(UShape& stroke_shape, StrokeRenderMode stroke_render_mode) const;
        void                 process_stroke_shapes_z_order(std::vector<UShape>& processed_triangle_shapes, std::vector<UShape>& processed_stroke_shapes, UShape& stroke_shape) const;
        static void          process_stroke_shape_for_native(std::vector<UShape>& processed_shape_batch, UShape& stroke_shape);
        void                 process_stroke_shapes_submission_order(std::vector<UShape>& processed_stroke_shapes, UShape& stroke_shape) const;
        static size_t        estimate_triangle_count(const UShape& s);
        void                 draw_vertex_buffer(const UShape& shape);
        // ES2: render_batch draws shapes one-by-one (no UBO batching)
        void                 render_batch(const TextureBatch& batch);
        void                 render_line_shader_batch(const std::vector<UShape>& line_shape_batch);
        void                 ES2_draw_vertex_buffer(uint32_t opengl_shape_mode, uint32_t vertex_count, const Vertex* vertex_data);
        void                 render_shape(const UShape& shape);
        void                 render_shape_line_shader(const glm::mat4& view_matrix, const glm::mat4& projection_matrix, const UShape& shape);
        static size_t        calculate_line_shader_vertex_count(const UShape& stroke_shape);
        static bool          is_line_type(const UShape& s);
        static bool          is_point_type(const UShape& s);
        static bool          is_triangle_type(const UShape& s);
    };
} // namespace umfeld

#endif // DISABLE_OPENGL
