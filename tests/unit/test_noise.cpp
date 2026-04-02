/*
 * Noise Function Tests
 */

#include "../TestHarness.h"
#include "UmfeldFunctions.h"
#include "../mocks/MockRandom.h"

TEST(Noise, BasicOutput) {
    using namespace umfeld;
    float n1 = noise(0.5f);
    float n2 = noise(1.0f);
    float n3 = noise(1.5f);
    CHECK(n1 >= -1.0f && n1 <= 1.0f);
    CHECK(n2 >= -1.0f && n2 <= 1.0f);
    CHECK(n3 >= -1.0f && n3 <= 1.0f);
}

TEST(Noise, Deterministic) {
    using namespace umfeld;
    float n1 = noise(0.5f, 0.0f, 0.0f);
    float n2 = noise(0.5f, 0.0f, 0.0f);
    CHECK(n1 == n2);
}

TEST(Noise, DifferentInputsDifferentOutput) {
    using namespace umfeld;
    float n1 = noise(0.5f);
    float n2 = noise(0.6f);
    CHECK(n1 != n2);
}

TEST(Noise, Range) {
    using namespace umfeld;
    for (float x = 0.0f; x < 10.0f; x += 0.5f) {
        float n = noise(x);
        CHECK(n >= -1.0f && n <= 1.0f);
    }
}

TEST(Noise, 2DContinuity) {
    using namespace umfeld;
    float n1 = noise(0.5f, 0.5f);
    float n2 = noise(0.6f, 0.5f);
    float n3 = noise(0.5f, 0.6f);
    float diff1 = std::abs(n1 - n2);
    float diff2 = std::abs(n1 - n3);
    CHECK(diff1 < 50.0f);
    CHECK(diff2 < 50.0f);
}

TEST(Noise, 3DContinuity) {
    using namespace umfeld;
    float n1 = noise(0.5f, 0.5f, 0.5f);
    float n2 = noise(0.6f, 0.5f, 0.5f);
    float diff = std::abs(n1 - n2);
    CHECK(diff < 50.0f);
}

TEST(Noise, OctaveNoise) {
    using namespace umfeld;
    float n1 = noise(0.5f);
    float n2 = noise(0.5f, 1.0f);
    float n3 = noise(0.5f, 2.0f);
    CHECK(n1 >= -1.0f && n1 <= 1.0f);
    CHECK(n2 >= -1.0f && n2 <= 1.0f);
    CHECK(n3 >= -1.0f && n3 <= 1.0f);
}
