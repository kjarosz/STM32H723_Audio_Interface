#pragma once

#include <cstdint>

/// The pedal's physical controls: knobs (ADC1 via circular DMA) and the footswitch.
///
/// Nothing here runs in an interrupt. The ADC's DMA keeps `adcBuffer` up to date
/// in the background; update() is called from the main loop once per audio block
/// and turns those raw readings into clean knob positions and switch presses.
class Controls {
public:
    /// Knobs wired to ADC1 today, in conversion-rank order: PA6 (INP3), PA7 (INP7), PC4 (INP4).
    /// Must match ADC1 "Number Of Conversions" in the .ioc file. The board has room for six.
    static constexpr int kKnobCount = 3;

    /// Calibrates the ADC and starts ADC1 + TIM1 (the timer paces the conversions).
    void start();

    /// Read the latest ADC values and sample the footswitch. `nowMs` is HAL_GetTick().
    void update(uint32_t nowMs);

    /// Knob position, 0.0 .. 1.0.
    float knob(int index) const { return knobs_[index]; }

    /// True exactly once per press of the footswitch (after debouncing).
    bool footswitchPressed() { const bool p = pressed_; pressed_ = false; return p; }

private:
    // Raw readings only change by this much from noise; ignore smaller changes so the
    // value doesn't flicker (about 1/500 of the knob's travel).
    static constexpr float kKnobHysteresis = 0.002f;
    // A switch contact bounces for a few ms; the level must hold this long to count.
    static constexpr uint32_t kDebounceMs = 10;

    volatile uint16_t adcBuffer_[kKnobCount] = {};  // written by DMA
    float knobs_[kKnobCount] = {};

    bool switchRaw_ = false;     // last level read from the pin
    bool switchStable_ = false;  // debounced level
    uint32_t switchChangedMs_ = 0;
    bool pressed_ = false;
};
