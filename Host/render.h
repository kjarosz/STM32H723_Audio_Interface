#pragma once

#include <array>
#include <cstddef>
#include <string>

#include "effect.h"
#include "wav.h"

namespace host {

/// Every effect the host tools know about, by name. To add an effect, add a line to the
/// table in render.cpp.
struct EffectInfo {
    const char* name;
    dsp::Effect* effect;  // a static instance; render() re-initialises it each time
    std::array<const char*, dsp::kMaxKnobs> knobNames;
};

/// Null if there is no effect with that name.
const EffectInfo* findEffect(const std::string& name);

/// All effects, for listing them.
const EffectInfo* effectsBegin();
const EffectInfo* effectsEnd();

/// What a pedal player does during one recording: knob positions (each may glide from
/// `start` to `end` over the whole recording) and the footswitch.
struct RenderSettings {
    struct Knob {
        float start = 0.5f;
        float end = 0.5f;
    };
    std::array<Knob, dsp::kMaxKnobs> knobs{};
    bool bypassed = false;

    /// Same as the firmware (App/app.cpp): knobs are read once per block of this many frames.
    std::size_t blockFrames = 32;
};

/// Runs `in` through dsp::AudioEngine and `effect` (null = no effect), exactly the way the
/// firmware does: int16 in, int16 out, knobs updated once per block.
Audio render(dsp::Effect* effect, const Audio& in, const RenderSettings& settings);

}  // namespace host
