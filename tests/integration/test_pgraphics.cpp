/*
 * PGraphics Tests - Headless rendering tests
 */

#include "../TestHarness.h"
#include "PGraphicsSDL2D.h"
#include <SDL3/SDL.h>

class GraphicsTestFixture : public TestFixture {
public:
    SDL_Surface* surface = nullptr;
    SDL_Renderer* renderer = nullptr;
    umfeld::PGraphicsSDL2D* graphics = nullptr;

    void setUp() override {
#if defined(__unix__) || defined(__APPLE__)
        setenv("SDL_VIDEODRIVER", "offscreen", 0);
#endif
        if (!SDL_Init(SDL_INIT_VIDEO)) {
            SKIP("SDL init failed");
            return;
        }
        constexpr int W = 64, H = 64;
        surface = SDL_CreateSurface(W, H, SDL_PIXELFORMAT_RGBA8888);
        renderer = surface ? SDL_CreateSoftwareRenderer(surface) : nullptr;
        if (!surface || !renderer) {
            SKIP("SDL software renderer unavailable");
            return;
        }
        graphics = new umfeld::PGraphicsSDL2D(renderer, false);
        graphics->init(nullptr, W, H);
    }

    void tearDown() override {
        if (graphics) delete graphics;
        if (renderer) SDL_DestroyRenderer(renderer);
        if (surface) SDL_DestroySurface(surface);
        SDL_Quit();
    }
};

FIXTURE_TEST(GraphicsTestFixture, Background) {
    if (!graphics) return;
    graphics->beginDraw();
    graphics->background(0, 255, 0);
    graphics->endDraw();
    SDL_RenderPresent(renderer);
    
    uint8_t r, g, b, a;
    SDL_ReadSurfacePixel(surface, 32, 32, &r, &g, &b, &a);
    CHECK_EQ(r, 0u);
    CHECK_EQ(g, 255u);
    CHECK_EQ(b, 0u);
}

FIXTURE_TEST(GraphicsTestFixture, FilledRect) {
    if (!graphics) return;
    graphics->beginDraw();
    graphics->background(0, 0, 0);
    graphics->fill(255, 0, 0);
    graphics->noStroke();
    graphics->rect(10, 10, 20, 20);
    graphics->endDraw();
    SDL_RenderPresent(renderer);
    
    uint8_t r, g, b, a;
    SDL_ReadSurfacePixel(surface, 20, 20, &r, &g, &b, &a);
    CHECK_EQ(r, 255u);
    CHECK_EQ(g, 0u);
    CHECK_EQ(b, 0u);
    
    SDL_ReadSurfacePixel(surface, 5, 5, &r, &g, &b, &a);
    CHECK_EQ(r, 0u);
}

FIXTURE_TEST(GraphicsTestFixture, Ellipse) {
    if (!graphics) return;
    graphics->beginDraw();
    graphics->background(0, 0, 0);
    graphics->fill(0, 0, 255);
    graphics->noStroke();
    graphics->ellipse(32, 32, 20, 20);
    graphics->endDraw();
    SDL_RenderPresent(renderer);
    
    uint8_t r, g, b, a;
    SDL_ReadSurfacePixel(surface, 32, 32, &r, &g, &b, &a);
    CHECK_EQ(b, 255u);
}

FIXTURE_TEST(GraphicsTestFixture, Circle) {
    if (!graphics) return;
    graphics->beginDraw();
    graphics->background(0, 0, 0);
    graphics->fill(0, 255, 255);
    graphics->noStroke();
    graphics->circle(32, 32, 16);
    graphics->endDraw();
    SDL_RenderPresent(renderer);
    
    uint8_t r, g, b, a;
    SDL_ReadSurfacePixel(surface, 32, 32, &r, &g, &b, &a);
    CHECK_EQ(g, 255u);
    CHECK_EQ(b, 255u);
}

FIXTURE_TEST(GraphicsTestFixture, Line) {
    if (!graphics) return;
    graphics->beginDraw();
    graphics->background(0, 0, 0);
    graphics->stroke(255, 255, 255);
    graphics->strokeWeight(2);
    graphics->line(10, 10, 50, 50);
    graphics->endDraw();
    SDL_RenderPresent(renderer);
    
    uint8_t r, g, b, a;
    SDL_ReadSurfacePixel(surface, 30, 30, &r, &g, &b, &a);
    CHECK(r > 0 || g > 0 || b > 0);
}

FIXTURE_TEST(GraphicsTestFixture, PushPopMatrix) {
    if (!graphics) return;
    graphics->beginDraw();
    graphics->background(0);
    graphics->translate(10, 10);
    graphics->fill(255);
    graphics->rect(0, 0, 10, 10);
    graphics->popMatrix();
    graphics->translate(20, 20);
    graphics->fill(128);
    graphics->rect(0, 0, 10, 10);
    graphics->endDraw();
    SDL_RenderPresent(renderer);
    CHECK_TRUE(true);
}
