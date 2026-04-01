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

// ES2: This file is the OpenGL ES 2.0 adaptation of UShapeRendererOpenGL_3.cpp.
// ES2: Key differences from the ES 3.0 / GL 3.3 version:
// ES2: - No VAOs: vertex attribute state is bound manually before every draw call via bind_vertex_attributes()
// ES2: - No UBOs: model matrices are uploaded individually via glUniformMatrix4fv(u_model_matrix)
// ES2: - No glVertexAttribIPointer: transform_id and userdata integer attributes are skipped
// ES2: - No batched multi-transform rendering via UBO: shapes are drawn one-by-one in render_batch()
// ES2: - No geometry shader stroke render mode
// ES2: - No convert_shapes_to_triangles_and_set_transform_id (no per-vertex transform_id)

#ifndef DISABLE_OPENGL

#include <cfloat>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <vector>
#include <algorithm>
#include <iostream>
#include <map>

#include "UmfeldConstants.h"
#include "UmfeldFunctionsAdditional.h"
#include "PGraphicsOpenGL.h"
#include "PGraphicsOpenGL_ES_2_0.h"
#include "UShapeRendererOpenGL_ES_2_0.h"
#include "Geometry.h"
#include "VertexBuffer.h"

namespace umfeld {
    UShapeRendererOpenGL_ES_2_0::~UShapeRendererOpenGL_ES_2_0() {
        // Delete owned batch shaders
        for (PShader* shader: default_shader_programs) {
            delete shader;
        }
        default_shader_programs.clear();
        // Delete VBO (ES2 has no VAO or UBO)
        if (vbo) {
            glDeleteBuffers(1, &vbo);
            vbo = 0;
        }
    }

    void UShapeRendererOpenGL_ES_2_0::init(PGraphics* g, const std::vector<PShader*>& shader_programs) {
        graphics                = g;
        default_shader_programs = shader_programs;
        init_shaders(default_shader_programs);
        init_buffers();
    }

    void UShapeRendererOpenGL_ES_2_0::set_shader_program(PShader* shader, const ShaderProgramType shader_role) {
        if (shader_role >= 0 && shader_role < NUM_SHADER_PROGRAMS) {
            if (shader != nullptr) {
                default_shader_programs[shader_role] = shader;
                init_shaders(default_shader_programs);
            } else {
                warning_in_function_once("cannot set shader program, shader is nullptr");
            }
        } else {
            error_in_function("invalid shader role");
        }
    }

    bool UShapeRendererOpenGL_ES_2_0::is_line_type(const UShape& s) { return s.mode == LINES || s.mode == LINE_STRIP || s.mode == LINE_LOOP; }

    bool UShapeRendererOpenGL_ES_2_0::is_point_type(const UShape& s) { return s.mode == POINTS; }

    bool UShapeRendererOpenGL_ES_2_0::is_triangle_type(const UShape& s) { return s.mode == TRIANGLES || s.mode == TRIANGLE_FAN || s.mode == TRIANGLE_STRIP; }

    void UShapeRendererOpenGL_ES_2_0::submit_shape(UShape& shape) {
        if (shape.transparent) {
            computeShapeCenter(shape);
            frame_transparent_shapes_count++;
        } else {
            frame_opaque_shapes_count++;
        }
        if (shape.light_enabled) {
            frame_light_shapes_count++;
        } else {
            frame_flat_shapes_count++;
        }
        if (shape.texture_id != TEXTURE_NONE) {
            frame_textured_shapes_count++;
        }
        if (is_point_type(shape)) {
            frame_point_shapes_count++;
        }
        if (is_line_type(shape)) {
            frame_line_shapes_count++;
        }
        frame_total_shapes_count++;
        shapes.push_back(std::move(shape));
    }

    void UShapeRendererOpenGL_ES_2_0::flush(const glm::mat4& view_matrix, const glm::mat4& projection_matrix) {
        if (shapes.empty() || graphics == nullptr) {
            prepare_next_flush_frame();
            return;
        }

        frame_state_cache.reset();

        if (graphics->get_render_mode() == RENDER_MODE_SORTED_BY_Z_ORDER) {
            std::vector<UShape> processed_point_shapes;
            std::vector<UShape> processed_line_shapes;
            std::vector<UShape> processed_triangle_shapes;
            processed_point_shapes.reserve(shapes.size());
            processed_line_shapes.reserve(shapes.size());
            processed_triangle_shapes.reserve(shapes.size());
            process_shapes_z_order(processed_point_shapes, processed_line_shapes, processed_triangle_shapes);
            flush_shapes_z_order(processed_point_shapes, processed_line_shapes, processed_triangle_shapes, view_matrix, projection_matrix);
        } else if (graphics->get_render_mode() == RENDER_MODE_SORTED_BY_SUBMISSION_ORDER || graphics->get_render_mode() == RENDER_MODE_IMMEDIATELY) {
            std::vector<UShape> processed_shapes;
            processed_shapes.reserve(shapes.size());
            process_shapes_submission_order(processed_shapes);
            flush_shapes_submission_order(processed_shapes, view_matrix, projection_matrix);
        }
        prepare_next_flush_frame();
    }

    void UShapeRendererOpenGL_ES_2_0::prepare_next_flush_frame() {
        const size_t current_size = shapes.size();
        shapes.clear();
        shapes.reserve(current_size);
        frame_total_shapes_count       = 0;
        frame_flat_shapes_count        = 0;
        frame_light_shapes_count       = 0;
        frame_transparent_shapes_count = 0;
        frame_opaque_shapes_count      = 0;
        frame_textured_shapes_count    = 0;
        frame_point_shapes_count       = 0;
        frame_line_shapes_count        = 0;
    }

    static bool has_transparent_vertices(const std::vector<Vertex>& vertices) {
        for (auto& v: vertices) {
            if (v.color.a < 1.0f) {
                return true;
            }
        }
        return false;
    }

    void UShapeRendererOpenGL_ES_2_0::init_shaders(const std::vector<PShader*>& shader_programms) {
        for (int i = 0; i < NUM_SHADER_PROGRAMS; ++i) {
            if (shader_programms[i] == nullptr) {
                error("shader_programms[" + std::to_string(i) + "] is 'nullptr' shaders are not configured ... abort");
                return;
            }
        }

        /* cache program IDs */
        shader_color.id          = shader_programms[SHADER_PROGRAM_COLOR]->get_program_id();
        shader_texture.id        = shader_programms[SHADER_PROGRAM_TEXTURE]->get_program_id();
        shader_color_lights.id   = shader_programms[SHADER_PROGRAM_COLOR_LIGHTS]->get_program_id();
        shader_texture_lights.id = shader_programms[SHADER_PROGRAM_TEXTURE_LIGHTS]->get_program_id();
        shader_point.id          = shader_programms[SHADER_PROGRAM_POINT]->get_program_id();
        shader_line.id           = shader_programms[SHADER_PROGRAM_LINE]->get_program_id();

        /* cache uniform locations */
        // ES2: no setup_uniform_blocks() -- UBOs are not available in ES 2.0

        shader_line.uniforms.u_model_matrix.id      = PGraphicsOpenGL::OGL_get_uniform_location(shader_line.id, "u_model_matrix");
        shader_line.uniforms.u_projection_matrix.id = PGraphicsOpenGL::OGL_get_uniform_location(shader_line.id, "u_projection_matrix");
        shader_line.uniforms.u_view_matrix.id       = PGraphicsOpenGL::OGL_get_uniform_location(shader_line.id, "u_view_matrix");
        shader_line.uniforms.u_viewport.id          = PGraphicsOpenGL::OGL_get_uniform_location(shader_line.id, "u_viewport");
        shader_line.uniforms.u_perspective.id       = PGraphicsOpenGL::OGL_get_uniform_location(shader_line.id, "u_perspective");
        shader_line.uniforms.u_scale.id             = PGraphicsOpenGL::OGL_get_uniform_location(shader_line.id, "u_scale");
        // ES2: no setup_uniform_blocks("line", shader_line.id);
        if (!PGraphicsOpenGL::OGL_evaluate_shader_uniforms("line", shader_line.uniforms)) {
            warning("shader_line: some uniforms not found");
        }

        shader_color.uniforms.u_model_matrix.id           = PGraphicsOpenGL::OGL_get_uniform_location(shader_color.id, "u_model_matrix");
        shader_color.uniforms.u_view_projection_matrix.id = PGraphicsOpenGL::OGL_get_uniform_location(shader_color.id, "u_view_projection_matrix");
        // ES2: no setup_uniform_blocks("color", shader_color.id);
        if (!PGraphicsOpenGL::OGL_evaluate_shader_uniforms("color", shader_color.uniforms)) {
            warning("shader_color: some uniforms not found");
        }

        shader_texture.uniforms.u_model_matrix.id           = PGraphicsOpenGL::OGL_get_uniform_location(shader_texture.id, "u_model_matrix");
        shader_texture.uniforms.u_view_projection_matrix.id = PGraphicsOpenGL::OGL_get_uniform_location(shader_texture.id, "u_view_projection_matrix");
        shader_texture.uniforms.u_texture_unit.id           = PGraphicsOpenGL::OGL_get_uniform_location(shader_texture.id, "u_texture_unit");
        // ES2: no setup_uniform_blocks("texture", shader_texture.id);
        if (!PGraphicsOpenGL::OGL_evaluate_shader_uniforms("texture", shader_texture.uniforms)) {
            warning("shader_texture: some uniforms not found");
        }

        shader_color_lights.uniforms.u_model_matrix.id           = PGraphicsOpenGL::OGL_get_uniform_location(shader_color_lights.id, "u_model_matrix");
        shader_color_lights.uniforms.u_view_projection_matrix.id = PGraphicsOpenGL::OGL_get_uniform_location(shader_color_lights.id, "u_view_projection_matrix");
        shader_color_lights.uniforms.u_view_matrix.id            = PGraphicsOpenGL::OGL_get_uniform_location(shader_color_lights.id, "u_view_matrix");
        shader_color_lights.uniforms.ambient.id                  = PGraphicsOpenGL::OGL_get_uniform_location(shader_color_lights.id, "ambient");
        shader_color_lights.uniforms.specular.id                 = PGraphicsOpenGL::OGL_get_uniform_location(shader_color_lights.id, "specular");
        shader_color_lights.uniforms.emissive.id                 = PGraphicsOpenGL::OGL_get_uniform_location(shader_color_lights.id, "emissive");
        shader_color_lights.uniforms.shininess.id                = PGraphicsOpenGL::OGL_get_uniform_location(shader_color_lights.id, "shininess");
        shader_color_lights.uniforms.lightCount.id               = PGraphicsOpenGL::OGL_get_uniform_location(shader_color_lights.id, "lightCount");
        shader_color_lights.uniforms.lightPosition.id            = PGraphicsOpenGL::OGL_get_uniform_location(shader_color_lights.id, "lightPosition");
        shader_color_lights.uniforms.lightNormal.id              = PGraphicsOpenGL::OGL_get_uniform_location(shader_color_lights.id, "lightNormal");
        shader_color_lights.uniforms.lightAmbient.id             = PGraphicsOpenGL::OGL_get_uniform_location(shader_color_lights.id, "lightAmbient");
        shader_color_lights.uniforms.lightDiffuse.id             = PGraphicsOpenGL::OGL_get_uniform_location(shader_color_lights.id, "lightDiffuse");
        shader_color_lights.uniforms.lightSpecular.id            = PGraphicsOpenGL::OGL_get_uniform_location(shader_color_lights.id, "lightSpecular");
        shader_color_lights.uniforms.lightFalloff.id             = PGraphicsOpenGL::OGL_get_uniform_location(shader_color_lights.id, "lightFalloff");
        shader_color_lights.uniforms.lightSpot.id                = PGraphicsOpenGL::OGL_get_uniform_location(shader_color_lights.id, "lightSpot");
        // ES2: no setup_uniform_blocks("color_lights", shader_color_lights.id);
        if (!PGraphicsOpenGL::OGL_evaluate_shader_uniforms("color_lights", shader_color_lights.uniforms)) {
            warning("shader_color_lights: some uniforms not found");
        }

        shader_texture_lights.uniforms.u_model_matrix.id           = PGraphicsOpenGL::OGL_get_uniform_location(shader_texture_lights.id, "u_model_matrix");
        shader_texture_lights.uniforms.u_texture_unit.id           = PGraphicsOpenGL::OGL_get_uniform_location(shader_texture_lights.id, "u_texture_unit");
        shader_texture_lights.uniforms.u_view_projection_matrix.id = PGraphicsOpenGL::OGL_get_uniform_location(shader_texture_lights.id, "u_view_projection_matrix");
        shader_texture_lights.uniforms.u_view_matrix.id            = PGraphicsOpenGL::OGL_get_uniform_location(shader_texture_lights.id, "u_view_matrix");
        shader_texture_lights.uniforms.ambient.id                  = PGraphicsOpenGL::OGL_get_uniform_location(shader_texture_lights.id, "ambient");
        shader_texture_lights.uniforms.specular.id                 = PGraphicsOpenGL::OGL_get_uniform_location(shader_texture_lights.id, "specular");
        shader_texture_lights.uniforms.emissive.id                 = PGraphicsOpenGL::OGL_get_uniform_location(shader_texture_lights.id, "emissive");
        shader_texture_lights.uniforms.shininess.id                = PGraphicsOpenGL::OGL_get_uniform_location(shader_texture_lights.id, "shininess");
        shader_texture_lights.uniforms.lightCount.id               = PGraphicsOpenGL::OGL_get_uniform_location(shader_texture_lights.id, "lightCount");
        shader_texture_lights.uniforms.lightPosition.id            = PGraphicsOpenGL::OGL_get_uniform_location(shader_texture_lights.id, "lightPosition");
        shader_texture_lights.uniforms.lightNormal.id              = PGraphicsOpenGL::OGL_get_uniform_location(shader_texture_lights.id, "lightNormal");
        shader_texture_lights.uniforms.lightAmbient.id             = PGraphicsOpenGL::OGL_get_uniform_location(shader_texture_lights.id, "lightAmbient");
        shader_texture_lights.uniforms.lightDiffuse.id             = PGraphicsOpenGL::OGL_get_uniform_location(shader_texture_lights.id, "lightDiffuse");
        shader_texture_lights.uniforms.lightSpecular.id            = PGraphicsOpenGL::OGL_get_uniform_location(shader_texture_lights.id, "lightSpecular");
        shader_texture_lights.uniforms.lightFalloff.id             = PGraphicsOpenGL::OGL_get_uniform_location(shader_texture_lights.id, "lightFalloff");
        shader_texture_lights.uniforms.lightSpot.id                = PGraphicsOpenGL::OGL_get_uniform_location(shader_texture_lights.id, "lightSpot");
        // ES2: no setup_uniform_blocks("texture_lights", shader_texture_lights.id);
        if (!PGraphicsOpenGL::OGL_evaluate_shader_uniforms("texture_lights", shader_texture_lights.uniforms)) {
            warning("shader_texture_lights: some uniforms not found");
        }
    }

    void UShapeRendererOpenGL_ES_2_0::init_buffers() {
        // ES2: no VAO -- create VBO only
        glGenBuffers(1, &vbo);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);

        // ES2: vertex attribute pointers will be set before each draw call
        //      via bind_vertex_attributes() instead of being stored in a VAO

        // ES2: no UBO -- model matrices are uploaded individually per shape

        glBindBuffer(GL_ARRAY_BUFFER, 0);

        /* reserve memory for frame buffers to avoid reallocations */
        current_vertex_buffer.reserve(1024 * 1024);
        opaque_custom_shapes.reserve(128);
        transparent_shapes.reserve(128);
    }

    // ES2: manually bind vertex attribute pointers before each draw call
    // ES2: this replaces the VAO bind in the ES 3.0 / GL 3.3 version
    void UShapeRendererOpenGL_ES_2_0::bind_vertex_attributes() const {
        // ES2: bind the VBO
        glBindBuffer(GL_ARRAY_BUFFER, vbo);

        // ES2: position (vec4)
        glEnableVertexAttribArray(Vertex::ATTRIBUTE_LOCATION_POSITION);
        glVertexAttribPointer(Vertex::ATTRIBUTE_LOCATION_POSITION,
                              Vertex::ATTRIBUTE_SIZE_POSITION,
                              GL_FLOAT, GL_FALSE, sizeof(Vertex),
                              reinterpret_cast<void*>(offsetof(Vertex, position)));

        // ES2: normal (vec4)
        glEnableVertexAttribArray(Vertex::ATTRIBUTE_LOCATION_NORMAL);
        glVertexAttribPointer(Vertex::ATTRIBUTE_LOCATION_NORMAL,
                              Vertex::ATTRIBUTE_SIZE_NORMAL,
                              GL_FLOAT, GL_FALSE, sizeof(Vertex),
                              reinterpret_cast<void*>(offsetof(Vertex, normal)));

        // ES2: color (vec4)
        glEnableVertexAttribArray(Vertex::ATTRIBUTE_LOCATION_COLOR);
        glVertexAttribPointer(Vertex::ATTRIBUTE_LOCATION_COLOR,
                              Vertex::ATTRIBUTE_SIZE_COLOR,
                              GL_FLOAT, GL_FALSE, sizeof(Vertex),
                              reinterpret_cast<void*>(offsetof(Vertex, color)));

        // ES2: tex_coord (vec3)
        glEnableVertexAttribArray(Vertex::ATTRIBUTE_LOCATION_TEXCOORD);
        glVertexAttribPointer(Vertex::ATTRIBUTE_LOCATION_TEXCOORD,
                              Vertex::ATTRIBUTE_SIZE_TEXCOORD,
                              GL_FLOAT, GL_FALSE, sizeof(Vertex),
                              reinterpret_cast<void*>(offsetof(Vertex, tex_coord)));

        // ES2: skip transform_id and userdata attributes
        // ES2: glVertexAttribIPointer is not available in ES 2.0 and these
        // ES2: integer attributes are not used in the ES2 shaders
    }

    void UShapeRendererOpenGL_ES_2_0::computeShapeCenter(UShape& s) const {
        if (s.vertices.empty()) {
            s.center_object_space = glm::vec3(0, 0, 0);
            return;
        }
        switch (shape_center_compute_strategy) {
            case AXIS_ALIGNED_BOUNDING_BOX: {
                glm::vec3 minP(FLT_MAX), maxP(-FLT_MAX);
                for (const auto& v: s.vertices) {
                    minP = glm::min(minP, glm::vec3(v.position));
                    maxP = glm::max(maxP, glm::vec3(v.position));
                }
                s.center_object_space = (minP + maxP) * 0.5f;
                break;
            }
            case CENTER_OF_MASS: {
                glm::vec4 center(0, 0, 0, 1);
                for (const auto& v: s.vertices) {
                    center += v.position;
                }
                center /= static_cast<float>(s.vertices.size());
                s.center_object_space = center;
                break;
            }
            case ZERO_CENTER:
            default:
                s.center_object_space = glm::vec3(0, 0, 0);
                break;
        }
    }

    void UShapeRendererOpenGL_ES_2_0::enable_depth_testing() {
        PGraphicsOpenGL::OGL_enable_depth_testing();
    }

    void UShapeRendererOpenGL_ES_2_0::OGL_enable_blending() const {
        if (graphics != nullptr) {
            graphics->blendMode(graphics->get_blend_mode());
        }
    }

    void UShapeRendererOpenGL_ES_2_0::OGL_disable_blending() {
        glDisable(GL_BLEND);
    }

    void UShapeRendererOpenGL_ES_2_0::enable_depth_buffer_writing() {
        PGraphicsOpenGL::OGL_enable_depth_buffer_writing();
    }

    void UShapeRendererOpenGL_ES_2_0::disable_depth_buffer_writing() {
        PGraphicsOpenGL::OGL_disable_depth_buffer_writing();
    }

    void UShapeRendererOpenGL_ES_2_0::disable_depth_testing() {
        PGraphicsOpenGL::OGL_disable_depth_testing();
    }

    void UShapeRendererOpenGL_ES_2_0::enable_flat_shaders_and_bind_texture(GLuint& current_shader_program_id, const unsigned texture_id) const {
        if (texture_id == TEXTURE_NONE) {
            if (current_shader_program_id != shader_color.id) {
                current_shader_program_id = shader_color.id;
                glUseProgram(current_shader_program_id);
            }
        } else {
            if (current_shader_program_id != shader_texture.id) {
                current_shader_program_id = shader_texture.id;
                glUseProgram(current_shader_program_id);
            }
            PGraphicsOpenGL::OGL_bind_texture(texture_id);
        }
    }

    void UShapeRendererOpenGL_ES_2_0::enable_light_shaders_and_bind_texture(GLuint& current_shader_program_id, const unsigned texture_id) const {
        if (texture_id == TEXTURE_NONE) {
            if (current_shader_program_id != shader_color_lights.id) {
                current_shader_program_id = shader_color_lights.id;
                glUseProgram(current_shader_program_id);
            }
        } else {
            if (current_shader_program_id != shader_texture_lights.id) {
                current_shader_program_id = shader_texture_lights.id;
                glUseProgram(current_shader_program_id);
            }
            PGraphicsOpenGL::OGL_bind_texture(texture_id);
        }
    }

    // ES2: no setup_uniform_blocks() -- UBOs not available in ES 2.0

    void UShapeRendererOpenGL_ES_2_0::set_per_frame_default_shader_uniforms(const glm::mat4& view_projection_matrix, const glm::mat4& view_matrix) const {
        if (frame_light_shapes_count > 0) {
            glUseProgram(shader_color_lights.id);
            glUniformMatrix4fv(shader_color_lights.uniforms.u_view_projection_matrix.id, 1, GL_FALSE, glm::value_ptr(view_projection_matrix));
            glUniformMatrix4fv(shader_color_lights.uniforms.u_view_matrix.id, 1, GL_FALSE, glm::value_ptr(view_matrix));

            glUseProgram(shader_texture_lights.id);
            glUniformMatrix4fv(shader_texture_lights.uniforms.u_view_projection_matrix.id, 1, GL_FALSE, glm::value_ptr(view_projection_matrix));
            glUniformMatrix4fv(shader_texture_lights.uniforms.u_view_matrix.id, 1, GL_FALSE, glm::value_ptr(view_matrix));
            glUniform1i(shader_texture_lights.uniforms.u_texture_unit.id, 0);
        }
        if (frame_flat_shapes_count > 0) {
            glUseProgram(shader_color.id);
            glUniformMatrix4fv(shader_color.uniforms.u_view_projection_matrix.id, 1, GL_FALSE, glm::value_ptr(view_projection_matrix));

            glUseProgram(shader_texture.id);
            glUniformMatrix4fv(shader_texture.uniforms.u_view_projection_matrix.id, 1, GL_FALSE, glm::value_ptr(view_projection_matrix));
            glUniform1i(shader_texture.uniforms.u_texture_unit.id, 0);
        }
        if (graphics != nullptr &&
            graphics->get_stroke_render_mode() == STROKE_RENDER_MODE_LINE_SHADER &&
            frame_line_shapes_count > 0) {
            glUseProgram(shader_line.id);
            update_line_shader_uniforms(view_matrix, graphics->projection_matrix);
        }
    }

    void UShapeRendererOpenGL_ES_2_0::set_light_uniforms(const ShaderUniforms& uniforms, const LightingState& lighting) {
        if (uniform_exists(uniforms.ambient.id)) {
            glUniform4fv(uniforms.ambient.id, 1, &lighting.ambient[0]);
        }
        if (uniform_exists(uniforms.specular.id)) {
            glUniform4fv(uniforms.specular.id, 1, &lighting.specular[0]);
        }
        if (uniform_exists(uniforms.emissive.id)) {
            glUniform4fv(uniforms.emissive.id, 1, &lighting.emissive[0]);
        }
        if (uniform_exists(uniforms.shininess.id)) {
            glUniform1f(uniforms.shininess.id, lighting.shininess);
        }

        const int count = std::min(lighting.lightCount, LightingState::MAX_LIGHTS);
        if (uniform_exists(uniforms.lightCount.id)) {
            glUniform1i(uniforms.lightCount.id, count);
        }
        if (count <= 0) {
            return;
        }

        if (uniform_exists(uniforms.lightPosition.id)) {
            glUniform4fv(uniforms.lightPosition.id, count, reinterpret_cast<const float*>(lighting.lightPositions));
        }
        if (uniform_exists(uniforms.lightNormal.id)) {
            glUniform3fv(uniforms.lightNormal.id, count, reinterpret_cast<const float*>(lighting.lightNormals));
        }
        if (uniform_exists(uniforms.lightAmbient.id)) {
            glUniform3fv(uniforms.lightAmbient.id, count, reinterpret_cast<const float*>(lighting.lightAmbientColors));
        }
        if (uniform_exists(uniforms.lightDiffuse.id)) {
            glUniform3fv(uniforms.lightDiffuse.id, count, reinterpret_cast<const float*>(lighting.lightDiffuseColors));
        }
        if (uniform_exists(uniforms.lightSpecular.id)) {
            glUniform3fv(uniforms.lightSpecular.id, count, reinterpret_cast<const float*>(lighting.lightSpecularColors));
        }
        if (uniform_exists(uniforms.lightFalloff.id)) {
            glUniform3fv(uniforms.lightFalloff.id, count, reinterpret_cast<const float*>(lighting.lightFalloffCoeffs));
        }
        if (uniform_exists(uniforms.lightSpot.id)) {
            glUniform2fv(uniforms.lightSpot.id, count, reinterpret_cast<const float*>(lighting.lightSpotParams));
        }
    }

    const ShaderProgram& UShapeRendererOpenGL_ES_2_0::get_shader_program_cached() const {
        return frame_state_cache.cached_shader_program;
    }

    bool UShapeRendererOpenGL_ES_2_0::use_shader_program_cached(const ShaderProgram& required_shader_program) {
        if (required_shader_program.id != frame_state_cache.cached_shader_program.id) {
            frame_state_cache.cached_shader_program = required_shader_program;
            glUseProgram(frame_state_cache.cached_shader_program.id);
            return true;
        }
        return false;
    }

    bool UShapeRendererOpenGL_ES_2_0::set_uniform_model_matrix(const UShape&        shape,
                                                                const ShaderProgram& shader_program) {
        if (uniform_available(shader_program.uniforms.u_model_matrix.id)) {
            glUniformMatrix4fv(shader_program.uniforms.u_model_matrix.id, 1, GL_FALSE, glm::value_ptr(shape.model_matrix));
            return true;
        }
        return false;
    }

    void UShapeRendererOpenGL_ES_2_0::OGL_set_point_size_and_line_width(const UShape& shape) const {
        if (graphics == nullptr) {
            return;
        }
        if (shape.mode == LINES ||
            shape.mode == LINE_STRIP ||
            shape.mode == LINE_LOOP) {
            if (graphics->get_stroke_render_mode() == STROKE_RENDER_MODE_NATIVE) {
                // ES2: ES 2.0 only guarantees line width of 1.0
                constexpr float clamped_width = 1;
                glLineWidth(clamped_width);
            }
        }
        // ES2: glPointSize is not available in OpenGL ES 2.0
        // ES2: point size must be set via gl_PointSize in the vertex shader
    }

    void UShapeRendererOpenGL_ES_2_0::render_shape_line_shader(const glm::mat4& view_matrix, const glm::mat4& projection_matrix, const UShape& shape) {
        // ES2: always use individual model matrix uniform instead of UBO
        CHECK_OPENGL_ERROR_BLOCK("model_matrix", {
            if (uniform_available(shader_line.uniforms.u_model_matrix.id)) {
                glUniformMatrix4fv(shader_line.uniforms.u_model_matrix.id, 1, GL_FALSE, glm::value_ptr(shape.model_matrix));
            }
        });

        if (shape.light_enabled) {
            warning_in_function_once("STROKE_RENDER_MODE_LINE_SHADER does not support light");
        }
        draw_vertex_buffer(shape);
    }

    void UShapeRendererOpenGL_ES_2_0::update_line_shader_uniforms(const glm::mat4& view_matrix, const glm::mat4& projection_matrix) const {
        CHECK_OPENGL_ERROR_BLOCK("view_matrix", {
            if (uniform_available(shader_line.uniforms.u_view_matrix.id)) {
                glUniformMatrix4fv(shader_line.uniforms.u_view_matrix.id, 1, GL_FALSE, glm::value_ptr(view_matrix));
            }
        });
        CHECK_OPENGL_ERROR_BLOCK("projection_matrix", {
            if (uniform_available(shader_line.uniforms.u_projection_matrix.id)) {
                glUniformMatrix4fv(shader_line.uniforms.u_projection_matrix.id, 1, GL_FALSE, glm::value_ptr(projection_matrix));
            }
        });
        CHECK_OPENGL_ERROR_BLOCK("viewport", {
            if (uniform_available(shader_line.uniforms.u_viewport.id)) {
                GLint viewport[4];
                glGetIntegerv(GL_VIEWPORT, viewport);
                glm::vec4 view_port(static_cast<float>(viewport[0]),
                                    static_cast<float>(viewport[1]),
                                    static_cast<float>(viewport[2]),
                                    static_cast<float>(viewport[3]));
                glUniform4fv(shader_line.uniforms.u_viewport.id, 1, &view_port[0]);
            }
        });
        CHECK_OPENGL_ERROR_BLOCK("perspective", {
            if (uniform_available(shader_line.uniforms.u_perspective.id)) {
                glUniform1i(shader_line.uniforms.u_perspective.id, 0);
            }
        });
        CHECK_OPENGL_ERROR_BLOCK("scale", {
            if (uniform_available(shader_line.uniforms.u_scale.id)) {
                glm::vec3 scale(0.99, 0.99, 0.99);
                glUniform3fv(shader_line.uniforms.u_scale.id, 1, glm::value_ptr(scale));
            }
        });
    }

    void UShapeRendererOpenGL_ES_2_0::flush_shapes_z_order(const std::vector<UShape>& point_shapes,
                                                            const std::vector<UShape>& line_shapes,
                                                            std::vector<UShape>&       triangulated_shapes,
                                                            const glm::mat4&           view_matrix,
                                                            const glm::mat4&           projection_matrix) {
        if (point_shapes.empty() && line_shapes.empty() && triangulated_shapes.empty()) { return; }

        /* clear and reserve shape bins */
        opaque_custom_shapes.clear();
        transparent_shapes.clear();
        flat_shape_batches.clear();
        light_shape_batches.clear();

        opaque_custom_shapes.reserve(triangulated_shapes.size());
        transparent_shapes.reserve(triangulated_shapes.size());

        /* sort shapes into bins and batches in a single pass */
        for (auto& s: triangulated_shapes) {
            if (s.transparent) {
                transparent_shapes.push_back(&s);
            } else if (s.light_enabled) {
                TextureBatch& batch = light_shape_batches[s.texture_id];
                batch.texture_id    = s.texture_id;
                batch.shapes.push_back(&s);
                batch.max_vertices += s.vertices.size();
            } else if (s.shader != nullptr || s.vertex_buffer != nullptr) {
                opaque_custom_shapes.push_back(&s);
            } else {
                TextureBatch& batch = flat_shape_batches[s.texture_id];
                batch.texture_id    = s.texture_id;
                batch.shapes.push_back(&s);
                batch.max_vertices += s.vertices.size();
            }
        }

        /* compute view_projection_matrix once per frame */
        const glm::mat4 view_projection_matrix = projection_matrix * view_matrix;

        /* compute depth and sort transparent shapes */
        if (!transparent_shapes.empty()) {
            for (UShape* s: transparent_shapes) {
                const glm::vec4 center_world_space = s->model_matrix * glm::vec4(s->center_object_space, 1.0f);
                const glm::vec4 center_view_space  = view_projection_matrix * center_world_space;
                s->depth                           = center_view_space.z / center_view_space.w;
            }
            std::sort(transparent_shapes.begin(), transparent_shapes.end(),
                      [](const UShape* A, const UShape* B) {
                          return A->depth > B->depth;
                      });
        }

        // ES2: no bind_default_vertex_array() -- attributes are bound before each draw call
        // ES2: bind VBO and set attributes manually
        bind_vertex_attributes();

        set_per_frame_default_shader_uniforms(view_projection_matrix, view_matrix);

        /* render pass: opaque flat shapes */
        if (!flat_shape_batches.empty()) {
            enable_depth_testing();
            enable_depth_buffer_writing();
            OGL_disable_blending();
            for (auto& [texture_id, batch]: flat_shape_batches) {
                enable_flat_shaders_and_bind_texture(frame_state_cache.cached_shader_program.id, texture_id);
                render_batch(batch);
            }
        }
        /* render pass: opaque light shapes */
        if (!light_shape_batches.empty()) {
            enable_depth_testing();
            enable_depth_buffer_writing();
            OGL_disable_blending();
            for (auto& [texture_id, batch]: light_shape_batches) {
                enable_light_shaders_and_bind_texture(frame_state_cache.cached_shader_program.id, texture_id);
                render_batch(batch);
            }
        }
        /* render pass: opaque custom shapes */
        for (const auto* shape: opaque_custom_shapes) {
            render_shape(*shape);
        }
        /* render pass: opaque point + line shapes */
        if (graphics->get_stroke_render_mode() == STROKE_RENDER_MODE_LINE_SHADER ||
            graphics->get_point_render_mode() == POINT_RENDER_MODE_POINT_SHADER ||
            graphics->get_stroke_render_mode() == STROKE_RENDER_MODE_NATIVE ||
            graphics->get_point_render_mode() == POINT_RENDER_MODE_NATIVE) {
            enable_depth_testing();
            enable_depth_buffer_writing();
            OGL_disable_blending();
        }
        if (graphics->get_point_render_mode() == POINT_RENDER_MODE_POINT_SHADER) {
            warning_in_function_once("POINT_RENDER_MODE_POINT_SHADER currently not supported");
        } else {
            for (auto& shape: point_shapes) {
                render_shape(shape);
            }
        }
        if (graphics->get_stroke_render_mode() == STROKE_RENDER_MODE_LINE_SHADER) {
            use_shader_program_cached(shader_line);
            update_line_shader_uniforms(view_matrix, projection_matrix);
            render_line_shader_batch(line_shapes);
        } else {
            for (auto& shape: line_shapes) {
                render_shape(shape);
            }
        }
        /* render pass: transparent shapes */
        enable_depth_testing();
        disable_depth_buffer_writing();
        OGL_enable_blending();
        if (!transparent_shapes.empty()) {
            bool cache_hint_force_depth_test       = graphics->hint_force_enable_depth_test;
            graphics->hint_force_enable_depth_test = true;
            for (auto* shape: transparent_shapes) {
                render_shape(*shape);
            }
            graphics->hint_force_enable_depth_test = cache_hint_force_depth_test;
        }

        // ES2: no unbind_default_vertex_array()
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    size_t UShapeRendererOpenGL_ES_2_0::calculate_line_shader_vertex_count(const UShape& stroke_shape) {
        const size_t n = stroke_shape.vertices.size();
        constexpr size_t vertices_per_segment = 6;

        switch (stroke_shape.mode) {
            case LINES: {
                return n;
            }
            case TRIANGLE_FAN: {
                if (n >= 3) {
                    return (n - 2) * 3 * vertices_per_segment;
                }
                return 0;
            }
            case TRIANGLES: {
                const size_t complete_triangles = n / 3;
                return complete_triangles * 3 * vertices_per_segment;
            }
            case TRIANGLE_STRIP: {
                if (n >= 3) {
                    return (n - 2) * 3 * vertices_per_segment;
                }
                return 0;
            }
            case QUAD_STRIP: {
                if (n >= 4) {
                    const size_t quad_count = (n - 2) / 2;
                    return quad_count * 4 * vertices_per_segment;
                }
                return 0;
            }
            case QUADS: {
                const size_t complete_quads = n / 4;
                return complete_quads * 4 * vertices_per_segment;
            }
            default:
            case LINE_STRIP:
            case POLYGON: {
                if (n < 2) {
                    return 0;
                }
                size_t segment_count = n - 1;
                if (stroke_shape.closed && n > 2) {
                    segment_count += 1;
                }
                return segment_count * vertices_per_segment;
            }
        }
    }

    void UShapeRendererOpenGL_ES_2_0::flush_shapes_submission_order(const std::vector<UShape>& shapes,
                                                                     const glm::mat4&           view_matrix,
                                                                     const glm::mat4&           projection_matrix) {
        if (shapes.empty()) { return; }
        const glm::mat4 view_projection_matrix = projection_matrix * view_matrix;

        // ES2: no bind_default_vertex_array() -- attributes are bound before each draw call
        bind_vertex_attributes();

        set_per_frame_default_shader_uniforms(view_projection_matrix, view_matrix);

        for (auto& shape: shapes) {
            render_shape(shape);
        }

        // ES2: no unbind_default_vertex_array()
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    void UShapeRendererOpenGL_ES_2_0::flush_immediately(const std::vector<UShape>& shapes,
                                                         const glm::mat4&           view_matrix,
                                                         const glm::mat4&           projection_matrix) {
        flush_shapes_submission_order(shapes, view_matrix, projection_matrix);
    }

    void UShapeRendererOpenGL_ES_2_0::process_shapes_z_order(std::vector<UShape>& processed_point_shapes,
                                                              std::vector<UShape>& processed_line_shapes,
                                                              std::vector<UShape>& processed_triangle_shapes) {
        if (shapes.empty() || graphics == nullptr) { return; }

        for (auto& s: shapes) {
            if (!s.filled) {
                if (s.mode == POINTS) {
                    process_point_shape_z_order(processed_triangle_shapes, processed_point_shapes, s);
                } else {
                    process_stroke_shapes_z_order(processed_triangle_shapes, processed_line_shapes, s);
                }
                continue;
            }
            if (s.filled) {
                graphics->convert_fill_shape_to_triangles(s);
                s.mode = TRIANGLES;
                if (graphics->get_triangle_emitter_callback() != nullptr) { graphics->emit_shape_fill_triangles(s); }
                processed_triangle_shapes.push_back(std::move(s));
            }
        }
    }

    void UShapeRendererOpenGL_ES_2_0::process_shapes_submission_order(std::vector<UShape>& processed_shapes) {
        if (shapes.empty() || graphics == nullptr) { return; }

        for (auto& s: shapes) {
            if (!s.filled) {
                if (s.mode == POINTS) {
                    process_point_shape_submission_order(processed_shapes, s);
                } else {
                    process_stroke_shapes_submission_order(processed_shapes, s);
                }
                continue;
            }
            if (s.filled) {
                graphics->convert_fill_shape_to_triangles(s);
                if (s.vertex_buffer == nullptr) {
                    if (s.mode != TRIANGLES) {
                        warning_in_function_once("shape mode should be of type TRIANGLES. this should never happen ...");
                    }
                }
                if (graphics->get_triangle_emitter_callback() != nullptr) { graphics->emit_shape_fill_triangles(s); }
                processed_shapes.push_back(std::move(s));
            }
        }
    }

    void UShapeRendererOpenGL_ES_2_0::convert_point_shape_to_triangles(std::vector<UShape>& processed_triangle_shapes, UShape& point_shape) {
        std::vector<Vertex> triangulated_vertices = convertPointsToTriangles(point_shape.vertices, point_shape.stroke.point_weight);
        point_shape.vertices                      = std::move(triangulated_vertices);
        point_shape.filled                        = true;
        point_shape.mode                          = TRIANGLES;
        point_shape.transparent = point_shape.transparent || point_shape.texture_id != TEXTURE_NONE;
        processed_triangle_shapes.push_back(std::move(point_shape));
    }

    void UShapeRendererOpenGL_ES_2_0::convert_point_shape_for_shader(std::vector<UShape>& processed_point_shapes, UShape& point_shape) {
        warning_in_function_once("TODO unsupported point render mode 'POINT_RENDER_MODE_POINT_SHADER'");
        processed_point_shapes.push_back(std::move(point_shape));
    }

    void UShapeRendererOpenGL_ES_2_0::process_point_shape_z_order(std::vector<UShape>& processed_triangle_shapes, std::vector<UShape>& processed_point_shapes, UShape& point_shape) const {
        if (graphics == nullptr) { return; }
        if (graphics->get_point_render_mode() == POINT_RENDER_MODE_TRIANGULATE) {
            convert_point_shape_to_triangles(processed_triangle_shapes, point_shape);
        } else if (graphics->get_point_render_mode() == POINT_RENDER_MODE_NATIVE) {
            // ES2: native points may behave differently on ES 2.0 devices
            warning_in_function_once("in OpenGL ES 2.0 native points may behave differently across devices.");
            if (point_shape.texture_id != TEXTURE_NONE) {
                point_shape.texture_id = TEXTURE_NONE;
                warning_in_function_once("removing texture for points in native render mode");
            }
            processed_point_shapes.push_back(std::move(point_shape));
        } else if (graphics->get_point_render_mode() == POINT_RENDER_MODE_POINT_SHADER) {
            warning_in_function_once("TODO pointer shader is not implemented yet");
            convert_point_shape_for_shader(processed_point_shapes, point_shape);
        }
    }

    void UShapeRendererOpenGL_ES_2_0::process_point_shape_submission_order(std::vector<UShape>& processed_shape_batch, UShape& point_shape) const {
        if (graphics == nullptr) { return; }
        if (graphics->get_point_render_mode() == POINT_RENDER_MODE_TRIANGULATE) {
            convert_point_shape_to_triangles(processed_shape_batch, point_shape);
        } else if (graphics->get_point_render_mode() == POINT_RENDER_MODE_NATIVE) {
            // ES2: native points may behave differently on ES 2.0 devices
            warning_in_function_once("in OpenGL ES 2.0 native points may behave differently across devices.");
            if (point_shape.texture_id != TEXTURE_NONE) {
                point_shape.texture_id = TEXTURE_NONE;
                warning_in_function_once("removing texture for points in native point render mode");
            }
            processed_shape_batch.push_back(std::move(point_shape));
        } else if (graphics->get_point_render_mode() == POINT_RENDER_MODE_POINT_SHADER) {
            warning_in_function_once("TODO pointer shader is not implemented yet");
            convert_point_shape_for_shader(processed_shape_batch, point_shape);
        }
    }

    void UShapeRendererOpenGL_ES_2_0::convert_stroke_shape_to_triangles_2D(std::vector<UShape>& processed_triangle_shapes, UShape& stroke_shape) const {
        if (graphics == nullptr) { return; }
        std::vector<UShape> converted_shapes;
        converted_shapes.reserve(stroke_shape.vertices.size());
        PGraphics::convert_stroke_shape_to_line_strip(stroke_shape, converted_shapes);
        if (!converted_shapes.empty()) {
            std::vector<Vertex> total_triangulated_vertices;
            size_t              estimated_vertices = 0;
            for (const auto& cs: converted_shapes) {
                estimated_vertices += cs.vertices.size() > 1 ? (cs.vertices.size() - 1) * 6 : 6;
            }
            total_triangulated_vertices.reserve(estimated_vertices);
            for (auto& cs: converted_shapes) {
                graphics->triangulate_line_strip_vertex(stroke_shape.model_matrix,
                                                        cs.vertices,
                                                        cs.stroke,
                                                        cs.closed,
                                                        total_triangulated_vertices);
            }
            UShape cs;
            cs.filled       = true;
            cs.mode         = TRIANGLES;
            cs.model_matrix = glm::mat4(1.0f);
            cs.vertices     = std::move(total_triangulated_vertices);
            cs.transparent  = stroke_shape.transparent;
            processed_triangle_shapes.push_back(std::move(cs));
        }
    }

    void UShapeRendererOpenGL_ES_2_0::convert_stroke_shape_to_triangles_3D_tube(std::vector<UShape>& processed_triangle_shapes, UShape& stroke_shape) {
        std::vector<UShape> converted_shapes;
        converted_shapes.reserve(stroke_shape.vertices.size());
        PGraphics::convert_stroke_shape_to_line_strip(stroke_shape, converted_shapes);
        for (auto& cs: converted_shapes) {
            const std::vector<Vertex> triangulated_vertices = generate_tube_mesh(cs.vertices,
                                                                                 cs.stroke.stroke_weight / 2.0f,
                                                                                 cs.closed);
            cs.vertices                                     = std::move(triangulated_vertices);
            cs.filled                                       = true;
            cs.mode                                         = TRIANGLES;
            cs.transparent                                  = stroke_shape.transparent;
            processed_triangle_shapes.push_back(std::move(cs));
        }
        warning_in_function_once("stroke render mode 'STROKE_RENDER_MODE_TUBE_3D' is not tested ...");
    }

    void UShapeRendererOpenGL_ES_2_0::convert_stroke_shape_for_native(UShape& stroke_shape) {
        if (stroke_shape.mode == LINES ||
            stroke_shape.mode == LINE_STRIP ||
            stroke_shape.mode == LINE_LOOP) {
            return;
        }

        const auto&  v = stroke_shape.vertices;
        const size_t n = v.size();

        std::vector<Vertex> out;
        out.reserve(n * 2);
        auto add_segment = [&](const size_t i, const size_t j) {
            if (i < n && j < n) {
                out.push_back(v[i]);
                out.push_back(v[j]);
            }
        };

        switch (stroke_shape.mode) {
            case TRIANGLES: {
                const size_t m = (n / 3) * 3;
                for (size_t i = 0; i + 2 < m; i += 3) {
                    const size_t a = i, b = i + 1, c = i + 2;
                    add_segment(a, b);
                    add_segment(b, c);
                    add_segment(c, a);
                }
                stroke_shape.vertices = std::move(out);
                stroke_shape.mode     = LINES;
                stroke_shape.closed   = false;
                stroke_shape.filled   = false;
                break;
            }
            case TRIANGLE_STRIP: {
                if (n >= 3) {
                    for (size_t k = 2; k < n; ++k) {
                        const size_t a = k - 2, b = k - 1, c = k;
                        add_segment(a, b);
                        add_segment(b, c);
                        add_segment(c, a);
                    }
                }
                stroke_shape.vertices = std::move(out);
                stroke_shape.mode     = LINES;
                stroke_shape.closed   = false;
                stroke_shape.filled   = false;
                break;
            }
            case TRIANGLE_FAN: {
                if (n >= 3) {
                    constexpr size_t center = 0;
                    for (size_t i = 1; i + 1 < n; ++i) {
                        const size_t a = center, b = i, c = i + 1;
                        add_segment(a, b);
                        add_segment(b, c);
                        add_segment(c, a);
                    }
                }
                stroke_shape.vertices = std::move(out);
                stroke_shape.mode     = LINES;
                stroke_shape.closed   = false;
                stroke_shape.filled   = false;
                break;
            }
            case QUADS: {
                const size_t q = (n / 4) * 4;
                for (size_t i = 0; i + 3 < q; i += 4) {
                    const size_t a = i, b = i + 1, c = i + 2, d = i + 3;
                    add_segment(a, b);
                    add_segment(b, c);
                    add_segment(c, d);
                    add_segment(d, a);
                }
                stroke_shape.vertices = std::move(out);
                stroke_shape.mode     = LINES;
                stroke_shape.closed   = false;
                stroke_shape.filled   = false;
                break;
            }
            case QUAD_STRIP: {
                for (size_t i = 0; i + 3 < n; i += 2) {
                    const size_t a = i, b = i + 1, c = i + 2, d = i + 3;
                    add_segment(a, b);
                    add_segment(b, d);
                    add_segment(d, c);
                    add_segment(c, a);
                }
                stroke_shape.vertices = std::move(out);
                stroke_shape.mode     = LINES;
                stroke_shape.closed   = false;
                stroke_shape.filled   = false;
                break;
            }
            case POLYGON:
            default: {
                stroke_shape.mode   = stroke_shape.closed ? LINE_LOOP : LINE_STRIP;
                stroke_shape.filled = false;
                break;
            }
        }
    }

    void UShapeRendererOpenGL_ES_2_0::process_stroke_shape_for_line_shader(UShape& stroke_shape, std::vector<Vertex>& line_vertices) {
        const auto&  v = stroke_shape.vertices;
        const size_t n = v.size();

        auto add_segment = [&](const size_t i, const size_t j) {
            if (i < n && j < n) {
                // ES2: use PGraphicsOpenGL_ES_2_0::ES2_add_line_quad instead of PGraphicsOpenGL_3::OGL3_add_line_quad
                PGraphicsOpenGL_ES_2_0::ES2_add_line_quad(v[i], v[j], stroke_shape.stroke.stroke_weight, line_vertices);
            }
        };

        auto add_segment_with_bevel = [&](const size_t prev_idx, const size_t curr_idx, const size_t next_idx) {
            if (prev_idx < n && curr_idx < n && next_idx < n) {
                // ES2: use PGraphicsOpenGL_ES_2_0::ES2_add_line_quad_and_bevel
                PGraphicsOpenGL_ES_2_0::ES2_add_line_quad_and_bevel(v[prev_idx], v[curr_idx], v[next_idx], stroke_shape.stroke.stroke_weight, line_vertices);
            }
        };

        switch (stroke_shape.mode) {
            case LINES: {
                for (size_t i = 0; i + 1 < n; i += 2) {
                    add_segment(i, i + 1);
                }
            } break;
            case TRIANGLE_FAN: {
                if (n >= 3) {
                    constexpr size_t center = 0;
                    for (size_t i = 1; i + 1 < n; ++i) {
                        const size_t a = center, b = i, c = i + 1;
                        add_segment(a, b);
                        add_segment(b, c);
                        add_segment(c, a);
                    }
                }
            } break;
            case TRIANGLES: {
                const size_t m = (n / 3) * 3;
                for (size_t i = 0; i + 2 < m; i += 3) {
                    const size_t a = i, b = i + 1, c = i + 2;
                    add_segment(a, b);
                    add_segment(b, c);
                    add_segment(c, a);
                }
            } break;
            case TRIANGLE_STRIP: {
                if (n >= 3) {
                    for (size_t k = 2; k < n; ++k) {
                        const size_t a = k - 2, b = k - 1, c = k;
                        add_segment(a, b);
                        add_segment(b, c);
                        add_segment(c, a);
                    }
                }
            } break;
            case QUAD_STRIP: {
                for (size_t i = 0; i + 3 < n; i += 2) {
                    const size_t a = i, b = i + 1, c = i + 2, d = i + 3;
                    add_segment(a, b);
                    add_segment(b, d);
                    add_segment(d, c);
                    add_segment(c, a);
                }
            } break;
            case QUADS: {
                const size_t q = (n / 4) * 4;
                for (size_t i = 0; i + 3 < q; i += 4) {
                    const size_t a = i, b = i + 1, c = i + 2, d = i + 3;
                    add_segment(a, b);
                    add_segment(b, c);
                    add_segment(c, d);
                    add_segment(d, a);
                }
            } break;
            default:
            case LINE_STRIP:
            case POLYGON: {
                if (n < 2) {
                    break;
                }
                if (n == 2) {
                    add_segment(0, 1);
                    break;
                }
                if (!stroke_shape.closed) {
                    for (size_t i = 0; i + 2 < n; ++i) {
                        const size_t prev = (i + n - 1) % n;
                        const size_t curr = i;
                        const size_t next = (i + 1) % n;
                        add_segment_with_bevel(prev, curr, next);
                    }
                    add_segment(n - 3, n - 2);
                } else {
                    for (size_t i = 0; i < n; ++i) {
                        const size_t prev = (i + n - 1) % n;
                        const size_t curr = i;
                        const size_t next = (i + 1) % n;
                        add_segment_with_bevel(prev, curr, next);
                    }
                }
                break;
            }
        }
        stroke_shape.mode = LINE_STRIP;
    }

    void UShapeRendererOpenGL_ES_2_0::convert_stroke_shape_for_line_shader(std::vector<UShape>& processed_line_shapes, UShape& stroke_shape) {
        std::vector<Vertex> line_vertices;
        const size_t        compute_required_vertices = calculate_line_shader_vertex_count(stroke_shape);
        line_vertices.reserve(compute_required_vertices);
        process_stroke_shape_for_line_shader(stroke_shape, line_vertices);

        stroke_shape.vertices = std::move(line_vertices);
        stroke_shape.draw_as = TRIANGLES;
        processed_line_shapes.push_back(std::move(stroke_shape));
    }

    void UShapeRendererOpenGL_ES_2_0::convert_stroke_shape_for_barycentric_shader(std::vector<UShape>& processed_line_shapes, UShape& stroke_shape) {
        std::vector<UShape> converted_shapes;
        converted_shapes.reserve(stroke_shape.vertices.size());
        PGraphics::convert_stroke_shape_to_line_strip(stroke_shape, converted_shapes);
        for (auto& cs: converted_shapes) {
            processed_line_shapes.push_back(std::move(cs));
        }
        warning_in_function_once("unsupported stroke render mode 'STROKE_RENDER_MODE_BARYCENTRIC_SHADER'");
    }

    // ES2: no convert_stroke_shape_for_geometry_shader -- geometry shaders are not available in ES 2.0

    void UShapeRendererOpenGL_ES_2_0::emit_stroke_shapes(UShape& stroke_shape, const StrokeRenderMode stroke_render_mode) const {
        if (graphics == nullptr) { return; }
        if (graphics->get_stroke_emitter_callback() != nullptr) {
            if (stroke_render_mode == STROKE_RENDER_MODE_NATIVE ||
                stroke_render_mode == STROKE_RENDER_MODE_LINE_SHADER ||
                stroke_render_mode == STROKE_RENDER_MODE_BARYCENTRIC_SHADER) {
                // ES2: no STROKE_RENDER_MODE_GEOMETRY_SHADER
                graphics->emit_shape_stroke_line_strip(stroke_shape);
            }
        }
        if (graphics->get_triangle_emitter_callback() != nullptr) {
            if (stroke_render_mode == STROKE_RENDER_MODE_TUBE_3D) {
                std::vector<UShape> triangle_shapes;
                convert_stroke_shape_to_triangles_3D_tube(triangle_shapes, stroke_shape);
                for (auto& ts: triangle_shapes) {
                    graphics->emit_shape_fill_triangles(ts);
                }
            }
            if (stroke_render_mode == STROKE_RENDER_MODE_TRIANGULATE_2D) {
                std::vector<UShape> triangle_shapes;
                convert_stroke_shape_to_triangles_2D(triangle_shapes, stroke_shape);
                for (auto& ts: triangle_shapes) {
                    graphics->emit_shape_fill_triangles(ts);
                }
            }
        }
    }

    void UShapeRendererOpenGL_ES_2_0::process_stroke_shapes_z_order(std::vector<UShape>& processed_triangle_shapes, std::vector<UShape>& processed_stroke_shapes, UShape& stroke_shape) const {
        if (graphics == nullptr) { return; }
        const StrokeRenderMode stroke_render_mode = graphics->get_stroke_render_mode();
        emit_stroke_shapes(stroke_shape, stroke_render_mode);
        switch (stroke_render_mode) {
            case STROKE_RENDER_MODE_TUBE_3D: {
                convert_stroke_shape_to_triangles_3D_tube(processed_triangle_shapes, stroke_shape);
            } break;
            case STROKE_RENDER_MODE_NATIVE: {
                process_stroke_shape_for_native(processed_stroke_shapes, stroke_shape);
            } break;
            case STROKE_RENDER_MODE_LINE_SHADER: {
                convert_stroke_shape_for_line_shader(processed_stroke_shapes, stroke_shape);
            } break;
            case STROKE_RENDER_MODE_BARYCENTRIC_SHADER: {
                convert_stroke_shape_for_barycentric_shader(processed_stroke_shapes, stroke_shape);
            } break;
            case STROKE_RENDER_MODE_GEOMETRY_SHADER: {
                // ES2: geometry shaders not available -- fall back to line shader
                warning_in_function_once("STROKE_RENDER_MODE_GEOMETRY_SHADER not available in OpenGL ES 2.0, falling back to STROKE_RENDER_MODE_LINE_SHADER");
                convert_stroke_shape_for_line_shader(processed_stroke_shapes, stroke_shape);
            } break;
            case STROKE_RENDER_MODE_TRIANGULATE_2D:
            default: {
                convert_stroke_shape_to_triangles_2D(processed_triangle_shapes, stroke_shape);
            } break;
        }
    }

    void UShapeRendererOpenGL_ES_2_0::process_stroke_shape_for_native(std::vector<UShape>& processed_shape_batch, UShape& stroke_shape) {
        if (stroke_shape.mode == LINES ||
            stroke_shape.mode == LINE_STRIP ||
            stroke_shape.mode == LINE_LOOP) {
        } else if (stroke_shape.mode == POINTS) {
            warning_in_function_once("POINTS should not to be handled here ... this should never happen.");
        } else {
            switch (stroke_shape.mode) {
                case LINES:
                case LINE_STRIP:
                case LINE_LOOP:
                    break;
                case TRIANGLES:
                case TRIANGLE_STRIP:
                case TRIANGLE_FAN:
                case QUADS:
                case QUAD_STRIP:
                    convert_stroke_shape_for_native(stroke_shape);
                case POLYGON:
                default:
                    stroke_shape.mode = stroke_shape.closed ? LINE_LOOP : LINE_STRIP;
            }
        }
        processed_shape_batch.push_back(std::move(stroke_shape));
    }

    void UShapeRendererOpenGL_ES_2_0::process_stroke_shapes_submission_order(std::vector<UShape>& processed_stroke_shapes, UShape& stroke_shape) const {
        if (graphics == nullptr) { return; }
        const StrokeRenderMode stroke_render_mode = graphics->get_stroke_render_mode();
        emit_stroke_shapes(stroke_shape, stroke_render_mode);
        switch (stroke_render_mode) {
            case STROKE_RENDER_MODE_TUBE_3D: {
                convert_stroke_shape_to_triangles_3D_tube(processed_stroke_shapes, stroke_shape);
            } break;
            case STROKE_RENDER_MODE_NATIVE: {
                process_stroke_shape_for_native(processed_stroke_shapes, stroke_shape);
            } break;
            case STROKE_RENDER_MODE_LINE_SHADER: {
                convert_stroke_shape_for_line_shader(processed_stroke_shapes, stroke_shape);
            } break;
            case STROKE_RENDER_MODE_BARYCENTRIC_SHADER: {
                convert_stroke_shape_for_barycentric_shader(processed_stroke_shapes, stroke_shape);
            } break;
            case STROKE_RENDER_MODE_GEOMETRY_SHADER: {
                // ES2: geometry shaders not available -- fall back to line shader
                warning_in_function_once("STROKE_RENDER_MODE_GEOMETRY_SHADER not available in OpenGL ES 2.0, falling back to STROKE_RENDER_MODE_LINE_SHADER");
                convert_stroke_shape_for_line_shader(processed_stroke_shapes, stroke_shape);
            } break;
            case STROKE_RENDER_MODE_TRIANGULATE_2D:
            default: {
                convert_stroke_shape_to_triangles_2D(processed_stroke_shapes, stroke_shape);
            } break;
        }
    }

    size_t UShapeRendererOpenGL_ES_2_0::estimate_triangle_count(const UShape& s) {
        const size_t n = s.vertices.size();
        if (n < 3 || !s.filled) {
            return 0;
        }

        switch (s.mode) {
            case TRIANGLES: return n / 3 * 3;
            case TRIANGLE_STRIP:
            case TRIANGLE_FAN:
            case POLYGON: return (n - 2) * 3;
            case QUADS: return n / 4 * 6;
            case QUAD_STRIP: return n >= 4 ? (n / 2 - 1) * 6 : 0;
            default: return 0;
        }
    }

    // ES2: render_batch draws shapes one-by-one with individual glUniformMatrix4fv calls
    // ES2: this replaces the UBO-based multi-transform batching in UShapeRendererOpenGL_3
    void UShapeRendererOpenGL_ES_2_0::render_batch(const TextureBatch& batch) {
        const std::vector<UShape*>& shapes_to_render = batch.shapes;

        if (shapes_to_render.empty()) {
            return;
        }

        /* resize VBO once per batch */
        if (batch.max_vertices > frame_state_cache.cached_max_vertices_per_draw) {
            frame_state_cache.cached_max_vertices_per_draw = batch.max_vertices;
            frame_state_cache.cached_require_buffer_resize = true;
        }

        // ES2: resolve the correct ShaderProgram with initialized uniforms.
        // enable_flat/light_shaders_and_bind_texture only updates cached_shader_program.id,
        // not uniforms, so we must look up the full struct by comparing program IDs.
        const ShaderProgram* resolved_shader = nullptr;
        const GLuint         active_id       = frame_state_cache.cached_shader_program.id;
        if      (active_id == shader_color.id)          resolved_shader = &shader_color;
        else if (active_id == shader_texture.id)        resolved_shader = &shader_texture;
        else if (active_id == shader_color_lights.id)   resolved_shader = &shader_color_lights;
        else if (active_id == shader_texture_lights.id) resolved_shader = &shader_texture_lights;

        // ES2: draw each shape individually with its own model matrix uniform
        // ES2: no UBO chunking needed since each shape gets its own glUniformMatrix4fv call
        for (size_t i = 0; i < shapes_to_render.size(); ++i) {
            const auto* s = shapes_to_render[i];

            // ES2: set model matrix uniform for this shape using resolved shader uniforms
            if (resolved_shader != nullptr && uniform_available(resolved_shader->uniforms.u_model_matrix.id)) {
                glUniformMatrix4fv(resolved_shader->uniforms.u_model_matrix.id, 1, GL_FALSE, glm::value_ptr(s->model_matrix));
            }

            // ES2: handle lighting state changes
            if (s->light_enabled) {
                const bool lighting_changed = !frame_state_cache.last_lighting_state_valid ||
                                              memcmp(&s->lighting, &frame_state_cache.last_lighting_state, sizeof(LightingState)) != 0;
                if (lighting_changed) {
                    if (s->texture_id == TEXTURE_NONE) {
                        set_light_uniforms(shader_color_lights.uniforms, s->lighting);
                    } else {
                        set_light_uniforms(shader_texture_lights.uniforms, s->lighting);
                    }
                    frame_state_cache.last_lighting_state       = s->lighting;
                    frame_state_cache.last_lighting_state_valid = true;
                }
            }

            // ES2: draw this shape's vertices directly
            const auto&    v = s->vertices;
            const size_t   m = (v.size() / 3) * 3;
            if (m > 0) {
                ES2_draw_vertex_buffer(GL_TRIANGLES, static_cast<uint32_t>(m), v.data());
            }
        }
    }

    // ES2: render line shader batch -- draw shapes one-by-one (no UBO batching)
    void UShapeRendererOpenGL_ES_2_0::render_line_shader_batch(const std::vector<UShape>& line_shape_batch) {
        if (line_shape_batch.empty()) {
            return;
        }

        /* resize VBO once per batch */
        uint32_t batch_max_vertices = 0;
        for (size_t i = 0; i < line_shape_batch.size(); i++) {
            const auto& s = line_shape_batch[i];
            if (s.vertices.size() > batch_max_vertices) {
                batch_max_vertices = s.vertices.size();
            }
        }
        if (batch_max_vertices > frame_state_cache.cached_max_vertices_per_draw) {
            frame_state_cache.cached_max_vertices_per_draw = batch_max_vertices;
            frame_state_cache.cached_require_buffer_resize = true;
        }

        // ES2: draw each line shape individually with its own model matrix uniform
        for (size_t i = 0; i < line_shape_batch.size(); ++i) {
            const auto& s = line_shape_batch[i];

            // ES2: set model matrix uniform for this shape
            if (uniform_available(shader_line.uniforms.u_model_matrix.id)) {
                glUniformMatrix4fv(shader_line.uniforms.u_model_matrix.id, 1, GL_FALSE, glm::value_ptr(s.model_matrix));
            }

            const auto&  v = s.vertices;
            const size_t m = (v.size() / 3) * 3;
            if (m > 0) {
                ES2_draw_vertex_buffer(GL_TRIANGLES, static_cast<uint32_t>(m), v.data());
            }
        }
    }

    // ES2: draw vertex buffer -- equivalent to OGL3_draw_vertex_buffer but with manual attribute binding
    void UShapeRendererOpenGL_ES_2_0::ES2_draw_vertex_buffer(const uint32_t opengl_shape_mode, const uint32_t vertex_count, const Vertex* vertex_data) {
        /* adapt buffer size if necessary */
        if (vertex_count > frame_state_cache.cached_max_vertices_per_draw) {
            frame_state_cache.cached_max_vertices_per_draw = vertex_count;
            frame_state_cache.cached_require_buffer_resize = true;
        }

        // ES2: bind VBO and set vertex attributes manually (no VAO)
        glBindBuffer(GL_ARRAY_BUFFER, vbo);

        if (frame_state_cache.cached_require_buffer_resize) {
            frame_state_cache.cached_require_buffer_resize = false;
            glBufferData(GL_ARRAY_BUFFER,
                         static_cast<GLsizeiptr>(frame_state_cache.cached_max_vertices_per_draw * sizeof(Vertex)),
                         nullptr,
                         GL_DYNAMIC_DRAW);
        }
        glBufferSubData(GL_ARRAY_BUFFER,
                        0,
                        static_cast<GLsizeiptr>(vertex_count * sizeof(Vertex)),
                        vertex_data);

        // ES2: re-bind vertex attributes after buffer data upload
        // ES2: position
        glEnableVertexAttribArray(Vertex::ATTRIBUTE_LOCATION_POSITION);
        glVertexAttribPointer(Vertex::ATTRIBUTE_LOCATION_POSITION,
                              Vertex::ATTRIBUTE_SIZE_POSITION,
                              GL_FLOAT, GL_FALSE, sizeof(Vertex),
                              reinterpret_cast<void*>(offsetof(Vertex, position)));
        // ES2: normal
        glEnableVertexAttribArray(Vertex::ATTRIBUTE_LOCATION_NORMAL);
        glVertexAttribPointer(Vertex::ATTRIBUTE_LOCATION_NORMAL,
                              Vertex::ATTRIBUTE_SIZE_NORMAL,
                              GL_FLOAT, GL_FALSE, sizeof(Vertex),
                              reinterpret_cast<void*>(offsetof(Vertex, normal)));
        // ES2: color
        glEnableVertexAttribArray(Vertex::ATTRIBUTE_LOCATION_COLOR);
        glVertexAttribPointer(Vertex::ATTRIBUTE_LOCATION_COLOR,
                              Vertex::ATTRIBUTE_SIZE_COLOR,
                              GL_FLOAT, GL_FALSE, sizeof(Vertex),
                              reinterpret_cast<void*>(offsetof(Vertex, color)));
        // ES2: tex_coord
        glEnableVertexAttribArray(Vertex::ATTRIBUTE_LOCATION_TEXCOORD);
        glVertexAttribPointer(Vertex::ATTRIBUTE_LOCATION_TEXCOORD,
                              Vertex::ATTRIBUTE_SIZE_TEXCOORD,
                              GL_FLOAT, GL_FALSE, sizeof(Vertex),
                              reinterpret_cast<void*>(offsetof(Vertex, tex_coord)));

        glDrawArrays(opengl_shape_mode, 0, static_cast<GLsizei>(vertex_count));

        frame_state_cache.draw_calls_per_frame++;
    }

    void UShapeRendererOpenGL_ES_2_0::draw_vertex_buffer(const UShape& shape) {
        if (shape.draw_as != INHERIT) {
            // TODO handle `draw_as` properly
        }
        const uint32_t opengl_shape_mode = PGraphicsOpenGL::OGL_get_draw_mode(shape.draw_as == INHERIT ? shape.mode : shape.draw_as);
        const uint32_t vertex_count      = shape.vertices.size();
        const Vertex*  vertex_data       = shape.vertices.data();
        ES2_draw_vertex_buffer(opengl_shape_mode, vertex_count, vertex_data);
    }

    void UShapeRendererOpenGL_ES_2_0::render_shape(const UShape& shape) {
        if (graphics == nullptr) { return; }

        const bool has_custom_shader        = shape.shader != nullptr;
        const bool has_custom_vertex_buffer = shape.vertex_buffer != nullptr;

        if (shape.mode == TRIANGLES ||
            shape.mode == TRIANGLE_STRIP ||
            shape.mode == TRIANGLE_FAN) {
            /* filled shapes */
        } else if (shape.mode == POINTS ||
                   shape.mode == LINES ||
                   shape.mode == LINE_STRIP ||
                   shape.mode == LINE_LOOP) {
            OGL_set_point_size_and_line_width(shape);
        } else {
            if (!has_custom_vertex_buffer) {
                warning_in_function_once("shape mode not supported at this point ... this should never happen ... undefined behavior: ", shape.mode);
            }
        }
        /* transparency: handle transparency state changes */
        const bool desired_transparent_state = has_custom_vertex_buffer ? shape.vertex_buffer->get_transparent() : shape.transparent;
        if (desired_transparent_state) {
            if (!frame_state_cache.cached_transparent_shape_enabled) {
                frame_state_cache.cached_transparent_shape_enabled = true;
                if (graphics->hint_force_enable_depth_test) {
                    enable_depth_testing();
                } else {
                    disable_depth_testing();
                }
                disable_depth_buffer_writing();
                OGL_enable_blending();
            }
        } else {
            if (frame_state_cache.cached_transparent_shape_enabled) {
                frame_state_cache.cached_transparent_shape_enabled = false;
                if (graphics->hint_force_enable_depth_test) {
                    enable_depth_testing();
                } else {
                    disable_depth_testing();
                }
                enable_depth_buffer_writing();
                OGL_disable_blending();
            }
        }
        /* shader: switch shader program ( if necessary ) */
        if (has_custom_shader) {
            const auto required_shader_program = ShaderProgram{.id = shape.shader->get_program_id()};
            const bool changed_shader_program  = use_shader_program_cached(required_shader_program);
            shape.shader->update_uniforms(shape.model_matrix, graphics->view_matrix, graphics->projection_matrix, 0);
            if (changed_shader_program) {
                // TODO this state is useless unless we can also confirm that matrices haven't changed
            }
            if (shape.light_enabled) {
                warning_in_function_once("custom_shader: lighting currently not supported");
            }
        } else {
            ShaderProgram required_shader_program;
            if (is_line_type(shape) && graphics->get_stroke_render_mode() == STROKE_RENDER_MODE_LINE_SHADER) {
                required_shader_program           = shader_line;
                const bool changed_shader_program = use_shader_program_cached(required_shader_program);
                if (changed_shader_program) {
                    update_line_shader_uniforms(graphics->view_matrix, graphics->projection_matrix);
                }
            } else {
                required_shader_program           = shape.light_enabled ? (shape.texture_id == TEXTURE_NONE ? shader_color_lights : shader_texture_lights) : (shape.texture_id == TEXTURE_NONE ? shader_color : shader_texture);
                const bool changed_shader_program = use_shader_program_cached(required_shader_program);
                if (changed_shader_program) {}
            }
            // ES2: always set model matrix uniform individually (no UBO)
            set_uniform_model_matrix(shape, required_shader_program);
        }
        /* set lights for this shape ( if enabled ) */
        if (shape.light_enabled) {
            if (!has_custom_shader) {
                if (shape.texture_id == TEXTURE_NONE) {
                    set_light_uniforms(shader_color_lights.uniforms, shape.lighting);
                } else {
                    set_light_uniforms(shader_texture_lights.uniforms, shape.lighting);
                }
            } else {
                warning_in_function_once("custom_shader: lighting currently not supported");
            }
        }
        /* handle texture changes */
        if (shape.texture_id != frame_state_cache.cached_texture_id) {
            frame_state_cache.cached_texture_id = shape.texture_id;
            if (frame_state_cache.cached_texture_id != TEXTURE_NONE) {
                PGraphicsOpenGL::OGL_bind_texture(frame_state_cache.cached_texture_id);
            }
        }

        /* handle vertex buffer binding + drawing */
        if (has_custom_vertex_buffer) {
            // ES2: no VAO to unbind/rebind -- just draw the custom vertex buffer
            shape.vertex_buffer->draw();
        } else {
            OGL_set_point_size_and_line_width(shape);
            // ES2: no VAO -- attributes are already bound, just draw
            draw_vertex_buffer(shape);
        }
    }
} // namespace umfeld

#endif // DISABLE_OPENGL
