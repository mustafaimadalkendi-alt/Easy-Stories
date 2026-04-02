/*
 * FrameStatistics Tests
 */

#include "../TestHarness.h"
#include "UmfeldTypes.h"

TEST(FrameStatistics, DefaultConstruction) {
    umfeld::FrameStatistics s;
    CHECK_EQ(s.framerate, 0.0f);
    CHECK_EQ(s.total_shapes, 0);
    CHECK_EQ(s.opaque_shapes, 0);
    CHECK_EQ(s.transparent_shapes, 0);
    CHECK_EQ(s.instanced_shapes, 0);
    CHECK_EQ(s.light_shapes, 0);
    CHECK_EQ(s.stroke_shapes, 0);
    CHECK_EQ(s.line_shapes, 0);
    CHECK_EQ(s.textured_shapes, 0);
    CHECK_EQ(s.draw_calls, 0u);
}

TEST(FrameStatistics, FieldAssignment) {
    umfeld::FrameStatistics s;
    s.framerate = 60.0f;
    s.total_shapes = 42;
    s.draw_calls = 7;
    CHECK_NEAR(s.framerate, 60.0f, 0.001f);
    CHECK_EQ(s.total_shapes, 42);
    CHECK_EQ(s.draw_calls, 7u);
}

TEST(FrameStatistics, ToString) {
    umfeld::FrameStatistics s;
    s.framerate = 60.0f;
    s.total_shapes = 42;
    s.draw_calls = 7;
    const std::string str = s.to_string();
    CHECK(str.find("framerate") != std::string::npos);
    CHECK(str.find("total_shapes") != std::string::npos);
    CHECK(str.find("draw_calls") != std::string::npos);
    CHECK(str.find("60") != std::string::npos);
}

TEST(FrameStatistics, ShapeCounts) {
    umfeld::FrameStatistics s;
    s.opaque_shapes = 10;
    s.transparent_shapes = 5;
    s.instanced_shapes = 2;
    s.light_shapes = 3;
    s.stroke_shapes = 4;
    s.line_shapes = 6;
    s.textured_shapes = 7;
    CHECK_EQ(s.opaque_shapes, 10);
    CHECK_EQ(s.transparent_shapes, 5);
    CHECK_EQ(s.instanced_shapes, 2);
    CHECK_EQ(s.light_shapes, 3);
    CHECK_EQ(s.stroke_shapes, 4);
    CHECK_EQ(s.line_shapes, 6);
    CHECK_EQ(s.textured_shapes, 7);
}
