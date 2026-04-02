/*
 * Math Function Tests
 */

#include "../TestHarness.h"
#include "UmfeldFunctions.h"

TEST(Math, Map) {
    using namespace umfeld;
    CHECK_NEAR(map(5.0f, 0.0f, 10.0f, 0.0f, 100.0f), 50.0f, 0.001f);
    CHECK_NEAR(map(0.0f, 0.0f, 10.0f, 0.0f, 100.0f), 0.0f, 0.001f);
    CHECK_NEAR(map(10.0f, 0.0f, 10.0f, 0.0f, 100.0f), 100.0f, 0.001f);
    CHECK_NEAR(map(5.0f, 0.0f, 10.0f, 100.0f, 0.0f), 50.0f, 0.001f);
    CHECK_NEAR(map(2.5f, 0.0f, 10.0f, 0.0f, 1.0f), 0.25f, 0.001f);
}

TEST(Math, Lerp) {
    using namespace umfeld;
    CHECK_NEAR(lerp(0.0f, 10.0f, 0.0f), 0.0f, 0.001f);
    CHECK_NEAR(lerp(0.0f, 10.0f, 1.0f), 10.0f, 0.001f);
    CHECK_NEAR(lerp(0.0f, 10.0f, 0.5f), 5.0f, 0.001f);
    CHECK_NEAR(lerp(2.0f, 4.0f, 0.25f), 2.5f, 0.001f);
    CHECK_NEAR(lerp(100.0f, 200.0f, 0.5f), 150.0f, 0.001f);
}

TEST(Math, Constrain) {
    using namespace umfeld;
    CHECK_NEAR(constrain(5.0f, 0.0f, 10.0f), 5.0f, 0.001f);
    CHECK_NEAR(constrain(-1.0f, 0.0f, 10.0f), 0.0f, 0.001f);
    CHECK_NEAR(constrain(15.0f, 0.0f, 10.0f), 10.0f, 0.001f);
    CHECK_NEAR(constrain(0.0f, 0.0f, 10.0f), 0.0f, 0.001f);
    CHECK_NEAR(constrain(10.0f, 0.0f, 10.0f), 10.0f, 0.001f);
}

TEST(Math, Norm) {
    using namespace umfeld;
    CHECK_NEAR(norm(0.0f, 0.0f, 10.0f), 0.0f, 0.001f);
    CHECK_NEAR(norm(5.0f, 0.0f, 10.0f), 0.5f, 0.001f);
    CHECK_NEAR(norm(10.0f, 0.0f, 10.0f), 1.0f, 0.001f);
    CHECK_NEAR(norm(2.5f, 0.0f, 10.0f), 0.25f, 0.001f);
}

TEST(Math, Dist2D) {
    using namespace umfeld;
    CHECK_NEAR(dist(0.0f, 0.0f, 3.0f, 4.0f), 5.0f, 0.001f);
    CHECK_NEAR(dist(1.0f, 1.0f, 1.0f, 1.0f), 0.0f, 0.001f);
    CHECK_NEAR(dist(-1.0f, -1.0f, 2.0f, 3.0f), 5.0f, 0.001f);
}

TEST(Math, Dist3D) {
    using namespace umfeld;
    CHECK_NEAR(dist(0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f), 1.0f, 0.001f);
    CHECK_NEAR(dist(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f), std::sqrt(3.0f), 0.001f);
}

TEST(Math, Mag) {
    using namespace umfeld;
    CHECK_NEAR(mag(3.0f, 4.0f), 5.0f, 0.001f);
    CHECK_NEAR(mag(0.0f, 0.0f), 0.0f, 0.001f);
    CHECK_NEAR(mag(1.0f, 0.0f), 1.0f, 0.001f);
    CHECK_NEAR(mag(1.0f, 0.0f, 0.0f), 1.0f, 0.001f);
    CHECK_NEAR(mag(3.0f, 4.0f, 0.0f), 5.0f, 0.001f);
}

TEST(Math, RadiansDegrees) {
    using namespace umfeld;
    CHECK_NEAR(radians(180.0f), static_cast<float>(M_PI), 0.001f);
    CHECK_NEAR(radians(90.0f), static_cast<float>(M_PI_2), 0.001f);
    CHECK_NEAR(degrees(static_cast<float>(M_PI)), 180.0f, 0.001f);
    CHECK_NEAR(degrees(radians(90.0f)), 90.0f, 0.001f);
}

TEST(Math, TrigFunctions) {
    using namespace umfeld;
    CHECK_NEAR(sin(0.0f), 0.0f, 0.001f);
    CHECK_NEAR(cos(0.0f), 1.0f, 0.001f);
    CHECK_NEAR(sin(static_cast<float>(M_PI_2)), 1.0f, 0.001f);
    CHECK_NEAR(cos(static_cast<float>(M_PI)), -1.0f, 0.001f);
    CHECK_NEAR(atan2(1.0f, 1.0f), static_cast<float>(M_PI_4), 0.001f);
}

TEST(Math, Abs) {
    using namespace umfeld;
    CHECK_EQ(abs(-5), 5);
    CHECK_EQ(abs(5), 5);
    CHECK_EQ(abs(0), 0);
}

TEST(Math, FloorCeil) {
    using namespace umfeld;
    CHECK_EQ(floor(5.7f), 5.0f);
    CHECK_EQ(floor(-5.7f), -6.0f);
    CHECK_EQ(ceil(5.2f), 6.0f);
    CHECK_EQ(ceil(-5.2f), -5.0f);
}

TEST(Math, MinMax) {
    using namespace umfeld;
    CHECK_EQ(min(1, 2), 1);
    CHECK_EQ(max(1, 2), 2);
    CHECK_EQ(min(5.0f, 3.0f), 3.0f);
    CHECK_EQ(max(5.0f, 3.0f), 5.0f);
}
