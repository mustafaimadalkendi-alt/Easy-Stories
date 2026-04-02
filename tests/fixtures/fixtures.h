/*
 * Test Fixtures - Embedded test data
 */

#pragma once

#include <cstddef>
#include <cstdint>

namespace TestFixtures {

// 8x8 red PNG (minimal valid PNG)
extern const uint8_t kImageRed8x8[];
extern const size_t kImageRed8x8Size;

// 8x8 green PNG
extern const uint8_t kImageGreen8x8[];
extern const size_t kImageGreen8x8Size;

// 8x8 blue PNG
extern const uint8_t kImageBlue8x8[];
extern const size_t kImageBlue8x8Size;

// 8x8 white PNG
extern const uint8_t kImageWhite8x8[];
extern const size_t kImageWhite8x8Size;

// 1kHz sine wave, 44100Hz, 0.1s, mono, float32
extern const float kAudioSine1kHz[];
extern const size_t kAudioSine1kHzFrames;

} // namespace TestFixtures
