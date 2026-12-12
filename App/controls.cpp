#include "controls.h"

#include <cmath>

#include "main.h"

extern ADC_HandleTypeDef hadc1;   // defined by CubeMX in main.c
extern TIM_HandleTypeDef htim1;

namespace {
// ADC1 runs at 16-bit resolution (ADC_RESOLUTION_16B in main.c).
constexpr float kAdcFullScale = 65535.0f;
}  // namespace

void Controls::start() {
    // Measure and remove the ADC's own offset; uncalibrated H7 ADCs read noticeably off.
    if (HAL_ADCEx_Calibration_Start(&hadc1, ADC_CALIB_OFFSET, ADC_SINGLE_ENDED) != HAL_OK) {
        Error_Handler();
    }
    // The DMA is configured for half-words (16 bit), so the buffer must be uint16_t.
    // Length is in conversions: one full scan of all knobs, then it wraps around.
    if (HAL_ADC_Start_DMA(&hadc1, reinterpret_cast<uint32_t*>(const_cast<uint16_t*>(adcBuffer_)),
                          kKnobCount) != HAL_OK) {
        Error_Handler();
    }
    // TIM1's update event triggers one scan (TIM1 period in main.c / .ioc sets the rate).
    if (HAL_TIM_Base_Start(&htim1) != HAL_OK) {
        Error_Handler();
    }
}

void Controls::update(uint32_t nowMs) {
    for (int i = 0; i < kKnobCount; ++i) {
        // A 16-bit read is atomic, so there's no torn value even if the DMA writes now.
        const float position = static_cast<float>(adcBuffer_[i]) / kAdcFullScale;
        const bool atEnd = position <= 0.0f || position >= 1.0f;  // so the ends are reachable
        if (std::fabs(position - knobs_[i]) > kKnobHysteresis || atEnd) {
            knobs_[i] = position;
        }
    }

    // Footswitch: pull-down on the pin, so pressed reads high.
    const bool level = HAL_GPIO_ReadPin(EFFECT_SWITCH_GPIO_Port, EFFECT_SWITCH_Pin) == GPIO_PIN_SET;
    if (level != switchRaw_) {
        switchRaw_ = level;
        switchChangedMs_ = nowMs;
    } else if (level != switchStable_ && nowMs - switchChangedMs_ >= kDebounceMs) {
        switchStable_ = level;
        if (switchStable_) {
            pressed_ = true;
        }
    }
}
