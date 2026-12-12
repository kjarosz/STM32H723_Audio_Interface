// Firmware glue: wires the hardware (SAI DMA, ADC knobs, footswitch, LED) to the
// hardware-independent dsp::AudioEngine. All DSP runs in the main loop; the
// interrupts only say "this half of the buffer is ready".

#include "app.h"

#include <cstddef>
#include <cstdint>

#include "audio_engine.h"
#include "codec.h"
#include "controls.h"
#include "cycle_counter.h"
#include "effects/flanger.h"
#include "main.h"

extern SAI_HandleTypeDef hsai_BlockA1;  // receive (from codec ADC), defined in main.c
extern SAI_HandleTypeDef hsai_BlockB1;  // transmit (to codec DAC)

/// Timing numbers to watch in the debugger (`p audioStats`).
struct AudioStats {
    uint32_t blocks;          // blocks processed so far
    uint32_t overruns;        // blocks that arrived before the previous one was finished
    uint32_t cycles;          // CPU cycles spent on the last block
    uint32_t maxCycles;       // worst block so far
    uint32_t budgetCycles;    // cycles available per block before audio drops out
};
volatile AudioStats audioStats = {};

namespace {

constexpr float kSampleRate = ACTUAL_SAMPLE_RATE;

// Frames per processing block. Smaller = lower latency, more interrupt overhead.
// Input-to-output delay is about 2 blocks: 32 frames -> ~1.3 ms (plus the codec's own).
constexpr std::size_t kBlockFrames = 32;

// Both SAI blocks run in MONO mode (SAI_MONOMODE in main.c): the receiver stores only
// one slot per frame and the transmitter copies each sample into both slots. So the
// DMA buffers hold exactly one int16 per frame, not interleaved left/right pairs.
constexpr std::size_t kDmaBufferSamples = 2 * kBlockFrames;  // two halves: DMA uses one, we use the other

// In RAM_D1 (.bss). The D-cache is off, so DMA and CPU see the same memory without
// cache maintenance. Turning the cache on later means revisiting this (MPU region or
// SCB_InvalidateDCache_by_Addr/SCB_CleanDCache_by_Addr).
int16_t rxBuffer[kDmaBufferSamples];
int16_t txBuffer[kDmaBufferSamples];

// Which half of the buffers is ready for processing: 0, 1, or -1 for none. Written by the
// SAI interrupt, cleared by the main loop once the block is processed.
volatile int8_t readyHalf = -1;

Controls controls;
dsp::Flanger flanger;
dsp::AudioEngine engine;

void onReceiveHalfDone(int8_t half) {
    if (readyHalf != -1) {
        ++audioStats.overruns;  // processing took longer than one block: that block is lost
    }
    readyHalf = half;
}

void setEffectLed(bool on) {
    HAL_GPIO_WritePin(EFFECT_ON_GPIO_Port, EFFECT_ON_Pin, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

}  // namespace

// HAL calls these from the SAI1 receive DMA interrupt (they override weak defaults).
// Transmit runs in lockstep (same clock, same buffer size), so when receive finishes one
// half, transmit has also just finished sending the same half and that half is free to fill.
extern "C" void HAL_SAI_RxHalfCpltCallback(SAI_HandleTypeDef* hsai) {
    if (hsai == &hsai_BlockA1) onReceiveHalfDone(0);
}

extern "C" void HAL_SAI_RxCpltCallback(SAI_HandleTypeDef* hsai) {
    if (hsai == &hsai_BlockA1) onReceiveHalfDone(1);
}

void App_Init(void) {
    cycle_counter::enable();
    audioStats.budgetCycles =
        static_cast<uint32_t>(static_cast<float>(SystemCoreClock) * kBlockFrames / kSampleRate);

    controls.start();
    HAL_Delay(5);  // let the first ADC scans land so the knobs start in the right place
    controls.update(HAL_GetTick());

    engine.init(kSampleRate, &flanger);
    engine.setBypassed(true);
    setEffectLed(false);
    for (int i = 0; i < Controls::kKnobCount; ++i) {
        engine.setKnob(i, controls.knob(i));
    }

    Codec_Init();
    HAL_Delay(50);

    // Transmit first: it is the synchronous slave of the receive block and must be ready
    // before the receiver starts generating the clocks.
    if (HAL_SAI_Transmit_DMA(&hsai_BlockB1, reinterpret_cast<uint8_t*>(txBuffer), kDmaBufferSamples) != HAL_OK ||
        HAL_SAI_Receive_DMA(&hsai_BlockA1, reinterpret_cast<uint8_t*>(rxBuffer), kDmaBufferSamples) != HAL_OK) {
        Error_Handler();
    }
}

void App_Loop(void) {
    const int8_t half = readyHalf;
    if (half < 0) {
        return;
    }
    const uint32_t start = cycle_counter::now();

    controls.update(HAL_GetTick());
    if (controls.footswitchPressed()) {
        engine.setBypassed(!engine.bypassed());
        setEffectLed(!engine.bypassed());
    }
    for (int i = 0; i < Controls::kKnobCount; ++i) {
        engine.setKnob(i, controls.knob(i));
    }

    const std::size_t offset = static_cast<std::size_t>(half) * kBlockFrames;
    engine.process(&rxBuffer[offset], &txBuffer[offset], kBlockFrames);

    const uint32_t cycles = cycle_counter::now() - start;
    audioStats.cycles = cycles;
    if (cycles > audioStats.maxCycles) {
        audioStats.maxCycles = cycles;
    }
    ++audioStats.blocks;

    readyHalf = -1;
}
