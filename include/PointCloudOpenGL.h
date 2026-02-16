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

namespace umfeld {
    class PointCloudOpenGL {
        struct Point {
            float position[3];
            float size;
            float color[4];   // normalized RGBA
            float rotation_z; // screen-aligned rotation
        };

    public:
        bool use_texture;
        bool circular;

        PointCloudOpenGL()
            : use_texture(true),
              circular(true),
              point_shader(nullptr),
              program(0),
              locProjection(0),
              locView(0),
              locModel(0),
              locUseTexture(0),
              locCircular(0),
              locTexture(0),
              vao(0),
              quad_VBO(0),
              instance_VBO(0),
              initialized(false) {}

        ~PointCloudOpenGL() {
            glDeleteBuffers(1, &quad_VBO);
            glDeleteBuffers(1, &instance_VBO);
            glDeleteVertexArrays(1, &vao);
            delete point_shader;
        }

        static void disable_depth_buffer_writing() {
            PGraphicsOpenGL::OGL_disable_depth_buffer_writing();
        }

        void init(PGraphics* g, const size_t num_points = 100000, const bool create_points = true) {
            if (g == nullptr) { return; }

            point_shader = g->loadShader(shader_source_point.get_vertex_source(),
                                         shader_source_point.get_fragment_source(),
                                         shader_source_point.get_geometry_source());

            if (point_shader == nullptr) {
                error_in_function("failed to load point shader, cannot initialize point cloud.");
                return;
            }

            point_instances.reserve(num_points);
            if (create_points) {
                for (size_t i = 0; i < num_points; i++) {
                    Point data{
                        .position = {0.0f, 0.0f, 0.0f},
                        .size     = 1.0f,
                        .color    = {1.0f, 1.0f, 1.0f, 1.0f}};
                    point_instances.push_back(data);
                }
            }

            create_vbo();
            glBindBuffer(GL_ARRAY_BUFFER, instance_VBO);
            glBufferData(
                GL_ARRAY_BUFFER,
                static_cast<GLsizeiptr>(point_instances.size() * sizeof(Point)),
                point_instances.data(),
                GL_DYNAMIC_DRAW);

            g->shader(point_shader);
            program       = point_shader->get_program_id();
            locProjection = glGetUniformLocation(program, "u_projection_matrix");
            locView       = glGetUniformLocation(program, "u_view_matrix");
            locModel      = glGetUniformLocation(program, "u_model_matrix");
            locUseTexture = glGetUniformLocation(program, "u_use_texture");
            locCircular   = glGetUniformLocation(program, "u_circular");
            locTexture    = glGetUniformLocation(program, "u_texture_unit");
            // TODO reset to previous shader

            initialized = true;
        }

        void draw(PGraphics* g, const bool enable_depth_testing = false) const {
            if (g == nullptr) { return; }
            if (!initialized) {
                warning_in_function("point cloud not properly initialized, call init() before draw().");
                return;
            }

            GLboolean previous_depth_mask;
            GLboolean previous_depth_writing;
            if (enable_depth_testing) {
                glGetBooleanv(GL_DEPTH_WRITEMASK, &previous_depth_mask);
                glGetBooleanv(GL_DEPTH_TEST, &previous_depth_writing);
                if (!previous_depth_mask) { PGraphicsOpenGL::OGL_enable_depth_buffer_writing(); }
                if (!previous_depth_writing) { PGraphicsOpenGL::OGL_enable_depth_testing(); }
            }

            g->pushShader();
            g->shader(point_shader);

            glUniformMatrix4fv(locProjection, 1, GL_FALSE, glm::value_ptr(g->projection_matrix));
            glUniformMatrix4fv(locView, 1, GL_FALSE, glm::value_ptr(g->view_matrix));
            glUniformMatrix4fv(locModel, 1, GL_FALSE, glm::value_ptr(g->model_matrix));
            glUniform1i(locUseTexture, use_texture ? 1 : 0);
            glUniform1i(locCircular, circular ? 1 : 0);
            glUniform1i(locTexture, 0);

            glBindVertexArray(vao);
            glDrawArraysInstanced(
                GL_TRIANGLE_STRIP,
                0,                                           // first vertex
                4,                                           // quad has 4 vertices
                static_cast<GLsizei>(point_instances.size()) // number of instances
            );
            glBindVertexArray(0);

            g->popShader();

            if (enable_depth_testing) {
                if (!previous_depth_mask) { PGraphicsOpenGL::OGL_disable_depth_buffer_writing(); }
                if (!previous_depth_writing) { PGraphicsOpenGL::OGL_disable_depth_buffer_writing(); }
            }
        }

        size_t get_num_points() const {
            return point_instances.size();
        }

        void add(const Point& point, const bool update_gpu = true) {
            point_instances.push_back(point);
            if (update_gpu) {
                glBindBuffer(GL_ARRAY_BUFFER, instance_VBO);
                glBufferData(GL_ARRAY_BUFFER,
                             static_cast<GLsizeiptr>(point_instances.size() * sizeof(Point)),
                             point_instances.data(),
                             GL_DYNAMIC_DRAW);
            }
        }

        void add(const std::vector<Point>& new_points, const bool update_gpu = true) {
            point_instances.insert(point_instances.end(), new_points.begin(), new_points.end());
            if (update_gpu) {
                glBindBuffer(GL_ARRAY_BUFFER, instance_VBO);
                glBufferData(GL_ARRAY_BUFFER,
                             static_cast<GLsizeiptr>(point_instances.size() * sizeof(Point)),
                             point_instances.data(),
                             GL_DYNAMIC_DRAW);
            }
        }

        void clear(const bool update_gpu = true) {
            point_instances.clear();
            if (update_gpu) {
                glBindBuffer(GL_ARRAY_BUFFER, instance_VBO);
                glBufferData(GL_ARRAY_BUFFER, 0, nullptr, GL_DYNAMIC_DRAW);
            }
        }

        void update() const {
            // update GPU buffer
            glBindBuffer(GL_ARRAY_BUFFER, instance_VBO);
            glBufferSubData(GL_ARRAY_BUFFER,
                            0,
                            static_cast<GLsizei>(point_instances.size() * sizeof(Point)),
                            point_instances.data());
        }

        void resize(const size_t new_size) {
            point_instances.resize(new_size);
            glBindBuffer(GL_ARRAY_BUFFER, instance_VBO);
            glBufferData(GL_ARRAY_BUFFER,
                         static_cast<GLsizeiptr>(point_instances.size() * sizeof(Point)),
                         point_instances.data(),
                         GL_DYNAMIC_DRAW);
        }

        std::vector<Point>& points() {
            return point_instances;
        }

    private:
        float quad_vertices[8] = {
            -0.5f, -0.5f,
            0.5f, -0.5f,
            -0.5f, 0.5f,
            0.5f, 0.5f};

        PShader*           point_shader;
        uint32_t           program;
        GLint              locProjection;
        GLint              locView;
        GLint              locModel;
        GLint              locUseTexture;
        GLint              locCircular;
        GLint              locTexture;
        GLuint             vao;
        GLuint             quad_VBO;
        GLuint             instance_VBO;
        std::vector<Point> point_instances;
        bool               initialized;

        void create_vbo() {
            glGenVertexArrays(1, &vao);
            glBindVertexArray(vao);

            //
            // --- Static Quad VBO ---
            //
            glGenBuffers(1, &quad_VBO);
            glBindBuffer(GL_ARRAY_BUFFER, quad_VBO);
            glBufferData(GL_ARRAY_BUFFER,
                         sizeof(quad_vertices),
                         quad_vertices,
                         GL_STATIC_DRAW);

            // location 0 → vec2 a_quad
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(
                0, // location
                2, // vec2
                GL_FLOAT,
                GL_FALSE,
                2 * sizeof(float),
                static_cast<void*>(nullptr));

            //
            // --- Instance VBO ---
            //
            glGenBuffers(1, &instance_VBO);
            glBindBuffer(GL_ARRAY_BUFFER, instance_VBO);
            glBufferData(GL_ARRAY_BUFFER,
                         0, // no data yet
                         nullptr,
                         GL_DYNAMIC_DRAW);

            // location 1 → vec3 position
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(
                1,
                3,
                GL_FLOAT,
                GL_FALSE,
                sizeof(Point),
                reinterpret_cast<void*>(offsetof(Point, position)));
            glVertexAttribDivisor(1, 1);

            // location 2 → float size
            glEnableVertexAttribArray(2);
            glVertexAttribPointer(
                2,
                1,
                GL_FLOAT,
                GL_FALSE,
                sizeof(Point),
                reinterpret_cast<void*>(offsetof(Point, size)));
            glVertexAttribDivisor(2, 1);

            // location 3 → vec4 color
            glEnableVertexAttribArray(3);
            glVertexAttribPointer(
                3,
                4,
                GL_FLOAT,
                GL_FALSE,
                sizeof(Point),
                reinterpret_cast<void*>(offsetof(Point, color)));
            glVertexAttribDivisor(3, 1);

            // location 4 → float rotation_z
            glEnableVertexAttribArray(4);
            glVertexAttribPointer(
                4,
                1,
                GL_FLOAT,
                GL_FALSE,
                sizeof(Point),
                reinterpret_cast<void*>(offsetof(Point, rotation_z)));
            glVertexAttribDivisor(4, 1);

            glBindVertexArray(0);
        }

        // layout(location = 0) in vec4 a_position;
        // layout(location = 1) in vec4 a_normal;
        // layout(location = 2) in vec4 a_color;
        // layout(location = 3) in vec3 a_tex_coord;
        // layout(location = 4) in uint a_transform_id;
        // layout(location = 5) in uint a_user_data;

        // TODO maybe move to own file?
        ShaderSource shader_source_point{
            .vertex   = R"(
layout ( location = 0 ) in vec2  a_quad;       // static quad
layout ( location = 1 ) in vec3  a_position;   // per instance
layout ( location = 2 ) in float a_size;       // per instance
layout ( location = 3 ) in vec4  a_color;      // per instance
layout ( location = 4 ) in float a_rotation_z; // per instance Z rotation

uniform mat4 u_model_matrix;
uniform mat4 u_projection_matrix;
uniform mat4 u_view_matrix;

out vec4 vColor;
out vec2 vTexCoord;

// 2D rotation matrix for Z-axis rotation
mat2 rotation2D(float angle) {
    float c = cos(angle);
    float s = sin(angle);
    return mat2(c, -s, s, c);
}

void main() {
    // Apply Z-axis rotation to the quad vertices
    vec2 rotatedQuad = rotation2D(a_rotation_z) * a_quad;
    
    // view space center
    vec4 viewCenter = u_view_matrix * u_model_matrix * vec4(a_position, 1.0);

    // expand rotated quad in view space
    vec2 offset = rotatedQuad * a_size;

    vec4 viewPos = viewCenter + vec4(offset, 0.0, 0.0);

    gl_Position = u_projection_matrix * viewPos;

    vTexCoord = a_quad + 0.5; // map [-0.5,0.5] → [0,1]
    vColor = a_color;
}
        )",
            .fragment = R"(
in vec4 vColor;
in vec2 vTexCoord;

out vec4 FragColor;

uniform sampler2D u_texture_unit;

uniform bool u_use_texture;
uniform bool u_circular;

void main() {
    vec4 tex = vec4(1.0);

    if ( u_circular ) {
        vec2 c = vTexCoord * 2.0 - 1.0;
        float d = length( c );
        if ( d > 1.0 ) {
            discard;
        }
    }

    if ( u_use_texture ) {
        tex = texture(u_texture_unit, vTexCoord);
    }

    FragColor = vColor * tex;
}
        )"};
    };
} // namespace umfeld