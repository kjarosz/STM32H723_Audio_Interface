#pragma once

// Small helpers shared by the test files.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "effect.h"

namespace test {

constexpr float kSampleRate = 48000.0f;

/// Runs `in` through `effect` in blocks of `blockFrames`, the way the engine would.
inline std::vector<float> process(dsp::Effect& effect, const std::vector<float>& in, std::size_t blockFrames = 32) {
    std::vector<float> out(in.size());
    for (std::size_t pos = 0; pos < in.size(); pos += blockFrames) {
        const std::size_t n = std::min(blockFrames, in.size() - pos);
        effect.process(&in[pos], &out[pos], n);
    }
    return out;
}

inline float maxAbs(const std::vector<float>& s, std::size_t from = 0) {
    float m = 0.0f;
    for (std::size_t i = from; i < s.size(); ++i) m = std::max(m, std::fabs(s[i]));
    return m;
}

/// Largest jump between neighbouring samples. A click shows up as a jump far bigger than
/// the signal's own steepest slope.
inline float maxStep(const std::vector<float>& s) {
    float m = 0.0f;
    for (std::size_t i = 1; i < s.size(); ++i) m = std::max(m, std::fabs(s[i] - s[i - 1]));
    return m;
}

inline bool allFinite(const std::vector<float>& s) {
    return std::all_of(s.begin(), s.end(), [](float x) { return std::isfinite(x); });
}

inline std::size_t seconds(float s) { return static_cast<std::size_t>(s * kSampleRate); }

}  // namespace test
