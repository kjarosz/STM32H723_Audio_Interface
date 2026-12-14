#include "signals.h"

#include <algorithm>
#include <cmath>

namespace host {

namespace {
constexpr double kTwoPi = 6.28318530717958647692;
}

std::vector<float> impulse(std::size_t frames, float amplitude) {
    std::vector<float> out(frames, 0.0f);
    if (frames > 0) out[0] = amplitude;
    return out;
}

std::vector<float> constant(std::size_t frames, float value) { return std::vector<float>(frames, value); }

std::vector<float> sine(std::size_t frames, float frequencyHz, float sampleRate, float amplitude) {
    std::vector<float> out(frames);
    const double cyclesPerSample = static_cast<double>(frequencyHz) / static_cast<double>(sampleRate);
    for (std::size_t n = 0; n < frames; ++n) {
        out[n] = amplitude * static_cast<float>(std::sin(kTwoPi * cyclesPerSample * static_cast<double>(n)));
    }
    return out;
}

std::vector<float> noise(std::size_t frames, float amplitude, uint32_t seed) {
    Random random(seed);
    std::vector<float> out(frames);
    for (float& s : out) s = amplitude * random.bipolar();
    return out;
}

std::vector<int16_t> toInt16(const std::vector<float>& samples) {
    std::vector<int16_t> out(samples.size());
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const float scaled = std::round(samples[i] * 32768.0f);
        out[i] = static_cast<int16_t>(std::clamp(scaled, -32768.0f, 32767.0f));
    }
    return out;
}

Audio testSignal() {
    constexpr int kRate = 48000;
    Audio audio;
    audio.sampleRate = kRate;
    std::vector<float> s;

    // Sawtooth chord. Computed from the sample index in double precision (no running phase
    // accumulator), so every platform gets the same samples after rounding to int16.
    const double freqs[] = {110.0, 164.81, 220.0};
    for (int n = 0; n < kRate * 3 / 2; ++n) {
        double sum = 0.0;
        for (const double f : freqs) {
            const double phase = std::fmod(f * n / kRate, 1.0);
            sum += 2.0 * phase - 1.0;
        }
        s.push_back(static_cast<float>(0.25 * sum));
    }

    const std::vector<float> hiss = noise(kRate, 0.5f, 12345);
    s.insert(s.end(), hiss.begin(), hiss.end());

    for (int n = 0; n < kRate / 2; ++n) {
        s.push_back(n % (kRate / 10) == 0 ? 0.8f : 0.0f);
    }

    // Short fades in and out so the signal itself doesn't start or end with a click.
    constexpr int kFade = kRate / 200;
    const int chordEnd = kRate * 3 / 2;
    for (int n = 0; n < kFade; ++n) {
        const float g = static_cast<float>(n) / kFade;
        s[n] *= g;
        s[chordEnd - 1 - n] *= g;
        s[chordEnd + n] *= g;
        s[chordEnd + kRate - 1 - n] *= g;
    }

    audio.samples = toInt16(s);
    return audio;
}

}  // namespace host
