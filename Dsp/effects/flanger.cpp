#include "effects/flanger.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace dsp {

namespace {
constexpr float kTwoPi = 6.28318530717958647692f;

float lerp(float a, float b, float t) { return a + t * (b - a); }
}  // namespace

void Flanger::init(float sampleRate) {
    sampleRate_ = sampleRate;
    std::fill(std::begin(delayLine_), std::end(delayLine_), 0.0f);
    writeIndex_ = 0;
    lfoPhase_ = 0.0f;
    lfoPhaseIncrement_ = kMinRateHz / sampleRate_;
    depthTarget_ = depth_ = kMinDepthSamples;
    // One-pole smoother: each sample covers this fraction of the remaining distance.
    smoothingCoeff_ = 1.0f - std::exp(-1.0f / (kSmoothingSeconds * sampleRate_));
}

void Flanger::setKnob(int index, float position) {
    switch (index) {
    case kRate:
        // Changing the increment (not the phase) keeps the sweep continuous: no jump.
        lfoPhaseIncrement_ = lerp(kMinRateHz, kMaxRateHz, position) / sampleRate_;
        break;
    case kDepth:
        depthTarget_ = lerp(kMinDepthSamples, kMaxDepthSamples, position);
        break;
    default:
        break;
    }
}

float Flanger::readDelayed(float delay) const {
    const std::size_t whole = static_cast<std::size_t>(delay);
    const float fraction = delay - static_cast<float>(whole);
    // Unsigned subtraction wraps around, and the mask brings it back into the buffer.
    const float newer = delayLine_[(writeIndex_ - whole) & kDelayLineMask];
    const float older = delayLine_[(writeIndex_ - whole - 1) & kDelayLineMask];
    return lerp(newer, older, fraction);
}

void Flanger::process(const float* in, float* out, std::size_t frames) {
    for (std::size_t n = 0; n < frames; ++n) {
        depth_ += smoothingCoeff_ * (depthTarget_ - depth_);

        // Raised cosine: starts at 0, peaks at `depth_` half way through the cycle.
        const float delay = 0.5f * depth_ * (1.0f - std::cos(kTwoPi * lfoPhase_));

        delayLine_[writeIndex_] = in[n];
        out[n] = 0.5f * in[n] + 0.5f * readDelayed(delay);
        writeIndex_ = (writeIndex_ + 1) & kDelayLineMask;

        lfoPhase_ += lfoPhaseIncrement_;
        if (lfoPhase_ >= 1.0f) {
            lfoPhase_ -= 1.0f;
        }
    }
}

}  // namespace dsp
