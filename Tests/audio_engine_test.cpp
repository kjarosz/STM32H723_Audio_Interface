// Unit tests for dsp::AudioEngine: int16 <-> float conversion, saturation, bypass crossfade,
// knob handling and block splitting. Most use tiny fake effects whose output is obvious.

#include "audio_engine.h"

#include <algorithm>
#include <cstdlib>
#include <numeric>

#include "doctest.h"
#include "effects/flanger.h"
#include "signals.h"
#include "test_helpers.h"

using dsp::AudioEngine;
using test::kSampleRate;

namespace {

/// Multiplies by a fixed gain.
class Gain final : public dsp::Effect {
public:
    explicit Gain(float gain) : gain_(gain) {}
    void init(float) override {}
    int knobCount() const override { return 0; }
    void setKnob(int, float) override {}
    void process(const float* in, float* out, std::size_t frames) override {
        for (std::size_t i = 0; i < frames; ++i) out[i] = gain_ * in[i];
    }

private:
    float gain_;
};

/// Outputs silence, and records what the engine asked of it.
class Recorder final : public dsp::Effect {
public:
    void init(float sampleRate) override { initRate = sampleRate; }
    int knobCount() const override { return 3; }
    void setKnob(int index, float position) override {
        knobs[index] = position;
        ++knobCalls;
    }
    void process(const float*, float* out, std::size_t frames) override {
        std::fill(out, out + frames, 0.0f);
        framesProcessed += frames;
        largestBlock = std::max(largestBlock, frames);
    }

    float initRate = 0.0f;
    float knobs[3] = {-1, -1, -1};
    int knobCalls = 0;
    std::size_t framesProcessed = 0;
    std::size_t largestBlock = 0;
};

AudioEngine engine;  // two 256-sample float buffers: keep them off the stack

std::vector<int16_t> run(const std::vector<int16_t>& in, std::size_t blockFrames = 32) {
    std::vector<int16_t> out(in.size());
    for (std::size_t pos = 0; pos < in.size(); pos += blockFrames) {
        engine.process(&in[pos], &out[pos], std::min(blockFrames, in.size() - pos));
    }
    return out;
}

/// Every int16 value once, from -32768 to 32767.
std::vector<int16_t> allSampleValues() {
    std::vector<int16_t> v(65536);
    std::iota(v.begin(), v.end(), INT16_MIN);
    return v;
}

}  // namespace

TEST_CASE("engine: with no effect, every sample value passes through unchanged") {
    // Checks the int16 -> float -> int16 round trip is exact.
    engine.setBypassed(false);
    engine.init(kSampleRate, nullptr);
    const auto in = allSampleValues();
    CHECK(run(in) == in);
}

TEST_CASE("engine: a unity-gain effect is bit-exact") {
    Gain unity(1.0f);
    engine.setBypassed(false);
    engine.init(kSampleRate, &unity);
    const auto in = allSampleValues();
    CHECK(run(in) == in);
}

TEST_CASE("engine: when bypassed from the start, output is the dry input exactly") {
    Gain invert(-1.0f);
    engine.setBypassed(true);
    engine.init(kSampleRate, &invert);
    const auto in = allSampleValues();
    CHECK(run(in) == in);
}

TEST_CASE("engine: overload saturates instead of wrapping around") {
    // Wrapping would turn +32767 + 1 into -32768: a full-scale pop.
    Gain loud(4.0f);
    engine.setBypassed(false);
    engine.init(kSampleRate, &loud);
    const auto out = run({100, -100, 8191, 8192, 16000, -8192, -8193, -16000, INT16_MAX, INT16_MIN});
    CHECK(out == std::vector<int16_t>{400, -400, 32764, INT16_MAX, INT16_MAX, INT16_MIN, INT16_MIN, INT16_MIN,
                                      INT16_MAX, INT16_MIN});
}

TEST_CASE("engine: float to int16 rounds to nearest, halves away from zero") {
    Gain half(0.5f);
    engine.setBypassed(false);
    engine.init(kSampleRate, &half);
    const auto out = run({0, 1, 2, 3, -1, -2, -3, 101});
    CHECK(out == std::vector<int16_t>{0, 1, 1, 2, -1, -1, -2, 51});
}

TEST_CASE("engine: footswitch crossfades over 5 ms instead of clicking") {
    // Dry is +0.5, wet (inverted) is -0.5. Switching must move between them in a straight
    // line over kBypassFadeSeconds (240 samples at 48 kHz), never in one jump.
    const std::size_t fade = static_cast<std::size_t>(std::lround(AudioEngine::kBypassFadeSeconds * kSampleRate));
    const int maxStep = 32768 / static_cast<int>(fade) + 2;
    Gain invert(-1.0f);
    engine.setBypassed(true);
    engine.init(kSampleRate, &invert);
    const std::vector<int16_t> dc(2 * fade, 16384);
    CHECK(run(dc) == dc);

    auto checkFade = [&](const std::vector<int16_t>& out, int16_t from, int16_t to) {
        CHECK(out.front() != to);
        CHECK(out[fade - 1] == to);  // arrived within the fade time...
        CHECK(std::all_of(out.begin() + static_cast<std::ptrdiff_t>(fade), out.end(),
                          [&](int16_t s) { return s == to; }));  // ...and stays there
        int previous = from;
        for (const int16_t s : out) {
            CHECK(std::abs(s - previous) <= maxStep);
            CHECK((to > from ? s >= previous : s <= previous));  // no wobble on the way
            previous = s;
        }
    };

    SUBCASE("on, then off again") {
        engine.setBypassed(false);
        checkFade(run(dc), 16384, -16384);
        engine.setBypassed(true);
        checkFade(run(dc), -16384, 16384);
    }
}

TEST_CASE("engine: the effect keeps running while bypassed") {
    // So an LFO or a reverb tail carries on and switching back on doesn't restart it.
    Recorder recorder;
    engine.setBypassed(true);
    engine.init(kSampleRate, &recorder);
    run(std::vector<int16_t>(1000, 0));
    CHECK(recorder.framesProcessed == 1000);
}

TEST_CASE("engine: long blocks are split into chunks the engine can hold") {
    Recorder recorder;
    engine.init(kSampleRate, &recorder);
    run(std::vector<int16_t>(1000, 0), 1000);
    CHECK(recorder.framesProcessed == 1000);
    CHECK(recorder.largestBlock == AudioEngine::kMaxBlockFrames);
}

TEST_CASE("engine: splitting does not change the output") {
    static dsp::Flanger flanger;
    const auto in = host::toInt16(host::noise(test::seconds(0.5f), 0.5f, 5));
    auto render = [&](std::size_t block) {
        engine.setBypassed(false);
        engine.init(kSampleRate, &flanger);
        engine.setKnob(dsp::Flanger::kRate, 0.8f);
        engine.setKnob(dsp::Flanger::kDepth, 0.3f);
        return run(in, block);
    };
    const auto reference = render(1);
    CHECK(render(32) == reference);
    CHECK(render(in.size()) == reference);
}

TEST_CASE("engine: knob positions are clamped to 0..1 and unknown knobs ignored") {
    Recorder recorder;
    engine.init(kSampleRate, &recorder);
    CHECK(recorder.initRate == kSampleRate);

    engine.setKnob(0, 2.0f);
    engine.setKnob(1, -0.5f);
    engine.setKnob(2, 0.25f);
    CHECK(recorder.knobs[0] == 1.0f);
    CHECK(recorder.knobs[1] == 0.0f);
    CHECK(recorder.knobs[2] == 0.25f);

    engine.setKnob(3, 0.5f);   // the recorder only has three knobs
    engine.setKnob(-1, 0.5f);
    CHECK(recorder.knobCalls == 3);
}

TEST_CASE("engine: knobs are ignored without an effect") {
    engine.init(kSampleRate, nullptr);
    engine.setKnob(0, 0.5f);  // must not crash
    CHECK(run({1, 2, 3}) == std::vector<int16_t>{1, 2, 3});
}
