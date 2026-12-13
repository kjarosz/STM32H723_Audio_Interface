// Unit tests for dsp::Flanger: feed it signals whose correct output is known, and check
// properties that must hold for any input and any knob setting.

#include "effects/flanger.h"

#include "doctest.h"
#include "signals.h"
#include "test_helpers.h"

using dsp::Flanger;
using test::kSampleRate;

namespace {

// Longest delay the flanger may use, plus the extra sample linear interpolation reads.
constexpr std::size_t kLongestEcho = 4095;

Flanger& makeFlanger(float rate, float depth) {
    static Flanger flanger;  // 16 KB delay line: keep it off the stack
    flanger.init(kSampleRate);
    flanger.setKnob(Flanger::kRate, rate);
    flanger.setKnob(Flanger::kDepth, depth);
    return flanger;
}

}  // namespace

TEST_CASE("flanger: reports its knobs") {
    Flanger& f = makeFlanger(0.5f, 0.5f);
    CHECK(f.knobCount() == 2);
}

TEST_CASE("flanger: silence in gives exact silence out") {
    // Catches uninitialised state, DC offsets and denormal/NaN leaks.
    const float settings[][2] = {{0, 0}, {0.5f, 0.5f}, {1, 1}};
    for (const auto& s : settings) {
        CAPTURE(s[0]);
        CAPTURE(s[1]);
        Flanger& f = makeFlanger(s[0], s[1]);
        const auto out = test::process(f, std::vector<float>(test::seconds(1.0f), 0.0f));
        CHECK(test::maxAbs(out) == 0.0f);
    }
}

TEST_CASE("flanger: DC passes at unity gain") {
    // 0.5 * dry + 0.5 * delayed copy of a constant = the constant.
    Flanger& f = makeFlanger(1.0f, 1.0f);
    const auto out = test::process(f, host::constant(test::seconds(1.0f), 0.5f));
    for (std::size_t n = kLongestEcho + 1; n < out.size(); ++n) {
        REQUIRE(out[n] == doctest::Approx(0.5f).epsilon(1e-6));
    }
}

TEST_CASE("flanger: impulse response ends within the delay line") {
    // Whatever the knobs, the flanger only remembers kLongestEcho samples: an impulse
    // must be completely gone after that. Anything later means feedback or a buffer bug.
    const float depths[] = {0.0f, 0.5f, 1.0f};
    for (const float depth : depths) {
        CAPTURE(depth);
        Flanger& f = makeFlanger(1.0f, depth);
        const auto out = test::process(f, host::impulse(3 * kLongestEcho));
        CHECK(out[0] > 0.0f);
        CHECK(test::maxAbs(out, kLongestEcho + 1) == 0.0f);
    }
}

TEST_CASE("flanger: at the top of the sweep the echo is `depth` samples late") {
    // Slowest rate (0.1 Hz) and shallowest depth (10 samples). Half an LFO cycle (5 s) in, the
    // raised-cosine sweep is at its peak, where it barely moves: an impulse then comes out
    // as two half-height clicks exactly 10 samples apart.
    Flanger& f = makeFlanger(0.0f, 0.0f);
    test::process(f, std::vector<float>(test::seconds(5.0f), 0.0f));

    const auto out = test::process(f, host::impulse(40));
    CHECK(out[0] == doctest::Approx(0.5f).epsilon(0.01));
    CHECK(out[10] == doctest::Approx(0.5f).epsilon(0.02));
    for (std::size_t n = 1; n < out.size(); ++n) {
        if (n == 10) continue;
        CAPTURE(n);
        CHECK(std::fabs(out[n]) < 0.01f);
    }
}

TEST_CASE("flanger: output stays finite and bounded, even with knobs jumping around") {
    // Full-scale noise, and both knobs jump to a random spot every block. The output is
    // half dry plus half an interpolation of past input, so it can never exceed full scale.
    Flanger& f = makeFlanger(0.5f, 0.5f);
    host::Random random(7);
    const auto in = host::noise(test::seconds(10.0f), 1.0f, 99);
    std::vector<float> out(in.size());
    for (std::size_t pos = 0; pos < in.size(); pos += 32) {
        f.setKnob(Flanger::kRate, random.unipolar());
        f.setKnob(Flanger::kDepth, random.unipolar());
        f.process(&in[pos], &out[pos], std::min<std::size_t>(32, in.size() - pos));
    }
    CHECK(test::allFinite(out));
    CHECK(test::maxAbs(out) <= 1.0f);
}

TEST_CASE("flanger: block size does not change the output") {
    // The pedal uses 32-frame blocks, but the result must not depend on that: state carried
    // between calls (write index, LFO phase, smoothing) has to be exactly continuous.
    const auto in = host::noise(test::seconds(1.0f), 0.5f, 3);
    const auto reference = test::process(makeFlanger(0.7f, 0.6f), in, in.size());

    const std::size_t blockSizes[] = {1, 7, 32, 256, 1000};
    for (const std::size_t block : blockSizes) {
        CAPTURE(block);
        const auto out = test::process(makeFlanger(0.7f, 0.6f), in, block);
        CHECK(out == reference);
    }
}

TEST_CASE("flanger: knob jumps glide instead of clicking") {
    // A 100 Hz sine at half scale changes by at most ~0.0065 per sample. If a knob jump made
    // the delay jump, the output would step by up to ~0.5 in one sample: a click. With the
    // 20 ms smoothing, the step stays a small multiple of the sine's own slope.
    constexpr float kMaxAllowedStep = 0.05f;
    const auto in = host::sine(test::seconds(2.0f), 100.0f, kSampleRate, 0.5f);
    const std::size_t half = in.size() / 2;

    SUBCASE("depth: minimum to maximum") {
        Flanger& f = makeFlanger(0.5f, 0.0f);
        std::vector<float> out(in.size());
        f.process(in.data(), out.data(), half);
        f.setKnob(Flanger::kDepth, 1.0f);
        f.process(in.data() + half, out.data() + half, in.size() - half);
        CHECK(test::maxStep(out) < kMaxAllowedStep);
    }
    SUBCASE("rate: minimum to maximum") {
        Flanger& f = makeFlanger(0.0f, 1.0f);
        std::vector<float> out(in.size());
        f.process(in.data(), out.data(), half);
        f.setKnob(Flanger::kRate, 1.0f);
        f.process(in.data() + half, out.data() + half, in.size() - half);
        CHECK(test::maxStep(out) < kMaxAllowedStep);
    }
}

TEST_CASE("flanger: init() clears the previous sound") {
    Flanger& f = makeFlanger(0.5f, 1.0f);
    test::process(f, host::noise(test::seconds(0.5f)));
    f.init(kSampleRate);
    const auto out = test::process(f, std::vector<float>(kLongestEcho * 2, 0.0f));
    CHECK(test::maxAbs(out) == 0.0f);
}
