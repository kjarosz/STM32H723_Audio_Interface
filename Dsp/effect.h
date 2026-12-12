#pragma once

#include <cstddef>

namespace dsp {

/// Upper bound on knobs any effect may use (the pedal has room for six pots).
constexpr int kMaxKnobs = 6;

/// One audio effect. Everything behind this interface is plain C++: no HAL, no
/// CMSIS, no interrupts, so it builds and behaves the same on a PC.
///
/// The firmware calls, all from the main loop (never from an interrupt):
///   init()    once, before anything else
///   setKnob() whenever it likes, typically once per block
///   process() once per audio block
class Effect {
public:
    /// Reset all state for the given sample rate in Hz.
    virtual void init(float sampleRate) = 0;

    /// How many knobs this effect reads, from 0 to kMaxKnobs.
    virtual int knobCount() const = 0;

    /// Knob position from 0.0 (fully counter-clockwise) to 1.0 (fully clockwise).
    /// The effect maps it onto its own parameter range and smooths it as needed,
    /// so it is fine to call this with the same value every block.
    virtual void setKnob(int index, float position) = 0;

    /// Process `frames` mono samples in the range [-1, 1]. `in` and `out` never overlap.
    virtual void process(const float* in, float* out, std::size_t frames) = 0;

protected:
    // Effects are statically allocated and never deleted through this interface.
    ~Effect() = default;
};

}  // namespace dsp
