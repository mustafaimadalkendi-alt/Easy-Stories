/*
 * Renderer Compatibility Tests
 *
 * Tests basic Processing API (shapes, images, pixels) across all supported renderers.
 *
 * Renderers tested:
 *   - SDL2D (always available)
 *   - OpenGL renderers (require proper GL context setup)
 */

#pragma once

#include "TestHarness.h"
#include "PGraphics.h"
#include "PGraphicsSDL2D.h"
#include "PImage.h"
#include <SDL3/SDL.h>
#include <memory>
#include <cstring>

namespace {

const int TEST_WIDTH  = 64;
const int TEST_HEIGHT = 64;

} // namespace

class SDL2DTestFixture : public TestFixture {
public:
    umfeld::PGraphics* graphics = nullptr;
    SDL_Surface* surface = nullptr;
    SDL_Renderer* renderer = nullptr;

    ~SDL2DTestFixture() override {
        tearDown();
    }

    void setUp() override {
#if defined(__unix__) || defined(__APPLE__)
        setenv("SDL_VIDEODRIVER", "offscreen", 0);
#endif
        if (!SDL_Init(SDL_INIT_VIDEO)) {
            SKIP("SDL init failed");
            return;
        }

        surface = SDL_CreateSurface(TEST_WIDTH, TEST_HEIGHT, SDL_PIXELFORMAT_RGBA8888);
        if (!surface) {
            SKIP("Could not create surface");
            return;
        }

        renderer = SDL_CreateSoftwareRenderer(surface);
        if (!renderer) {
            SDL_DestroySurface(surface);
            SKIP("Could not create renderer");
            return;
        }

        graphics = new umfeld::PGraphicsSDL2D(renderer, false);
        graphics->init(nullptr, TEST_WIDTH, TEST_HEIGHT);
    }

    void tearDown() override {
        if (graphics) {
            delete graphics;
            graphics = nullptr;
        }
        if (renderer) {
            SDL_DestroyRenderer(renderer);
            renderer = nullptr;
        }
        if (surface) {
            SDL_DestroySurface(surface);
            surface = nullptr;
        }
        SDL_Quit();
    }

    void presentAndReadPixel(int x, int y, uint8_t& r, uint8_t& g, uint8_t& b, uint8_t& a) {
        SDL_RenderPresent(renderer);
        SDL_ReadSurfacePixel(surface, x, y, &r, &g, &b, &a);
    }
};

#define S2D_TEST(Name, Body) \
    FIXTURE_TEST(SDL2DTestFixture, Name) { \
        if (!graphics) return; \
        Body; \
    }

#define CHECK_SURFACE_PIXEL(r, g, b, x, y) \
    do { \
        uint8_t pr, pg, pb, pa; \
        presentAndReadPixel((x), (y), pr, pg, pb, pa); \
        CHECK_EQ(pr, r); \
        CHECK_EQ(pg, g); \
        CHECK_EQ(pb, b); \
    } while(0)

#define CHECK_SURFACE_PIXEL_FUZZY(r, g, b, x, y, tolerance) \
    do { \
        uint8_t pr, pg, pb, pa; \
        presentAndReadPixel((x), (y), pr, pg, pb, pa); \
        CHECK_NEAR(pr / 255.0f, (r) / 255.0f, tolerance); \
        CHECK_NEAR(pg / 255.0f, (g) / 255.0f, tolerance); \
        CHECK_NEAR(pb / 255.0f, (b) / 255.0f, tolerance); \
    } while(0)

#define CHECK_SURFACE_PIXEL_ALPHA(r, g, b, a, x, y) \
    do { \
        uint8_t pr, pg, pb, pa; \
        presentAndReadPixel((x), (y), pr, pg, pb, pa); \
        CHECK_EQ(pr, r); \
        CHECK_EQ(pg, g); \
        CHECK_EQ(pb, b); \
        CHECK_EQ(pa, a); \
    } while(0)

S2D_TEST(Init, {
    CHECK(graphics != nullptr);
    CHECK_EQ(graphics->width, TEST_WIDTH);
    CHECK_EQ(graphics->height, TEST_HEIGHT);
})

S2D_TEST(Background, {
    graphics->beginDraw();
    graphics->background(255, 0, 0);
    graphics->endDraw();
    CHECK_SURFACE_PIXEL(255, 0, 0, 0, 0);
    CHECK_SURFACE_PIXEL(255, 0, 0, TEST_WIDTH/2, TEST_HEIGHT/2);
})

S2D_TEST(FillAndNoFill, {
    graphics->beginDraw();
    graphics->background(128);
    graphics->fill(255, 0, 0);
    graphics->noStroke();
    graphics->rect(10, 10, 20, 20);
    graphics->noFill();
    graphics->rect(40, 40, 10, 10);
    graphics->endDraw();
    CHECK_SURFACE_PIXEL(255, 0, 0, 15, 15);
    CHECK_SURFACE_PIXEL(128, 128, 128, 45, 45);
})

S2D_TEST(Stroke, {
    graphics->beginDraw();
    graphics->background(0);
    graphics->noFill();
    graphics->stroke(255, 255, 255);
    graphics->strokeWeight(2);
    graphics->line(0, 0, TEST_WIDTH, TEST_HEIGHT);
    graphics->endDraw();
    SDL_RenderPresent(renderer);
    uint8_t pr; uint8_t pg; uint8_t pb; uint8_t pa;
    SDL_ReadSurfacePixel(surface, TEST_WIDTH/2, TEST_HEIGHT/2, &pr, &pg, &pb, &pa);
    CHECK(pr > 200 || pg > 200 || pb > 200);
})

S2D_TEST(Rect, {
    graphics->beginDraw();
    graphics->background(0);
    graphics->fill(255, 0, 0);
    graphics->noStroke();
    graphics->rect(10, 10, 20, 20);
    graphics->endDraw();
    CHECK_SURFACE_PIXEL(255, 0, 0, 15, 15);
    CHECK_SURFACE_PIXEL(0, 0, 0, 5, 5);
})

S2D_TEST(Circle, {
    graphics->beginDraw();
    graphics->background(0);
    graphics->fill(0, 255, 0);
    graphics->noStroke();
    graphics->circle(32, 32, 20);
    graphics->endDraw();
    CHECK_SURFACE_PIXEL(0, 255, 0, 32, 32);
    CHECK_SURFACE_PIXEL(0, 0, 0, 50, 32);
})

S2D_TEST(Ellipse, {
    graphics->beginDraw();
    graphics->background(0);
    graphics->fill(0, 0, 255);
    graphics->noStroke();
    graphics->ellipse(32, 32, 40, 20);
    graphics->endDraw();
    CHECK_SURFACE_PIXEL(0, 0, 255, 32, 32);
    CHECK_SURFACE_PIXEL(0, 0, 0, 55, 32);
})

S2D_TEST(Line, {
    graphics->beginDraw();
    graphics->background(0);
    graphics->stroke(255);
    graphics->strokeWeight(1);
    graphics->line(0, 0, TEST_WIDTH, TEST_HEIGHT);
    graphics->endDraw();
    SDL_RenderPresent(renderer);
    uint8_t pr; uint8_t pg; uint8_t pb; uint8_t pa;
    SDL_ReadSurfacePixel(surface, TEST_WIDTH/2, TEST_HEIGHT/2, &pr, &pg, &pb, &pa);
    CHECK(pr > 0 || pg > 0 || pb > 0);
})

S2D_TEST(Triangle, {
    graphics->beginDraw();
    graphics->background(0);
    graphics->fill(255, 128, 0);
    graphics->noStroke();
    graphics->triangle(0, 0, 0, 32, 0, 0, 16, 32, 0);
    graphics->endDraw();
    CHECK_SURFACE_PIXEL_FUZZY(255, 128, 0, 16, 16, 0.2f);
    CHECK_SURFACE_PIXEL(0, 0, 0, 0, 32);
})

S2D_TEST(Quad, {
    graphics->beginDraw();
    graphics->background(0);
    graphics->fill(128, 64, 32);
    graphics->noStroke();
    graphics->quad(0, 0, 0, 32, 0, 0, 32, 32, 0, 0, 32, 0);
    graphics->endDraw();
    CHECK_SURFACE_PIXEL_FUZZY(128, 64, 32, 16, 16, 0.2f);
})

S2D_TEST(Point, {
    graphics->beginDraw();
    graphics->background(0);
    graphics->stroke(255, 255, 0);
    graphics->strokeWeight(1);
    graphics->point(16, 16);
    graphics->endDraw();
    SDL_RenderPresent(renderer);
    uint8_t pr; uint8_t pg; uint8_t pb; uint8_t pa;
    SDL_ReadSurfacePixel(surface, 16, 16, &pr, &pg, &pb, &pa);
    CHECK(pr > 200 && pg > 200);
})

S2D_TEST(PushPopMatrix, {
    graphics->beginDraw();
    graphics->background(0);
    graphics->fill(255, 0, 0);
    graphics->rect(0, 0, 10, 10);
    graphics->pushMatrix();
    graphics->translate(20, 20);
    graphics->fill(0, 255, 0);
    graphics->rect(0, 0, 10, 10);
    graphics->popMatrix();
    graphics->fill(0, 0, 255);
    graphics->rect(0, 10, 10, 10);
    graphics->endDraw();
    CHECK_SURFACE_PIXEL(255, 0, 0, 5, 5);
    CHECK_SURFACE_PIXEL(0, 255, 0, 25, 25);
    CHECK_SURFACE_PIXEL(0, 0, 255, 5, 15);
})

S2D_TEST(Translate, {
    graphics->beginDraw();
    graphics->background(0);
    graphics->translate(10, 10);
    graphics->fill(255);
    graphics->rect(0, 0, 10, 10);
    graphics->endDraw();
    CHECK_SURFACE_PIXEL(255, 255, 255, 15, 15);
    CHECK_SURFACE_PIXEL(0, 0, 0, 5, 5);
})

S2D_TEST(Rotate, {
    graphics->beginDraw();
    graphics->background(0);
    graphics->translate(32, 32);
    graphics->rotate(umfeld::PI / 4.0f);
    graphics->fill(255);
    graphics->noStroke();
    graphics->rect(-5, -5, 10, 10);
    graphics->endDraw();
    SDL_RenderPresent(renderer);
    uint8_t pr; uint8_t pg; uint8_t pb; uint8_t pa;
    SDL_ReadSurfacePixel(surface, 32, 32, &pr, &pg, &pb, &pa);
    CHECK(pr > 200);
})

S2D_TEST(Scale, {
    graphics->beginDraw();
    graphics->background(0);
    graphics->scale(2.0f);
    graphics->fill(255);
    graphics->noStroke();
    graphics->rect(10, 10, 10, 10);
    graphics->endDraw();
    CHECK_SURFACE_PIXEL(255, 255, 255, 25, 25);
    CHECK_SURFACE_PIXEL(0, 0, 0, 5, 5);
})

S2D_TEST(PImageCreate, {
    umfeld::PImage img(32, 32);
    CHECK_EQ(img.width, 32);
    CHECK_EQ(img.height, 32);
    CHECK(img.pixels != nullptr);
})

S2D_TEST(PImageSetGet, {
    umfeld::PImage img(32, 32);
    img.loadPixels(graphics);
    img.set(10, 10, 0xFFFF0000);
    img.updatePixels();
    CHECK_EQ(img.get(10, 10), 0xFFFF0000);
})

S2D_TEST(PImageDraw, {
    umfeld::PImage img(16, 16);
    img.loadPixels(graphics);
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            img.set(x, y, 0xFF00FF00);
        }
    }
    img.updatePixels(graphics);

    graphics->beginDraw();
    graphics->background(0);
    graphics->image(&img, 0, 0);
    graphics->endDraw();

    CHECK_SURFACE_PIXEL(0, 255, 0, 8, 8);
})

S2D_TEST(PImageFromData, {
    std::vector<uint8_t> data(16 * 16 * 4, 128);
    umfeld::PImage img(data.data(), 16, 16, 4);
    CHECK_EQ(img.width, 16);
    CHECK_EQ(img.height, 16);
})

S2D_TEST(PixelManipulation, {
    graphics->beginDraw();
    graphics->background(0);
    graphics->fill(255);
    graphics->rect(10, 10, 20, 20);
    graphics->endDraw();

    CHECK_SURFACE_PIXEL(255, 255, 255, 15, 15);
})

S2D_TEST(ColorCreation, {
    umfeld::color_t c = graphics->color(128, 64, 32, 255);
    CHECK_EQ(graphics->red(c), 128u);
    CHECK_EQ(graphics->green(c), 64u);
    CHECK_EQ(graphics->blue(c), 32u);
    CHECK_EQ(graphics->alpha(c), 255u);
})

S2D_TEST(ColorMode, {
    graphics->colorMode(umfeld::RGB, 255.0f);
    umfeld::color_t c = graphics->color(128, 64, 32, 255);
    CHECK_EQ(graphics->red(c), 128u);
    CHECK_EQ(graphics->green(c), 64u);
    CHECK_EQ(graphics->blue(c), 32u);
})

S2D_TEST(BlendModes, {
    graphics->beginDraw();
    graphics->background(0);
    graphics->fill(255, 0, 0);
    graphics->rect(0, 0, 32, 64);
    graphics->blendMode(umfeld::ADD);
    graphics->fill(0, 0, 255);
    graphics->rect(32, 0, 32, 64);
    graphics->endDraw();

    SDL_RenderPresent(renderer);
    uint8_t pr; uint8_t pg; uint8_t pb; uint8_t pa;
    SDL_ReadSurfacePixel(surface, 48, 32, &pr, &pg, &pb, &pa);
    CHECK(pr > 0 || pb > 0);
})

S2D_TEST(ShapeMode, {
    graphics->beginDraw();
    graphics->background(0);
    graphics->fill(255, 0, 0);
    graphics->noStroke();

    graphics->rectMode(umfeld::CORNER);
    graphics->rect(10, 10, 20, 20);

    graphics->rectMode(umfeld::CENTER);
    graphics->rect(50, 50, 20, 20);

    graphics->endDraw();

    CHECK_SURFACE_PIXEL(255, 0, 0, 15, 15);
    CHECK_SURFACE_PIXEL(255, 0, 0, 50, 50);
})

S2D_TEST(Clear, {
    graphics->beginDraw();
    graphics->background(255, 0, 0);
    graphics->clear();
    graphics->endDraw();
    CHECK_SURFACE_PIXEL(0, 0, 0, 32, 32);
})
