/*
 * Triangulator Tests
 */

#include "../TestHarness.h"
#include "Triangulator.h"

TEST(Triangulator, EmptyInput) {
    umfeld::Triangulator triangulator;
    std::vector<umfeld::Vertex> input;
    std::vector<umfeld::Vertex> output = triangulator.triangulate(input);
    CHECK(output.empty());
}

TEST(Triangulator, TriangleOutput) {
    umfeld::Triangulator triangulator;
    std::vector<umfeld::Vertex> input;
    input.push_back(umfeld::Vertex(glm::vec3(0.0f, 0.0f, 0.0f)));
    input.push_back(umfeld::Vertex(glm::vec3(1.0f, 0.0f, 0.0f)));
    input.push_back(umfeld::Vertex(glm::vec3(0.5f, 1.0f, 0.0f)));

    std::vector<umfeld::Vertex> output = triangulator.triangulate(input);
    CHECK(output.size() >= 3u);
}

TEST(Triangulator, QuadOutput) {
    umfeld::Triangulator triangulator;
    std::vector<umfeld::Vertex> input;
    input.push_back(umfeld::Vertex(glm::vec3(0.0f, 0.0f, 0.0f)));
    input.push_back(umfeld::Vertex(glm::vec3(1.0f, 0.0f, 0.0f)));
    input.push_back(umfeld::Vertex(glm::vec3(1.0f, 1.0f, 0.0f)));
    input.push_back(umfeld::Vertex(glm::vec3(0.0f, 1.0f, 0.0f)));

    std::vector<umfeld::Vertex> output = triangulator.triangulate(input);
    CHECK(output.size() >= 6u);
    CHECK_EQ(output.size() % 3, 0u);
}

TEST(Triangulator, Vec2Triangulation) {
    umfeld::Triangulator triangulator;
    std::vector<glm::vec2> input;
    input.push_back(glm::vec2(0.0f, 0.0f));
    input.push_back(glm::vec2(1.0f, 0.0f));
    input.push_back(glm::vec2(0.5f, 1.0f));

    std::vector<glm::vec2> output = triangulator.triangulate(input);
    CHECK(output.size() >= 3u);
    CHECK_EQ(output.size() % 3, 0u);
}

TEST(Triangulator, WindingRule) {
    umfeld::Triangulator triangulator;
    std::vector<umfeld::Vertex> input;
    input.push_back(umfeld::Vertex(glm::vec3(0.0f, 0.0f, 0.0f)));
    input.push_back(umfeld::Vertex(glm::vec3(1.0f, 0.0f, 0.0f)));
    input.push_back(umfeld::Vertex(glm::vec3(0.5f, 1.0f, 0.0f)));

    auto fast = triangulator.triangulate(input, umfeld::Triangulator::WINDING_ODD);
    
    CHECK(fast.size() >= 3u);
}
