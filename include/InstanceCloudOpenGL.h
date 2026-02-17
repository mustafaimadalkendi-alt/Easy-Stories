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

#include "Umfeld.h"
#include "PShader.h"
#include "PGraphicsOpenGL.h"

// TODO update base mesh

namespace umfeld {
    class InstanceCloudOpenGL {
        struct Instance {
            float position[3];
            float scale[3];    // XYZ scale
            float rotation[3]; // XYZ Euler rotation (radians)
            float color[4];    // normalized RGBA
        };

    public:
        bool use_texture;

        struct InstanceVertex {
            glm::vec3 position;
            glm::vec3 normal;
            glm::vec2 tex_coord;
        };

        InstanceCloudOpenGL()
            : use_texture(false),
              instance_shader(nullptr),
              program(0),
              locProjection(0),
              locView(0),
              locModel(0),
              locUseTexture(0),
              locTexture(0),
              vao(0),
              base_mesh_VBO(0),
              instances_VBO(0),
              num_instances_gpu(0),
              instance_num_vertices(0),
              initialized(false) {}

        ~InstanceCloudOpenGL() {
            glDeleteBuffers(1, &base_mesh_VBO);
            glDeleteBuffers(1, &instances_VBO);
            glDeleteVertexArrays(1, &vao);
            delete instance_shader;
        }

        void init(PGraphics* g, const std::vector<InstanceVertex>& base_mesh_vertices, const size_t num_instances = 100000, const bool create_instances = true) {
            if (g == nullptr) { return; }

            instance_shader = g->loadShader(shader_source_instance.get_vertex_source(),
                                            shader_source_instance.get_fragment_source(),
                                            shader_source_instance.get_geometry_source());

            if (instance_shader == nullptr) {
                error_in_function("failed to load instance shader.");
                return;
            }

            instances_buffer.reserve(num_instances);
            if (create_instances) {
                for (size_t i = 0; i < num_instances; i++) {
                    Instance data{
                        .position = {0.0f, 0.0f, 0.0f},
                        .scale    = {1.0f, 1.0f, 1.0f},
                        .rotation = {0.0f, 0.0f, 0.0f},
                        .color    = {1.0f, 1.0f, 1.0f, 1.0f}};
                    instances_buffer.push_back(data);
                }
            }

            create_vbo(base_mesh_vertices);
            this->instance_num_vertices = base_mesh_vertices.size();
            sync_instances_data();

            g->pushShader();
            g->shader(instance_shader);
            program       = instance_shader->get_program_id();
            locProjection = glGetUniformLocation(program, "u_projection_matrix");
            locView       = glGetUniformLocation(program, "u_view_matrix");
            locModel      = glGetUniformLocation(program, "u_model_matrix");
            locUseTexture = glGetUniformLocation(program, "u_use_texture");
            locTexture    = glGetUniformLocation(program, "u_texture_unit");
            g->popShader();

            initialized = true;
        }

        void draw(PGraphics* g, const bool enable_depth_testing = false) const {
            if (g == nullptr) { return; }
            if (!initialized) {
                warning_in_function("instance cloud not properly initialized, call init() before draw().");
                return;
            }

            GLboolean previous_depth_write;
            GLboolean previous_depth_test;
            if (enable_depth_testing) {
                glGetBooleanv(GL_DEPTH_WRITEMASK, &previous_depth_write);
                glGetBooleanv(GL_DEPTH_TEST, &previous_depth_test);
                if (!previous_depth_write) { PGraphicsOpenGL::OGL_enable_depth_buffer_writing(); }
                if (!previous_depth_test) { PGraphicsOpenGL::OGL_enable_depth_testing(); }
            }

            g->pushShader();
            g->shader(instance_shader);

            glUniformMatrix4fv(locProjection, 1, GL_FALSE, glm::value_ptr(g->projection_matrix));
            glUniformMatrix4fv(locView, 1, GL_FALSE, glm::value_ptr(g->view_matrix));
            glUniformMatrix4fv(locModel, 1, GL_FALSE, glm::value_ptr(g->model_matrix));
            glUniform1i(locUseTexture, use_texture ? 1 : 0);
            glUniform1i(locTexture, 0);

            glBindVertexArray(vao);
            glDrawArraysInstanced(
                GL_TRIANGLE_STRIP,
                0,                                            // first vertex
                static_cast<GLsizei>(instance_num_vertices),  // number of vertices in the base mesh
                static_cast<GLsizei>(instances_buffer.size()) // number of instances
            );
            glBindVertexArray(0);

            g->popShader();

            if (enable_depth_testing) {
                if (!previous_depth_write) { PGraphicsOpenGL::OGL_disable_depth_buffer_writing(); }
                if (!previous_depth_test) { PGraphicsOpenGL::OGL_disable_depth_testing(); }
            }
        }

        size_t get_num_instances() const {
            return instances_buffer.size();
        }

        void add(const Instance& instance, const bool update_gpu = true) {
            instances_buffer.push_back(instance);
            if (update_gpu) {
                sync_instances_data();
            }
        }

        void add(const std::vector<Instance>& new_instances, const bool update_gpu = true) {
            instances_buffer.insert(instances_buffer.end(), new_instances.begin(), new_instances.end());
            if (update_gpu) {
                sync_instances_data();
            }
        }

        void clear(const bool update_gpu = true) {
            instances_buffer.clear();
            if (update_gpu) {
                sync_instances_data();
            }
        }

        void update() {
            glBindBuffer(GL_ARRAY_BUFFER, instances_VBO);
            if (instances_buffer.size() == num_instances_gpu) {
                glBufferSubData(GL_ARRAY_BUFFER,
                                0,
                                static_cast<GLsizei>(instances_buffer.size() * sizeof(Instance)),
                                instances_buffer.data());
            } else {
                sync_instances_data();
            }
        }

        void resize(const size_t new_size) {
            instances_buffer.resize(new_size);
            sync_instances_data();
        }

        std::vector<Instance>& instances() {
            return instances_buffer;
        }

    private:
        PShader*              instance_shader;
        uint32_t              program;
        GLint                 locProjection;
        GLint                 locView;
        GLint                 locModel;
        GLint                 locUseTexture;
        GLint                 locTexture;
        GLuint                vao;
        GLuint                base_mesh_VBO;
        GLuint                instances_VBO;
        std::vector<Instance> instances_buffer;
        size_t                num_instances_gpu;
        size_t                instance_num_vertices;
        bool                  initialized;

        void sync_instances_data() {
            glBindBuffer(GL_ARRAY_BUFFER, instances_VBO);
            glBufferData(
                GL_ARRAY_BUFFER,
                static_cast<GLsizeiptr>(instances_buffer.size() * sizeof(Instance)),
                instances_buffer.data(),
                GL_DYNAMIC_DRAW);
            num_instances_gpu = instances_buffer.size();
        }

        void create_vbo(const std::vector<InstanceVertex>& base_mesh_vertices) {
            glGenVertexArrays(1, &vao);
            glBindVertexArray(vao);

            //
            // --- Base Mesh VBO (positions, normals, tex coords) ---
            //
            glGenBuffers(1, &base_mesh_VBO);
            glBindBuffer(GL_ARRAY_BUFFER, base_mesh_VBO);
            glBufferData(GL_ARRAY_BUFFER,
                         sizeof(InstanceVertex) * base_mesh_vertices.size(),
                         base_mesh_vertices.data(),
                         GL_STATIC_DRAW);

            // location 0 → vec3 a_vertex (positions)
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(
                0, // location
                3, // vec3
                GL_FLOAT,
                GL_FALSE,
                sizeof(InstanceVertex),
                reinterpret_cast<void*>(offsetof(InstanceVertex, position)));

            // location 1 → vec3 a_normal (normals)
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(
                1, // location
                3, // vec3
                GL_FLOAT,
                GL_FALSE,
                sizeof(InstanceVertex),
                reinterpret_cast<void*>(offsetof(InstanceVertex, normal)));

            // location 2 → vec2 a_tex_coord (texture coordinates)
            glEnableVertexAttribArray(2);
            glVertexAttribPointer(
                2, // location
                2, // vec2
                GL_FLOAT,
                GL_FALSE,
                sizeof(InstanceVertex),
                reinterpret_cast<void*>(offsetof(InstanceVertex, tex_coord)));

            //
            // --- Per-Instance VBO (position, scale, rotation, color) ---
            //
            glGenBuffers(1, &instances_VBO);
            glBindBuffer(GL_ARRAY_BUFFER, instances_VBO);
            glBufferData(GL_ARRAY_BUFFER,
                         0, // no data yet
                         nullptr,
                         GL_DYNAMIC_DRAW);

            // location 3 → vec3 a_position
            glEnableVertexAttribArray(3);
            glVertexAttribPointer(
                3,
                3,
                GL_FLOAT,
                GL_FALSE,
                sizeof(Instance),
                reinterpret_cast<void*>(offsetof(Instance, position)));
            glVertexAttribDivisor(3, 1);

            // location 4 → vec3 a_scale
            glEnableVertexAttribArray(4);
            glVertexAttribPointer(
                4,
                3,
                GL_FLOAT,
                GL_FALSE,
                sizeof(Instance),
                reinterpret_cast<void*>(offsetof(Instance, scale)));
            glVertexAttribDivisor(4, 1);

            // location 5 → vec3 a_rotation (Euler XYZ)
            glEnableVertexAttribArray(5);
            glVertexAttribPointer(
                5,
                3,
                GL_FLOAT,
                GL_FALSE,
                sizeof(Instance),
                reinterpret_cast<void*>(offsetof(Instance, rotation)));
            glVertexAttribDivisor(5, 1);

            // location 6 → vec4 a_color
            glEnableVertexAttribArray(6);
            glVertexAttribPointer(
                6,
                4,
                GL_FLOAT,
                GL_FALSE,
                sizeof(Instance),
                reinterpret_cast<void*>(offsetof(Instance, color)));
            glVertexAttribDivisor(6, 1);

            glBindVertexArray(0);
        }

        // layout(location = 0) in vec4 a_position;
        // layout(location = 1) in vec4 a_normal;
        // layout(location = 2) in vec4 a_color;
        // layout(location = 3) in vec3 a_tex_coord;
        // layout(location = 4) in uint a_transform_id;
        // layout(location = 5) in uint a_user_data;

        // TODO maybe move to own file?
        ShaderSource shader_source_instance{
            .vertex   = R"(
// Base mesh attributes
layout ( location = 0 ) in vec3 a_vertex;     // base mesh vertex positions
layout ( location = 1 ) in vec3 a_normal;     // base mesh normals
layout ( location = 2 ) in vec2 a_tex_coord;  // base mesh texture coordinates

// Per-instance attributes
layout ( location = 3 ) in vec3 a_position;   // per instance position
layout ( location = 4 ) in vec3 a_scale;      // per instance XYZ scale
layout ( location = 5 ) in vec3 a_rotation;   // per instance XYZ Euler rotation (radians)
layout ( location = 6 ) in vec4 a_color;      // per instance color

uniform mat4 u_model_matrix;
uniform mat4 u_projection_matrix;
uniform mat4 u_view_matrix;

out vec4 vColor;
out vec2 vTexCoord;
out vec3 vNormal;
out vec3 vWorldPos;

mat4 rotationX(float angle) {
    float s = sin(angle);
    float c = cos(angle);
    return mat4(
        1.0, 0.0, 0.0, 0.0,
        0.0, c,   s,   0.0,
        0.0, -s,  c,   0.0,
        0.0, 0.0, 0.0, 1.0
    );
}

mat4 rotationY(float angle) {
    float s = sin(angle);
    float c = cos(angle);
    return mat4(
        c,   0.0, -s,  0.0,
        0.0, 1.0, 0.0, 0.0,
        s,   0.0, c,   0.0,
        0.0, 0.0, 0.0, 1.0
    );
}

mat4 rotationZ(float angle) {
    float s = sin(angle);
    float c = cos(angle);
    return mat4(
        c,   s,   0.0, 0.0,
        -s,  c,   0.0, 0.0,
        0.0, 0.0, 1.0, 0.0,
        0.0, 0.0, 0.0, 1.0
    );
}

void main() {
    // Build instance transform matrix: Scale -> RotateX -> RotateY -> RotateZ -> Translate
    mat4 scaleMatrix = mat4(
        a_scale.x, 0.0,       0.0,       0.0,
        0.0,       a_scale.y, 0.0,       0.0,
        0.0,       0.0,       a_scale.z, 0.0,
        0.0,       0.0,       0.0,       1.0
    );

    mat4 rotMatrix = rotationZ(a_rotation.z) * rotationY(a_rotation.y) * rotationX(a_rotation.x);

    mat4 translateMatrix = mat4(
        1.0, 0.0, 0.0, 0.0,
        0.0, 1.0, 0.0, 0.0,
        0.0, 0.0, 1.0, 0.0,
        a_position.x, a_position.y, a_position.z, 1.0
    );

    mat4 instanceMatrix = translateMatrix * rotMatrix * scaleMatrix;
    mat4 modelInstanceMatrix = u_model_matrix * instanceMatrix;

    vec4 worldPos = modelInstanceMatrix * vec4(a_vertex, 1.0);
    vec4 viewPos = u_view_matrix * worldPos;

    gl_Position = u_projection_matrix * viewPos;

    // Transform normal (use inverse transpose for non-uniform scaling)
    mat3 normalMatrix = transpose(inverse(mat3(modelInstanceMatrix)));
    vNormal = normalize(normalMatrix * a_normal);
    vWorldPos = worldPos.xyz;

    vTexCoord = a_tex_coord;
    vColor = a_color;
}
        )",
            .fragment = R"(
in vec4 vColor;
in vec2 vTexCoord;
in vec3 vNormal;
in vec3 vWorldPos;

out vec4 FragColor;

uniform sampler2D u_texture_unit;

uniform bool u_use_texture;

void main() {
    vec4 tex = vec4(1.0);

    if ( u_use_texture ) {
        tex = texture(u_texture_unit, vTexCoord);
    }

    FragColor = vColor * tex;
}
        )"};
    };
} // namespace umfeld