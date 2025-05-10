# Setup

## Clocks and Oscillators

MCU supports very high system clock rates, up to 480 MHz. We can reach those with internal oscillators (HSI), but they offer poor accuracy and we need the MCU to provide MCLK for the I2S interface. We'll need an external oscillator with good enough precision.

Thankfully, we can configure the system clock separately from the peripheral clock for I2S. For a 48 kHz signal, to get a precise sampling rate, the i2s_clk will need to be set to 49.152 MHz in our case. It's effectively 256 times the synchronization rate with some other factor that I'm not sure