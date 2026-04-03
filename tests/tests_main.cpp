/*
 * Umfeld Test Suite - Main Entry Point
 */

#include "TestHarness.h"

// Unit tests
#include "unit/test_math.cpp"
#include "unit/test_color.cpp"
#include "unit/test_noise.cpp"
#include "unit/test_audio_buffer.cpp"
#include "unit/test_vertex.cpp"
#include "unit/test_triangulator.cpp"
#include "unit/test_ushape.cpp"
#include "unit/test_frame_statistics.cpp"

// Integration tests
#include "integration/test_pgraphics.cpp"
#include "integration/test_callbacks.cpp"
#include "integration/test_renderers.cpp"

TEST_MAIN()
