#pragma once

#include <cstdint>

#include "main.h"

/// The Cortex-M7 DWT cycle counter: counts CPU clock cycles (550 MHz here).
/// Wraps every ~7.8 s, which unsigned subtraction handles for short intervals.
namespace cycle_counter {

inline void enable() {
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;  // power up the trace/debug blocks
    DWT->LAR = 0xC5ACCE55;                            // unlock DWT (needed on Cortex-M7)
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

inline uint32_t now() { return DWT->CYCCNT; }

}  // namespace cycle_counter
