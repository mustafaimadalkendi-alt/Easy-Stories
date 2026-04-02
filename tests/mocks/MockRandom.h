/*
 * MockRandom - Seeded pseudo-random number generator for reproducible tests
 *
 * Wraps a simple LCG for deterministic sequences.
 */

#pragma once

#include <cstdint>
#include <cstdlib>

class MockRandom {
public:
    static MockRandom& instance() {
        static MockRandom rng;
        return rng;
    }

    void seed(uint32_t s) {
        state_ = s;
    }

    void reset() {
        state_ = 12345; // Default seed
    }

    int nextInt() {
        state_ = state_ * 1103515245 + 12345;
        return static_cast<int>((state_ >> 16) & 0x7FFF);
    }

    int nextInt(int max) {
        return nextInt() % max;
    }

    int nextInt(int min, int max) {
        return min + (nextInt() % (max - min));
    }

    float nextFloat() {
        return static_cast<float>(nextInt()) / 32768.0f;
    }

    float nextFloat(float max) {
        return nextFloat() * max;
    }

    float nextFloat(float min, float max) {
        return min + nextFloat() * (max - min);
    }

private:
    MockRandom() : state_(12345) {}

    uint32_t state_;
};
