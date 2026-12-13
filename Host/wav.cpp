#include "wav.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>

namespace host {

namespace {

constexpr uint16_t kFormatPcm = 1;
constexpr uint16_t kFormatFloat = 3;
constexpr uint16_t kFormatExtensible = 0xFFFE;

// WAV files are little endian, so read byte by byte instead of trusting the host's layout.
uint32_t readLe(const uint8_t* p, int bytes) {
    uint32_t value = 0;
    for (int i = 0; i < bytes; ++i) {
        value |= static_cast<uint32_t>(p[i]) << (8 * i);
    }
    return value;
}

void writeLe(std::vector<uint8_t>& out, uint32_t value, int bytes) {
    for (int i = 0; i < bytes; ++i) {
        out.push_back(static_cast<uint8_t>(value >> (8 * i)));
    }
}

/// One sample of any supported encoding, as a float in [-1, 1).
float decodeSample(const uint8_t* p, uint16_t format, int bits) {
    if (format == kFormatFloat) {
        float f;
        const uint32_t raw = readLe(p, 4);
        std::memcpy(&f, &raw, sizeof f);
        return f;
    }
    switch (bits) {
    case 16: return static_cast<float>(static_cast<int16_t>(readLe(p, 2))) / 32768.0f;
    case 24: {
        // Shift the 24 bits to the top of an int32 so the sign comes along, then scale.
        const int32_t v = static_cast<int32_t>(readLe(p, 3) << 8);
        return static_cast<float>(v) / 2147483648.0f;
    }
    case 32: return static_cast<float>(static_cast<int32_t>(readLe(p, 4))) / 2147483648.0f;
    default: return 0.0f;
    }
}

int16_t toInt16(float sample) {
    const float scaled = std::round(sample * 32768.0f);
    return static_cast<int16_t>(std::clamp(scaled, -32768.0f, 32767.0f));
}

}  // namespace

bool readWav(const std::string& path, Audio& audio, std::string& error) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        error = "cannot open " + path;
        return false;
    }
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (bytes.size() < 12 || std::memcmp(bytes.data(), "RIFF", 4) != 0 ||
        std::memcmp(bytes.data() + 8, "WAVE", 4) != 0) {
        error = path + " is not a WAV file";
        return false;
    }

    uint16_t format = 0, channels = 0, bits = 0;
    uint32_t sampleRate = 0;
    const uint8_t* data = nullptr;
    std::size_t dataSize = 0;

    // A WAV file is a list of chunks: 4-byte id, 4-byte size, payload (padded to an even size).
    std::size_t pos = 12;
    while (pos + 8 <= bytes.size()) {
        const uint8_t* chunk = bytes.data() + pos;
        const std::size_t size = readLe(chunk + 4, 4);
        const std::size_t available = std::min(size, bytes.size() - pos - 8);
        if (std::memcmp(chunk, "fmt ", 4) == 0 && available >= 16) {
            format = static_cast<uint16_t>(readLe(chunk + 8, 2));
            channels = static_cast<uint16_t>(readLe(chunk + 10, 2));
            sampleRate = readLe(chunk + 12, 4);
            bits = static_cast<uint16_t>(readLe(chunk + 22, 2));
            if (format == kFormatExtensible && available >= 26) {
                // The real format is the first two bytes of the sub-format GUID.
                format = static_cast<uint16_t>(readLe(chunk + 32, 2));
            }
        } else if (std::memcmp(chunk, "data", 4) == 0) {
            data = chunk + 8;
            dataSize = available;
        }
        pos += 8 + size + (size & 1);
    }

    const bool supported = (format == kFormatPcm && (bits == 16 || bits == 24 || bits == 32)) ||
                           (format == kFormatFloat && bits == 32);
    if (!supported || channels == 0 || data == nullptr) {
        error = path + ": unsupported WAV format (need 16/24/32-bit PCM or 32-bit float)";
        return false;
    }

    const std::size_t bytesPerSample = bits / 8;
    const std::size_t frameBytes = bytesPerSample * channels;
    const std::size_t frames = dataSize / frameBytes;
    audio.sampleRate = static_cast<int>(sampleRate);
    audio.samples.resize(frames);
    for (std::size_t i = 0; i < frames; ++i) {
        float sum = 0.0f;
        for (std::size_t c = 0; c < channels; ++c) {
            sum += decodeSample(data + i * frameBytes + c * bytesPerSample, format, bits);
        }
        audio.samples[i] = toInt16(sum / static_cast<float>(channels));
    }
    return true;
}

bool writeWav(const std::string& path, const Audio& audio, std::string& error) {
    const uint32_t dataBytes = static_cast<uint32_t>(audio.samples.size() * 2);
    std::vector<uint8_t> out;
    out.reserve(44 + dataBytes);
    out.insert(out.end(), {'R', 'I', 'F', 'F'});
    writeLe(out, 36 + dataBytes, 4);
    out.insert(out.end(), {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '});
    writeLe(out, 16, 4);                                          // fmt chunk size
    writeLe(out, kFormatPcm, 2);
    writeLe(out, 1, 2);                                           // channels
    writeLe(out, static_cast<uint32_t>(audio.sampleRate), 4);
    writeLe(out, static_cast<uint32_t>(audio.sampleRate) * 2, 4); // bytes per second
    writeLe(out, 2, 2);                                           // bytes per frame
    writeLe(out, 16, 2);                                          // bits per sample
    out.insert(out.end(), {'d', 'a', 't', 'a'});
    writeLe(out, dataBytes, 4);
    for (const int16_t s : audio.samples) {
        writeLe(out, static_cast<uint16_t>(s), 2);
    }

    std::ofstream file(path, std::ios::binary);
    if (!file.write(reinterpret_cast<const char*>(out.data()), static_cast<std::streamsize>(out.size()))) {
        error = "cannot write " + path;
        return false;
    }
    return true;
}

}  // namespace host
