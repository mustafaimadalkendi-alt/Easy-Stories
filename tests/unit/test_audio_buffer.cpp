/*
 * Audio Buffer Utility Tests
 */

#include "../TestHarness.h"
#include "PAudio.h"

TEST(AudioBuffer, MergeInterleavedStereo) {
    constexpr size_t frames = 4;
    const float left[frames]  = {1.0f, 2.0f, 3.0f, 4.0f};
    const float right[frames] = {5.0f, 6.0f, 7.0f, 8.0f};
    float interleaved[frames * 2] = {};

    umfeld::merge_interleaved_stereo(left, right, interleaved, frames);
    
    CHECK_NEAR(interleaved[0], 1.0f, 0.001f);
    CHECK_NEAR(interleaved[1], 5.0f, 0.001f);
    CHECK_NEAR(interleaved[2], 2.0f, 0.001f);
    CHECK_NEAR(interleaved[3], 6.0f, 0.001f);
    CHECK_NEAR(interleaved[4], 3.0f, 0.001f);
    CHECK_NEAR(interleaved[5], 7.0f, 0.001f);
    CHECK_NEAR(interleaved[6], 4.0f, 0.001f);
    CHECK_NEAR(interleaved[7], 8.0f, 0.001f);
}

TEST(AudioBuffer, SplitInterleavedStereo) {
    constexpr size_t frames = 4;
    const float left[frames]  = {1.0f, 2.0f, 3.0f, 4.0f};
    const float right[frames] = {5.0f, 6.0f, 7.0f, 8.0f};
    float interleaved[frames * 2] = {};
    float left_out[frames] = {};
    float right_out[frames] = {};

    umfeld::merge_interleaved_stereo(left, right, interleaved, frames);
    umfeld::split_interleaved_stereo(left_out, right_out, interleaved, frames);

    for (size_t i = 0; i < frames; i++) {
        CHECK_NEAR(left_out[i], left[i], 0.001f);
        CHECK_NEAR(right_out[i], right[i], 0.001f);
    }
}

TEST(AudioBuffer, MergeInterleavedStereoRoundTrip) {
    constexpr size_t frames = 8;
    const float left[frames]  = {0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f, 0.7f, 0.8f};
    const float right[frames] = {0.9f, 0.8f, 0.7f, 0.6f, 0.5f, 0.4f, 0.3f, 0.2f};
    float interleaved[frames * 2] = {};
    float left_out[frames] = {};
    float right_out[frames] = {};

    umfeld::merge_interleaved_stereo(left, right, interleaved, frames);
    umfeld::split_interleaved_stereo(left_out, right_out, interleaved, frames);

    for (size_t i = 0; i < frames; i++) {
        CHECK_NEAR(left_out[i], left[i], 0.001f);
        CHECK_NEAR(right_out[i], right[i], 0.001f);
    }
}

TEST(AudioBuffer, ZeroInput) {
    constexpr size_t frames = 4;
    const float left[frames]  = {0.0f, 0.0f, 0.0f, 0.0f};
    const float right[frames] = {0.0f, 0.0f, 0.0f, 0.0f};
    float interleaved[frames * 2] = {};

    umfeld::merge_interleaved_stereo(left, right, interleaved, frames);

    for (size_t i = 0; i < frames * 2; i++) {
        CHECK_NEAR(interleaved[i], 0.0f, 0.001f);
    }
}

TEST(AudioBuffer, SingleFrame) {
    constexpr size_t frames = 1;
    const float left[frames]  = {0.5f};
    const float right[frames] = {0.75f};
    float interleaved[frames * 2] = {};

    umfeld::merge_interleaved_stereo(left, right, interleaved, frames);

    CHECK_NEAR(interleaved[0], 0.5f, 0.001f);
    CHECK_NEAR(interleaved[1], 0.75f, 0.001f);
}
