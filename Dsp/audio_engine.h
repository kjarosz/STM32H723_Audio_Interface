#pragma once

#include <cstddef>
#include <cstdint>

#include "effect.h"

namespace dsp {

/// Sits between the codec's 16-bit samples and an Effect:
///   int16 in -> float -> effect -> bypass crossfade -> int16 out (saturating)
///
/// Hardware-independent: the firmware feeds it DMA buffers; a PC test program
/// can feed it WAV file samples and get bit-identical results.
class AudioEngine {
public:
    /// Longest block handled in one go. Longer calls to process() are split.
    static constexpr std::size_t kMaxBlockFrames = 256;

    /// Bypass on/off fades over this long, so the footswitch doesn't click.
    static constexpr float kBypassFadeSeconds = 0.005f;

    /// `effect` may be null (plain pass-through). Calls effect->init().
    void init(float sampleRate, Effect* effect);

    void setKnob(int index, float position);

    void setBypassed(bool bypassed) { effectOn_ = !bypassed; }
    bool bypassed() const { return !effectOn_; }

    /// Process `frames` mono samples. The effect always runs, even when bypassed, so
    /// its state (LFO, delay lines, reverb tails) stays continuous when switched back on.
    void process(const int16_t* in, int16_t* out, std::size_t frames);

private:
    void processChunk(const int16_t* in, int16_t* out, std::size_t frames);

    Effect* effect_ = nullptr;
    // Zero-initialised members keep the object (and its buffers) in .bss, not .data.
    bool effectOn_ = false;
    float wetAmount_ = 0.0f;   // 0 = dry (bypassed) .. 1 = fully through the effect
    float fadeStep_ = 0.0f;    // change of wetAmount_ per sample while fading, set by init()

    float dry_[kMaxBlockFrames] = {};
    float wet_[kMaxBlockFrames] = {};
};

}  // namespace dsp
