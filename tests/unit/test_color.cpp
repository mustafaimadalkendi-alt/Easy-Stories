/*
 * Color Function Tests
 */

#include "../TestHarness.h"
#include "PGraphics.h"

class ColorTestFixture : public TestFixture {
public:
    umfeld::PGraphics graphics;

    void setUp() override {
        graphics.init(nullptr, 100, 100);
        graphics.colorMode(umfeld::RGB, 255);
    }
};

FIXTURE_TEST(ColorTestFixture, GrayToColor) {
    umfeld::color_t c = graphics.color(128.0f);
    CHECK_EQ(graphics.red(c), 128u);
    CHECK_EQ(graphics.green(c), 128u);
    CHECK_EQ(graphics.blue(c), 128u);
}

FIXTURE_TEST(ColorTestFixture, RGBToColor) {
    umfeld::color_t c = graphics.color(255.0f, 128.0f, 64.0f);
    CHECK_EQ(graphics.red(c), 255u);
    CHECK_EQ(graphics.green(c), 128u);
    CHECK_EQ(graphics.blue(c), 64u);
}

FIXTURE_TEST(ColorTestFixture, RGBAToColor) {
    umfeld::color_t c = graphics.color(255.0f, 128.0f, 64.0f, 200.0f);
    CHECK_EQ(graphics.red(c), 255u);
    CHECK_EQ(graphics.green(c), 128u);
    CHECK_EQ(graphics.blue(c), 64u);
    CHECK_EQ(graphics.alpha(c), 200u);
}

FIXTURE_TEST(ColorTestFixture, ColorToComponents) {
    umfeld::color_t c = graphics.color(100, 150, 200, 250);
    CHECK_EQ(graphics.red(c), 100u);
    CHECK_EQ(graphics.green(c), 150u);
    CHECK_EQ(graphics.blue(c), 200u);
    CHECK_EQ(graphics.alpha(c), 250u);
}

FIXTURE_TEST(ColorTestFixture, AlphaChannel) {
    umfeld::color_t c = graphics.color(255.0f, 0.0f, 0.0f, 128.0f);
    CHECK_EQ(graphics.alpha(c), 128u);
}

FIXTURE_TEST(ColorTestFixture, LerpColor) {
    umfeld::color_t c1 = graphics.color(0, 0, 0);
    umfeld::color_t c2 = graphics.color(255, 255, 255);
    umfeld::color_t result = umfeld::PGraphics::lerpColor(c1, c2, 0.5f);
    float r = graphics.red(result);
    float g = graphics.green(result);
    float b = graphics.blue(result);
    CHECK(r >= 120 && r <= 140);
    CHECK(g >= 120 && g <= 140);
    CHECK(b >= 120 && b <= 140);
}

FIXTURE_TEST(ColorTestFixture, LerpColorEdges) {
    umfeld::color_t c1 = graphics.color(0, 0, 0);
    umfeld::color_t c2 = graphics.color(255, 255, 255);
    umfeld::color_t start = umfeld::PGraphics::lerpColor(c1, c2, 0.0f);
    umfeld::color_t end = umfeld::PGraphics::lerpColor(c1, c2, 1.0f);
    CHECK(graphics.red(start) < 10);
    CHECK(graphics.red(end) > 240);
}

FIXTURE_TEST(ColorTestFixture, Brightness) {
    umfeld::color_t black = graphics.color(0, 0, 0);
    umfeld::color_t white = graphics.color(255, 255, 255);
    umfeld::color_t red = graphics.color(255, 0, 0);
    CHECK(graphics.brightness(black) < 1.0f);
    CHECK(graphics.brightness(white) > 200.0f);
    CHECK(graphics.brightness(red) > 200.0f);
}

FIXTURE_TEST(ColorTestFixture, Saturation) {
    umfeld::color_t gray = graphics.color(128, 128, 128);
    umfeld::color_t saturated = graphics.color(255, 0, 0);
    CHECK(graphics.saturation(gray) < 10.0f);
    CHECK(graphics.saturation(saturated) > 200.0f);
}

FIXTURE_TEST(ColorTestFixture, Hue) {
    umfeld::color_t red = graphics.color(255, 0, 0);
    umfeld::color_t green = graphics.color(0, 255, 0);
    umfeld::color_t blue = graphics.color(0, 0, 255);
    float red_hue = graphics.hue(red);
    float green_hue = graphics.hue(green);
    float blue_hue = graphics.hue(blue);
    CHECK(red_hue >= 0.0f || red_hue > 240.0f);
    CHECK(green_hue >= 60.0f && green_hue <= 100.0f);
    CHECK(blue_hue >= 140.0f && blue_hue <= 200.0f);
}
