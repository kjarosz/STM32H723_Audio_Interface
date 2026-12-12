#pragma once

#include <cstddef>
#include <cstdint>

#include "effect.h"

namespace dsp {

/// Classic flanger: the input is mixed 50/50 with a copy of itself delayed by a
/// time that sweeps slowly up and down. The changing delay produces moving
/// comb-filter notches, which is the "jet plane" whoosh.
///
///   delay(t) = depth * (1 - cos(2*pi*rate*t)) / 2     sweeps 0 .. depth samples
///   out      = 0.5 * in + 0.5 * in[delayed by delay(t)]
///
/// Hand-written stand-in until the Faust version replaces it (phase 2).
class Flanger final : public Effect {
public:
    enum Knob : int {
        kRate = 0,   // LFO speed, 0.1 .. 1 Hz
        kDepth = 1,  // widest delay of the sweep, 10 .. 4094 samples (0.2 .. 85 ms at 48 kHz)
        kKnobCount
    };

    // Deliberately not constexpr/defaulted. A class with virtual functions holds a vtable
    // pointer, which is never zero, so a compile-time-initialised global would land in .data
    // (copying the whole 16 KB delay line from flash at boot). With a runtime constructor the
    // object lives in .bss and the startup code's __libc_init_array sets the vtable pointer.
    Flanger() {}

    void init(float sampleRate) override;
    int knobCount() const override { return kKnobCount; }
    void setKnob(int index, float position) override;
    void process(const float* in, float* out, std::size_t frames) override;

private:
    // Power of two, so wrapping an index is a cheap bit-mask instead of a division.
    static constexpr std::size_t kDelayLineSize = 4096;
    static constexpr std::size_t kDelayLineMask = kDelayLineSize - 1;

    static constexpr float kMinRateHz = 0.1f;
    static constexpr float kMaxRateHz = 1.0f;
    static constexpr float kMinDepthSamples = 10.0f;
    // Leave room for the second sample that linear interpolation reads.
    static constexpr float kMaxDepthSamples = static_cast<float>(kDelayLineSize - 2);

    // A knob that jumps makes the delay jump, which clicks. Glide over ~20 ms instead.
    static constexpr float kSmoothingSeconds = 0.02f;

    /// Sample from `delay` samples ago, blending the two neighbours for fractional delays.
    float readDelayed(float delay) const;

    float delayLine_[kDelayLineSize] = {};
    std::size_t writeIndex_ = 0;

    // Real values are set by init().
    float sampleRate_ = 0.0f;
    float lfoPhase_ = 0.0f;           // 0 .. 1, one full LFO cycle
    float lfoPhaseIncrement_ = 0.0f;  // rate / sampleRate
    float depthTarget_ = 0.0f;        // samples
    float depth_ = 0.0f;              // samples, glides towards depthTarget_
    float smoothingCoeff_ = 0.0f;
};

}  // namespace dsp
