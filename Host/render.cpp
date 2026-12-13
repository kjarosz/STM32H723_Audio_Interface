#include "render.h"

#include <algorithm>
#include <iterator>

#include "audio_engine.h"
#include "effects/flanger.h"

namespace host {

namespace {

dsp::Flanger flanger;

const EffectInfo kEffects[] = {
    {"flanger", &flanger, {"rate", "depth"}},
};

// AudioEngine holds two float buffers; keep it off the stack like the firmware does.
dsp::AudioEngine engine;

}  // namespace

const EffectInfo* findEffect(const std::string& name) {
    for (const EffectInfo& info : kEffects) {
        if (name == info.name) return &info;
    }
    return nullptr;
}

const EffectInfo* effectsBegin() { return std::begin(kEffects); }
const EffectInfo* effectsEnd() { return std::end(kEffects); }

Audio render(dsp::Effect* effect, const Audio& in, const RenderSettings& settings) {
    Audio out;
    out.sampleRate = in.sampleRate;
    out.samples.resize(in.samples.size());

    // The firmware does the same at power-up: bypass state and knobs first, then audio.
    engine.setBypassed(settings.bypassed);
    engine.init(static_cast<float>(in.sampleRate), effect);

    const std::size_t total = in.samples.size();
    const std::size_t block = std::max<std::size_t>(1, settings.blockFrames);
    for (std::size_t pos = 0; pos < total; pos += block) {
        const float progress = total > 1 ? static_cast<float>(pos) / static_cast<float>(total - 1) : 0.0f;
        for (int k = 0; k < dsp::kMaxKnobs; ++k) {
            const RenderSettings::Knob& knob = settings.knobs[static_cast<std::size_t>(k)];
            engine.setKnob(k, knob.start + progress * (knob.end - knob.start));
        }
        const std::size_t n = std::min(block, total - pos);
        engine.process(&in.samples[pos], &out.samples[pos], n);
    }
    return out;
}

}  // namespace host
