#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace host {

/// Mono audio in the pedal's own format: 16-bit samples.
struct Audio {
    int sampleRate = 48000;
    std::vector<int16_t> samples;
};

/// Reads a PCM WAV file: 16, 24 or 32-bit integer, or 32-bit float; any sample rate.
/// Multi-channel files are mixed down to mono. Returns false and fills `error` on failure.
bool readWav(const std::string& path, Audio& audio, std::string& error);

/// Writes a mono 16-bit PCM WAV file. Returns false and fills `error` on failure.
bool writeWav(const std::string& path, const Audio& audio, std::string& error);

}  // namespace host
