#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "wav.h"

namespace host {

/// Small deterministic random generator (xorshift32). Unlike std::uniform_real_distribution,
/// it gives the same numbers with every compiler and standard library, so outputs built on it
/// can be compared across machines.
class Random {
public:
    explicit Random(uint32_t seed = 1) : state_(seed != 0 ? seed : 1) {}

    uint32_t next() {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;
        return state_;
    }

    /// Uniform in [-1, 1).
    float bipolar() { return static_cast<float>(next() >> 8) / 8388608.0f - 1.0f; }

    /// Uniform in [0, 1).
    float unipolar() { return static_cast<float>(next() >> 8) / 16777216.0f; }

private:
    uint32_t state_;
};

// Float signals in [-1, 1], for testing an Effect directly.
std::vector<float> impulse(std::size_t frames, float amplitude = 1.0f);
std::vector<float> constant(std::size_t frames, float value);
std::vector<float> sine(std::size_t frames, float frequencyHz, float sampleRate, float amplitude = 1.0f);
std::vector<float> noise(std::size_t frames, float amplitude = 1.0f, uint32_t seed = 1);

/// The standard input for golden files and listening tests, at 48 kHz:
///   0.0 - 1.5 s  sawtooth chord (A2 + E3 + A3): rich in harmonics, so comb filtering is easy to hear
///   1.5 - 2.5 s  white noise: the classic way to hear a flanger's sweep
///   2.5 - 3.0 s  clicks every 100 ms: shows the delay taps and any ringing
Audio testSignal();

/// Float [-1, 1] <-> the codec's int16 samples, the same way AudioEngine converts them.
std::vector<int16_t> toInt16(const std::vector<float>& samples);

}  // namespace host
