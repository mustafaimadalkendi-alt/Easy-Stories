/*
 * Umfeld Test Suite
 *
 * Build and run:
 *   cmake -B build -DBUILD_TESTING=ON
 *   cmake --build build
 *   ctest --test-dir build --output-on-failure
 *
 * For headless rendering tests (suite 5):
 *   SDL_VIDEODRIVER=offscreen ctest --test-dir build
 */

#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// Minimal test harness — no external dependencies, works on all platforms
// ---------------------------------------------------------------------------

static int s_pass = 0, s_fail = 0, s_skip = 0;

#define TEST_SUITE(name) printf("\n[%s]\n", (name))

#define CHECK(expr)                                                                 \
    do {                                                                            \
        if (expr) {                                                                 \
            s_pass++;                                                               \
        } else {                                                                    \
            fprintf(stderr, "  FAIL  %s:%d  " #expr "\n", __FILE__, __LINE__);     \
            s_fail++;                                                               \
        }                                                                           \
    } while (0)

#define CHECK_NEAR(a, b, eps) \
    CHECK(std::fabs((float)(a) - (float)(b)) < (float)(eps))

#define SKIP(reason) \
    do { printf("  skip  %s\n", (reason)); s_skip++; } while (0)

// ---------------------------------------------------------------------------
// Umfeld headers
// ---------------------------------------------------------------------------

#include "UmfeldFunctions.h"
#include "UmfeldTypes.h"
#include "PImage.h"
#include "UFont.h"
#include "PAudio.h"
#include "PGraphicsSDL2D.h"

// ---------------------------------------------------------------------------
// Suite 1: Math functions
// ---------------------------------------------------------------------------

static void suite_math() {
    TEST_SUITE("math");
    using namespace umfeld;

    // map
    CHECK_NEAR(map(5.0f,  0.0f, 10.0f,   0.0f, 100.0f),  50.0f, 0.001f);
    CHECK_NEAR(map(0.0f,  0.0f, 10.0f,   0.0f, 100.0f),   0.0f, 0.001f);
    CHECK_NEAR(map(10.0f, 0.0f, 10.0f,   0.0f, 100.0f), 100.0f, 0.001f);
    CHECK_NEAR(map(5.0f,  0.0f, 10.0f, 100.0f,   0.0f),  50.0f, 0.001f); // inverted output range

    // lerp
    CHECK_NEAR(lerp(0.0f, 10.0f, 0.0f),  0.0f, 0.001f);
    CHECK_NEAR(lerp(0.0f, 10.0f, 1.0f), 10.0f, 0.001f);
    CHECK_NEAR(lerp(0.0f, 10.0f, 0.5f),  5.0f, 0.001f);
    CHECK_NEAR(lerp(2.0f,  4.0f, 0.25f), 2.5f, 0.001f);

    // constrain
    CHECK_NEAR(constrain( 5.0f, 0.0f, 10.0f),  5.0f, 0.001f); // within range
    CHECK_NEAR(constrain(-1.0f, 0.0f, 10.0f),  0.0f, 0.001f); // below min
    CHECK_NEAR(constrain(15.0f, 0.0f, 10.0f), 10.0f, 0.001f); // above max

    // norm
    CHECK_NEAR(norm( 0.0f, 0.0f, 10.0f), 0.0f, 0.001f);
    CHECK_NEAR(norm( 5.0f, 0.0f, 10.0f), 0.5f, 0.001f);
    CHECK_NEAR(norm(10.0f, 0.0f, 10.0f), 1.0f, 0.001f);

    // dist 2D — 3-4-5 triangle
    CHECK_NEAR(dist(0.0f, 0.0f, 3.0f, 4.0f), 5.0f, 0.001f);
    CHECK_NEAR(dist(1.0f, 1.0f, 1.0f, 1.0f), 0.0f, 0.001f); // same point

    // dist 3D
    CHECK_NEAR(dist(0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f), 1.0f, 0.001f);
    CHECK_NEAR(dist(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f), std::sqrt(3.0f), 0.001f);

    // mag
    CHECK_NEAR(mag(3.0f, 4.0f),       5.0f, 0.001f);
    CHECK_NEAR(mag(0.0f, 0.0f),       0.0f, 0.001f);
    CHECK_NEAR(mag(1.0f, 0.0f, 0.0f), 1.0f, 0.001f);

    // degrees / radians
    CHECK_NEAR(degrees(static_cast<float>(M_PI)),  180.0f, 0.001f);
    CHECK_NEAR(degrees(0.0f),                        0.0f, 0.001f);
    CHECK_NEAR(radians(180.0f), static_cast<float>(M_PI), 0.001f);
    CHECK_NEAR(radians(0.0f),                        0.0f, 0.001f);
    CHECK_NEAR(degrees(radians(90.0f)),             90.0f, 0.001f); // round-trip
}

// ---------------------------------------------------------------------------
// Suite 2: FrameStatistics
// ---------------------------------------------------------------------------

static void suite_frame_statistics() {
    TEST_SUITE("frame_statistics");

    // default-constructed — all zero
    umfeld::FrameStatistics s{};
    CHECK(s.framerate          == 0.0f);
    CHECK(s.total_shapes       == 0);
    CHECK(s.opaque_shapes      == 0);
    CHECK(s.transparent_shapes == 0);
    CHECK(s.instanced_shapes   == 0);
    CHECK(s.light_shapes       == 0);
    CHECK(s.stroke_shapes      == 0);
    CHECK(s.line_shapes        == 0);
    CHECK(s.textured_shapes    == 0);
    CHECK(s.draw_calls         == 0u);

    // field assignment
    s.framerate    = 60.0f;
    s.total_shapes = 42;
    s.draw_calls   = 7;
    CHECK_NEAR(s.framerate, 60.0f, 0.001f);
    CHECK(s.total_shapes == 42);
    CHECK(s.draw_calls   == 7u);

    // to_string() contains all expected labels and the assigned value
    const std::string str = s.to_string();
    CHECK(str.find("framerate")    != std::string::npos);
    CHECK(str.find("total_shapes") != std::string::npos);
    CHECK(str.find("draw_calls")   != std::string::npos);
    CHECK(str.find("instanced")    != std::string::npos);
    CHECK(str.find("60")           != std::string::npos); // framerate value present
}

// ---------------------------------------------------------------------------
// Suite 3: UFont — vertex generation and \n line-feed handling
// ---------------------------------------------------------------------------

static void suite_ufont() {
    TEST_SUITE("ufont");
    using namespace umfeld;

    const glm::vec4 white{1.0f, 1.0f, 1.0f, 1.0f};

    // N printable characters → N * 6 vertices (2 triangles each)
    std::vector<Vertex> v1;
    UFont::generate(v1, "ABCD", 0.0f, 0.0f, white);
    CHECK(v1.size() == 4 * 6);

    // \n produces no vertices but offsets the y of subsequent characters
    std::vector<Vertex> v2;
    UFont::generate(v2, "AB\nCD", 0.0f, 0.0f, white);
    CHECK(v2.size() == 4 * 6); // same count as "ABCD" — newline not rendered

    // second line starts at a larger y than the first line
    // first two chars start at y=0, last two chars start at y=char_height
    CHECK(v2[12].position.y > v2[0].position.y);

    // empty string → no vertices
    std::vector<Vertex> v3;
    UFont::generate(v3, "", 0.0f, 0.0f, white);
    CHECK(v3.empty());

    // single newline only → no vertices
    std::vector<Vertex> v4;
    UFont::generate(v4, "\n", 0.0f, 0.0f, white);
    CHECK(v4.empty());
}

// ---------------------------------------------------------------------------
// Suite 4: Audio buffer utilities
// ---------------------------------------------------------------------------

static void suite_audio() {
    TEST_SUITE("audio");
    using namespace umfeld;

    constexpr size_t frames = 4;
    const float left[frames]  = {1.0f, 2.0f, 3.0f, 4.0f};
    const float right[frames] = {5.0f, 6.0f, 7.0f, 8.0f};
    float interleaved[frames * 2] = {};

    // merge_interleaved_stereo: L0 R0 L1 R1 ...
    merge_interleaved_stereo(left, right, interleaved, frames);
    CHECK_NEAR(interleaved[0], 1.0f, 0.001f); // L[0]
    CHECK_NEAR(interleaved[1], 5.0f, 0.001f); // R[0]
    CHECK_NEAR(interleaved[2], 2.0f, 0.001f); // L[1]
    CHECK_NEAR(interleaved[3], 6.0f, 0.001f); // R[1]
    CHECK_NEAR(interleaved[6], 4.0f, 0.001f); // L[3]
    CHECK_NEAR(interleaved[7], 8.0f, 0.001f); // R[3]

    // split_interleaved_stereo: round-trip must reproduce originals
    float l_out[frames] = {};
    float r_out[frames] = {};
    split_interleaved_stereo(l_out, r_out, interleaved, frames);
    for (size_t i = 0; i < frames; ++i) {
        CHECK_NEAR(l_out[i], left[i],  0.001f);
        CHECK_NEAR(r_out[i], right[i], 0.001f);
    }
}

// ---------------------------------------------------------------------------
// Suite 5: Visual rendering tests
//
// Uses SDL software renderer on an in-memory surface — no GPU or display
// needed. SDL_VIDEODRIVER=offscreen is set automatically so these tests
// run in headless CI environments too.
// ---------------------------------------------------------------------------

static void suite_rendering() {
    TEST_SUITE("rendering");

    // Use offscreen video driver so SDL init works without a physical display.
    // 0 = do not override if the caller already set something.
#if defined(__unix__) || defined(__APPLE__)
    setenv("SDL_VIDEODRIVER", "offscreen", 0);
#endif

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SKIP("SDL video init failed — skipping visual tests");
        return;
    }

    constexpr int W = 64, H = 64;
    SDL_Surface*  surface  = SDL_CreateSurface(W, H, SDL_PIXELFORMAT_RGBA8888);
    SDL_Renderer* renderer = surface ? SDL_CreateSoftwareRenderer(surface) : nullptr;
    if (!surface || !renderer) {
        SKIP("SDL software renderer unavailable");
        if (renderer) SDL_DestroyRenderer(renderer);
        if (surface)  SDL_DestroySurface(surface);
        SDL_Quit();
        return;
    }

    auto* g = new umfeld::PGraphicsSDL2D(renderer);
    g->init(nullptr, W, H);

    // helper: read one pixel and assert its RGB values
    auto check_pixel = [&](int x, int y, uint8_t er, uint8_t eg, uint8_t eb) -> bool {
        uint8_t r, gv, b, a;
        SDL_ReadSurfacePixel(surface, x, y, &r, &gv, &b, &a);
        if (r != er || gv != eg || b != eb) {
            fprintf(stderr, "  pixel(%d,%d)  got rgb(%u,%u,%u)  expected rgb(%u,%u,%u)\n",
                    x, y, r, gv, b, er, eg, eb);
            return false;
        }
        return true;
    };

    // --- test: background fills entire surface ---
    g->beginDraw();
    g->background(0, 255, 0);  // green
    g->endDraw();
    SDL_RenderPresent(renderer);
    CHECK(check_pixel(32, 32,  0, 255,  0)); // center
    CHECK(check_pixel( 0,  0,  0, 255,  0)); // top-left corner
    CHECK(check_pixel(63, 63,  0, 255,  0)); // bottom-right corner

    // --- test: filled rect leaves background outside untouched ---
    // rect(x, y, w, h) in CORNER mode: fills (10,10)..(30,30)
    g->beginDraw();
    g->background(0, 0, 0);    // black
    g->fill(255, 0, 0);        // red
    g->noStroke();
    g->rect(10, 10, 20, 20);
    g->endDraw();
    SDL_RenderPresent(renderer);
    CHECK(check_pixel(20, 20, 255,   0,   0)); // inside rect  → red
    CHECK(check_pixel( 5,  5,   0,   0,   0)); // outside rect → black
    CHECK(check_pixel(35, 35,   0,   0,   0)); // outside rect → black

    // --- test: ellipse center pixel is filled ---
    g->beginDraw();
    g->background(0, 0, 0);
    g->fill(0, 0, 255);        // blue
    g->noStroke();
    g->ellipse(32, 32, 20, 20);  // centred at (32,32), radius 10
    g->endDraw();
    SDL_RenderPresent(renderer);
    CHECK(check_pixel(32, 32,   0,   0, 255)); // centre        → blue
    CHECK(check_pixel( 5,  5,   0,   0,   0)); // far outside   → black

    delete g;
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(surface);
    SDL_Quit();
}

// ---------------------------------------------------------------------------

int main() {
    printf("umfeld test suite\n");
    suite_math();
    suite_frame_statistics();
    suite_ufont();
    suite_audio();
    suite_rendering();
    printf("\n%d passed  %d failed  %d skipped\n", s_pass, s_fail, s_skip);
    return s_fail > 0 ? EXIT_FAILURE : EXIT_SUCCESS;
}
