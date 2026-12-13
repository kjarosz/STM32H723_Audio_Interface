// render: run a WAV file through an effect on the PC, for listening tests.
//
//   render [options] <input.wav | test> <output.wav>
//
// See usage() below, or Docs/Testing.md.

#include <cstdio>
#include <cstdlib>
#include <string>

#include "render.h"
#include "signals.h"
#include "wav.h"

namespace {

void usage() {
    std::printf(
        "usage: render [options] <input.wav | test> <output.wav>\n"
        "\n"
        "Runs the input through AudioEngine and an effect, exactly like the pedal does\n"
        "(16-bit mono, knobs read every 32 frames). Use 'test' as the input for the built-in\n"
        "test signal (sawtooth chord, noise, clicks; 3 s at 48 kHz).\n"
        "\n"
        "options:\n"
        "  --effect NAME   effect to use (default: flanger), or 'none' for the bare engine\n"
        "  --knob K=V      set knob K to position V, 0.0 .. 1.0 (default 0.5). K is a number\n"
        "                  from 0 or a knob name, e.g. --knob depth=0.8\n"
        "  --sweep K=A:B   move knob K from A to B over the length of the file\n"
        "  --bypass        footswitch off: the dry signal (the effect still runs, as on the pedal)\n"
        "  --list          list effects and their knobs\n");
}

void listEffects() {
    for (const host::EffectInfo* e = host::effectsBegin(); e != host::effectsEnd(); ++e) {
        std::printf("%s\n", e->name);
        for (int k = 0; k < e->effect->knobCount(); ++k) {
            std::printf("  knob %d: %s\n", k, e->knobNames[static_cast<std::size_t>(k)]);
        }
    }
}

bool parsePosition(const std::string& text, float& value) {
    char* end = nullptr;
    value = std::strtof(text.c_str(), &end);
    return end != text.c_str() && *end == '\0' && value >= 0.0f && value <= 1.0f;
}

/// "depth" or "1" -> knob index, or -1.
int parseKnob(const std::string& text, const host::EffectInfo* effect) {
    if (effect != nullptr) {
        for (int k = 0; k < effect->effect->knobCount(); ++k) {
            if (text == effect->knobNames[static_cast<std::size_t>(k)]) return k;
        }
    }
    char* end = nullptr;
    const long k = std::strtol(text.c_str(), &end, 10);
    if (end == text.c_str() || *end != '\0' || k < 0 || k >= dsp::kMaxKnobs) return -1;
    return static_cast<int>(k);
}

int fail(const std::string& message) {
    std::fprintf(stderr, "render: %s\n", message.c_str());
    return 1;
}

}  // namespace

int main(int argc, char** argv) {
    // Knob options need the effect to resolve names, so find --effect first.
    std::string effectName = "flanger";
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::string(argv[i]) == "--effect") effectName = argv[i + 1];
    }
    const host::EffectInfo* effect = nullptr;
    if (effectName != "none") {
        effect = host::findEffect(effectName);
        if (effect == nullptr) return fail("unknown effect '" + effectName + "' (try --list)");
    }

    host::RenderSettings settings;
    std::string inputPath, outputPath;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            usage();
            return 0;
        } else if (arg == "--list") {
            listEffects();
            return 0;
        } else if (arg == "--bypass") {
            settings.bypassed = true;
        } else if (arg == "--effect") {
            ++i;  // already handled
        } else if (arg == "--knob" || arg == "--sweep") {
            if (++i >= argc) return fail(arg + " needs a value");
            const std::string value = argv[i];
            const std::size_t eq = value.find('=');
            const int k = eq == std::string::npos ? -1 : parseKnob(value.substr(0, eq), effect);
            if (k < 0) return fail("bad knob in '" + value + "' (try --list)");
            host::RenderSettings::Knob& knob = settings.knobs[static_cast<std::size_t>(k)];
            const std::string positions = value.substr(eq + 1);
            if (arg == "--knob") {
                if (!parsePosition(positions, knob.start)) return fail("bad position in '" + value + "'");
                knob.end = knob.start;
            } else {
                const std::size_t colon = positions.find(':');
                if (colon == std::string::npos || !parsePosition(positions.substr(0, colon), knob.start) ||
                    !parsePosition(positions.substr(colon + 1), knob.end)) {
                    return fail("bad sweep in '" + value + "', expected K=A:B");
                }
            }
        } else if (!arg.empty() && arg[0] == '-') {
            return fail("unknown option '" + arg + "' (try --help)");
        } else if (inputPath.empty()) {
            inputPath = arg;
        } else if (outputPath.empty()) {
            outputPath = arg;
        } else {
            return fail("too many file names (try --help)");
        }
    }
    if (outputPath.empty()) {
        usage();
        return 1;
    }

    host::Audio input;
    std::string error;
    if (inputPath == "test") {
        input = host::testSignal();
    } else if (!host::readWav(inputPath, input, error)) {
        return fail(error);
    }
    if (input.sampleRate != 48000) {
        std::fprintf(stderr, "render: note: %s is %d Hz; the pedal runs at 48000 Hz. Processing at %d Hz.\n",
                     inputPath.c_str(), input.sampleRate, input.sampleRate);
    }

    const host::Audio output = host::render(effect ? effect->effect : nullptr, input, settings);
    if (!host::writeWav(outputPath, output, error)) return fail(error);

    std::printf("%s -> %s: %.2f s, effect %s%s\n", inputPath.c_str(), outputPath.c_str(),
                static_cast<double>(output.samples.size()) / output.sampleRate, effectName.c_str(),
                settings.bypassed ? " (bypassed)" : "");
    return 0;
}
