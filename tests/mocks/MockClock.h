/*
 * MockClock - Controllable time for testing
 *
 * Allows tests to control time without depending on system clock.
 */

#pragma once

#include <cstdint>
#include <chrono>

class MockClock {
public:
    static MockClock& instance() {
        static MockClock clock;
        return clock;
    }

    void reset() {
        current_time_ms_ = 0;
        frame_duration_ms_ = 16; // ~60fps default
        frozen_ = false;
        frozen_time_ms_ = 0;
    }

    void setTime(uint64_t ms) {
        if (frozen_) {
            frozen_time_ms_ = ms;
        } else {
            current_time_ms_ = ms;
        }
    }

    void advance(uint64_t delta_ms) {
        if (!frozen_) {
            current_time_ms_ += delta_ms;
        }
    }

    void freeze() {
        if (!frozen_) {
            frozen_ = true;
            frozen_time_ms_ = current_time_ms_;
        }
    }

    void unfreeze() {
        if (frozen_) {
            frozen_ = false;
            current_time_ms_ = frozen_time_ms_;
        }
    }

    uint64_t now() const {
        return frozen_ ? frozen_time_ms_ : current_time_ms_;
    }

    void setFrameDuration(float seconds) {
        frame_duration_ms_ = static_cast<uint64_t>(seconds * 1000.0f);
    }

    float getFrameDuration() const {
        return frame_duration_ms_ / 1000.0f;
    }

    void nextFrame() {
        advance(frame_duration_ms_);
    }

    bool isFrozen() const { return frozen_; }

private:
    MockClock() : current_time_ms_(0), frame_duration_ms_(16), frozen_(false), frozen_time_ms_(0) {}

    uint64_t current_time_ms_;
    uint64_t frame_duration_ms_;
    bool frozen_;
    uint64_t frozen_time_ms_;
};

inline uint64_t mockTimeMs() {
    return MockClock::instance().now();
}
