/*
 * Vertex Tests
 */

#include "../TestHarness.h"
#include "Vertex.h"

TEST(Vertex, DefaultConstruction) {
    umfeld::Vertex v;
    CHECK_EQ(v.position.x, 0.0f);
    CHECK_EQ(v.position.y, 0.0f);
    CHECK_EQ(v.position.z, 0.0f);
    CHECK_EQ(v.color.r, 1.0f);
    CHECK_EQ(v.color.g, 1.0f);
    CHECK_EQ(v.color.b, 1.0f);
    CHECK_EQ(v.color.a, 1.0f);
}

TEST(Vertex, PositionConstruction) {
    umfeld::Vertex v(glm::vec3(1.0f, 2.0f, 3.0f));
    CHECK_EQ(v.position.x, 1.0f);
    CHECK_EQ(v.position.y, 2.0f);
    CHECK_EQ(v.position.z, 3.0f);
}

TEST(Vertex, FullConstruction) {
    umfeld::Vertex v(glm::vec3(1.0f, 2.0f, 3.0f), 
                     glm::vec4(1.0f, 0.0f, 0.0f, 1.0f),
                     glm::vec3(0.5f, 0.5f, 0.0f));
    CHECK_EQ(v.position.x, 1.0f);
    CHECK_EQ(v.tex_coord.x, 0.5f);
    CHECK_EQ(v.color.r, 1.0f);
    CHECK_EQ(v.color.g, 0.0f);
}

TEST(Vertex, DefaultNormal) {
    umfeld::Vertex v;
    CHECK_EQ(v.normal.x, 0.0f);
    CHECK_EQ(v.normal.y, 0.0f);
    CHECK_EQ(v.normal.z, 0.0f);
}

TEST(Vertex, CopyConstruction) {
    umfeld::Vertex v1(glm::vec3(1.0f, 2.0f, 3.0f));
    umfeld::Vertex v2(v1);
    CHECK_EQ(v2.position.x, v1.position.x);
    CHECK_EQ(v2.position.y, v1.position.y);
    CHECK_EQ(v2.position.z, v1.position.z);
}

TEST(Vertex, Assignment) {
    umfeld::Vertex v1(glm::vec3(1.0f, 2.0f, 3.0f));
    umfeld::Vertex v2;
    v2 = v1;
    CHECK_EQ(v2.position.x, v1.position.x);
    CHECK_EQ(v2.position.y, v1.position.y);
    CHECK_EQ(v2.position.z, v1.position.z);
}

TEST(Vertex, Size) {
    CHECK_EQ(sizeof(umfeld::Vertex), 64u);
}
