#pragma once

/// Resets the TLV320AIC3104 and configures it for this pedal: 48 kHz, 16-bit I2S
/// slave, MIC1 differential input (the guitar), DAC1 out on the left line output.
/// Blocking (I2C, a few ms). Call before starting the SAI DMA.
void Codec_Init();
