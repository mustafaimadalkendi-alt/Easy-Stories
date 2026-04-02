/*
 * UShape Tests
 */

#include "../TestHarness.h"
#include "UShape.h"

TEST(UShape, DefaultConstruction) {
    umfeld::UShape shape;
    CHECK_EQ(shape.vertices.size(), 0u);
    CHECK_EQ(shape.mode, umfeld::POLYGON);
    CHECK(shape.filled);
}

TEST(UShape, AddVertex) {
    umfeld::UShape shape;
    shape.vertices.push_back(umfeld::Vertex(glm::vec3(0.0f, 0.0f, 0.0f)));
    shape.vertices.push_back(umfeld::Vertex(glm::vec3(1.0f, 0.0f, 0.0f)));
    CHECK_EQ(shape.vertices.size(), 2u);
}

TEST(UShape, ShapeModes) {
    umfeld::UShape shape;
    shape.mode = umfeld::TRIANGLES;
    CHECK_EQ(shape.mode, umfeld::TRIANGLES);
    
    shape.mode = umfeld::LINES;
    CHECK_EQ(shape.mode, umfeld::LINES);
    
    shape.mode = umfeld::TRIANGLE_FAN;
    CHECK_EQ(shape.mode, umfeld::TRIANGLE_FAN);
}

TEST(UShape, FilledState) {
    umfeld::UShape shape;
    CHECK(shape.filled);
    shape.filled = false;
    CHECK_FALSE(shape.filled);
}

TEST(UShape, ClosedShape) {
    umfeld::UShape shape;
    CHECK_FALSE(shape.closed);
    shape.closed = true;
    CHECK(shape.closed);
}

TEST(UShape, TextureCoords) {
    umfeld::UShape shape;
    shape.vertices.push_back(umfeld::Vertex(glm::vec3(0.0f, 0.0f, 0.0f)));
    shape.vertices.push_back(umfeld::Vertex(glm::vec3(1.0f, 0.0f, 0.0f)));
    CHECK_EQ(shape.vertices[0].tex_coord.x, 0.0f);
    CHECK_EQ(shape.vertices[1].tex_coord.x, 0.0f);
}

TEST(UShape, VertexColors) {
    umfeld::UShape shape;
    shape.vertices.push_back(umfeld::Vertex(glm::vec3(0.0f, 0.0f, 0.0f), glm::vec4(1.0f, 0.0f, 0.0f, 1.0f)));
    shape.vertices.push_back(umfeld::Vertex(glm::vec3(1.0f, 0.0f, 0.0f), glm::vec4(0.0f, 1.0f, 0.0f, 1.0f)));
    CHECK_EQ(shape.vertices[0].color.r, 1.0f);
    CHECK_EQ(shape.vertices[1].color.g, 1.0f);
}

TEST(UShape, TextureId) {
    umfeld::UShape shape;
    CHECK_EQ(shape.texture_id, umfeld::TEXTURE_NONE);
    shape.texture_id = 5;
    CHECK_EQ(shape.texture_id, 5);
}
