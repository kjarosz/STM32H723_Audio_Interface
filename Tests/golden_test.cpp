// Golden-file (regression) tests: render the standard test signal through each effect with a
// few knob settings and compare against WAV files stored in Tests/golden/.
//
// They don't prove the sound is right; they prove it hasn't changed. When a change is meant
// to alter the sound, re-record the files and listen to them before committing:
//
//   cmake --build --preset host --target update-golden
//
// When a test fails, the new output is written next to the build (the path is printed), so
// you can listen to both and compare.

#include <cstdlib>
#include <filesystem>
#include <string>

#include "doctest.h"
#include "render.h"
#include "signals.h"
#include "wav.h"

namespace {

// Allowed difference per sample, in 16-bit steps. Not zero: std::cos and friends may round
// differently with another compiler or C library (and on the Cortex-M7), which can move a
// sample by one step after rounding to int16. A real change in the DSP moves far more.
constexpr int kToleranceLsb = 2;

struct GoldenCase {
    const char* file;    // in Tests/golden/
    const char* effect;  // name from host::findEffect()
    host::RenderSettings settings;
};

host::RenderSettings knobs(float rateStart, float rateEnd, float depthStart, float depthEnd) {
    host::RenderSettings s;
    s.knobs[0] = {rateStart, rateEnd};
    s.knobs[1] = {depthStart, depthEnd};
    return s;
}

bool updateRequested() {
    const char* value = std::getenv("UPDATE_GOLDEN");
    return value != nullptr && std::string(value) == "1";
}

void checkGolden(const GoldenCase& c) {
    const host::EffectInfo* effect = host::findEffect(c.effect);
    REQUIRE(effect != nullptr);
    const host::Audio actual = host::render(effect->effect, host::testSignal(), c.settings);

    const std::filesystem::path goldenPath = std::filesystem::path(GOLDEN_DIR) / c.file;
    std::string error;
    if (updateRequested()) {
        std::filesystem::create_directories(GOLDEN_DIR);
        REQUIRE_MESSAGE(host::writeWav(goldenPath.generic_string(), actual, error), error);
        MESSAGE("re-recorded " << goldenPath.generic_string());
        return;
    }

    host::Audio golden;
    REQUIRE_MESSAGE(host::readWav(goldenPath.generic_string(), golden, error),
                    error << "\n(record it with: cmake --build --preset host --target update-golden)");

    std::size_t differing = 0, worstIndex = 0;
    int worst = 0;
    const std::size_t common = std::min(actual.samples.size(), golden.samples.size());
    for (std::size_t i = 0; i < common; ++i) {
        const int diff = std::abs(actual.samples[i] - golden.samples[i]);
        if (diff > kToleranceLsb) ++differing;
        if (diff > worst) {
            worst = diff;
            worstIndex = i;
        }
    }
    const bool same = golden.sampleRate == actual.sampleRate && golden.samples.size() == actual.samples.size() &&
                      differing == 0;
    if (!same) {
        const std::filesystem::path actualPath = std::filesystem::path(ACTUAL_DIR) / c.file;
        std::filesystem::create_directories(ACTUAL_DIR);
        host::writeWav(actualPath.generic_string(), actual, error);
        FAIL_CHECK(std::string(c.file) << " changed: " << differing << " of " << common << " samples differ by more than "
                          << kToleranceLsb << " (worst: " << worst << " at " << worstIndex << ", "
                          << static_cast<double>(worstIndex) / actual.sampleRate << " s)"
                          << "\n  expected: " << goldenPath.generic_string() << "\n  actual:   " << actualPath.generic_string()
                          << "\n  if the change is intended, listen to the new file and run the update-golden target");
    }
}

}  // namespace

TEST_CASE("golden: flanger") {
    const GoldenCase cases[] = {
        {"flanger_middle.wav", "flanger", knobs(0.5f, 0.5f, 0.5f, 0.5f)},
        {"flanger_slow_deep.wav", "flanger", knobs(0.0f, 0.0f, 1.0f, 1.0f)},
        // Both knobs moving the whole time: covers parameter smoothing.
        {"flanger_sweep.wav", "flanger", knobs(0.0f, 1.0f, 0.1f, 1.0f)},
    };
    for (const GoldenCase& c : cases) {
        const std::string file = c.file;
        CAPTURE(file);
        checkGolden(c);
    }
}
