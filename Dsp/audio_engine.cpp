#include "audio_engine.h"

#include <algorithm>

namespace dsp {

namespace {

constexpr float kInt16ToFloat = 1.0f / 32768.0f;

int16_t toInt16(float sample) {
    // Saturate instead of wrapping around: wrapping turns a slight overload into a loud pop.
    const float scaled = sample * 32768.0f;
    if (scaled >= 32767.0f) return INT16_MAX;
    if (scaled <= -32768.0f) return INT16_MIN;
    // Round to nearest (a plain cast truncates towards zero, which adds a small distortion).
    return static_cast<int16_t>(scaled >= 0.0f ? scaled + 0.5f : scaled - 0.5f);
}

}  // namespace

void AudioEngine::init(float sampleRate, Effect* effect) {
    effect_ = effect;
    fadeStep_ = 1.0f / (kBypassFadeSeconds * sampleRate);
    wetAmount_ = effectOn_ ? 1.0f : 0.0f;
    if (effect_ != nullptr) {
        effect_->init(sampleRate);
    }
}

void AudioEngine::setKnob(int index, float position) {
    if (effect_ != nullptr && index >= 0 && index < effect_->knobCount()) {
        effect_->setKnob(index, std::clamp(position, 0.0f, 1.0f));
    }
}

void AudioEngine::process(const int16_t* in, int16_t* out, std::size_t frames) {
    while (frames > 0) {
        const std::size_t n = std::min(frames, kMaxBlockFrames);
        processChunk(in, out, n);
        in += n;
        out += n;
        frames -= n;
    }
}

void AudioEngine::processChunk(const int16_t* in, int16_t* out, std::size_t frames) {
    for (std::size_t i = 0; i < frames; ++i) {
        dry_[i] = static_cast<float>(in[i]) * kInt16ToFloat;
    }

    if (effect_ != nullptr) {
        effect_->process(dry_, wet_, frames);
    } else {
        std::copy(dry_, dry_ + frames, wet_);
    }

    const float target = effectOn_ ? 1.0f : 0.0f;
    for (std::size_t i = 0; i < frames; ++i) {
        // Move wetAmount_ towards the target by one step per sample (a linear crossfade).
        if (wetAmount_ < target) {
            wetAmount_ = std::min(target, wetAmount_ + fadeStep_);
        } else if (wetAmount_ > target) {
            wetAmount_ = std::max(target, wetAmount_ - fadeStep_);
        }
        const float mixed = dry_[i] + wetAmount_ * (wet_[i] - dry_[i]);
        out[i] = toInt16(mixed);
    }
}

}  // namespace dsp
