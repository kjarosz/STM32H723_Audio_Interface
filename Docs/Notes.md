# Setup

## Clocks and Oscillators

MCU supports very high system clock rates, up to 480 MHz. We can reach those with internal oscillators (HSI), but they offer poor accuracy and we need the MCU to provide MCLK for the I2S interface. We'll need an external oscillator with good enough precision.

Thankfully, we can configure the system clock separately from the peripheral clock for I2S. For a 48 kHz signal, to get a precise sampling rate, the i2s_clk will need to be set to 49.152 MHz in our case. It's effectively 256 times the synchronization rate with some other factor that I'm not sure

## RAM requirements

Audio delays require a ton of memory and it needs to be delivered quickly. The Digital Delay DD-8 provides max delay of 10 s, which at 48 kHz and 16-bit samples will require 960 kBs of RAM for just the buffer.

## ADC & DMA configuration

Source: [Phil's Lab - STM32H7 ADC + DMA + Timer Firmware Tutorial](https://www.youtube.com/watch?v=_K3GvQkyarg)

### ADC Config

1. Setup the ADC_Regular_ConversionMode first. Pick up the number of ADC pins you need and set them up on the pin out. 
2. If you're using scan mode (sample each channel one by one), then you need to set up "Number Of Conversions" to a value other than 1. ("Scan Conversion Mode" will be set to enabled automatically)
3. While here, set the External trigger to convert on Trigger Out event and "rising edge".
4. For the amount of ADC channels you've configured in Step 2., set up each "rank" section. This will be the order in which things are processed, and set up reasonable "sampling time". Higher cycles improve accuracy, lower cycles improve speed.
5. In NVIC Settings, make sure to enable ADC global interrupts (Why is this necessary? No idea)
6. In DMA settings, add a DMA Request for your ADC peripheral. Then inside, specify the data width appropriate to your data capture (16-bits seems maximal, so half word at most). Be sure it's sending Peripheral -> Memory, and set the mode to Circular. This should be good enough.
7. Move on to set up the timer peripheral you're using. Set the clock source first. Then pick a channel. Not sure if it matters what you set it to, just as long as you get the timer running and producing events. (In example, it was set to "Output Compare No Output").
8. Double check where the clock comes from for the timer. In Clock Configuration, you can figure this out in top right corner. It'll probably be one of the APB clocks (if you hold you mouse over, it'll tell you what timer it is feeding)
9. Then, use formula F_s = (Clock_speed / (Prescaler + 1)) / (Counter_period + 1) to calculate the values for your needed sample rate. Don't forget to make sure that the time it takes to sample the ADCs actually fits within your Timer's period.
10. In the Trigger Output (TRGO) Parameters, make sure you set the timer to give "Update Event". This lets the ADC know when to sample.
11. Back at the ADC, make sure to select "DMA Circular Mode" for "Conversion Data Management" and also "End of sequence of conversion" for "End Of COnversion Selection" field.
12. In the code be sure to set up the code with something that looks like
```C
  HAL_ADC_Start_DMA (&hadc1, (uint32_t*) params, PARAMETERS);
  HAL_TIM_Base_Start(&htim1);
```
and implement the callbacks for ADC DMA.
```C
void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef* hadc) {
	for(uint8_t i = 0; i < PARAMETERS; i++) {
		uint32_t diff = params[i] > oldParams[i]
			  ? params[i] - oldParams[i]
			  : oldParams[i] - params[i];
		if (diff > PARAM_DEAD_ZONE) {
			oldParams[i] = params[i];
			setFlangerParam((Parameter)i, oldParams[i]);
		}
	}
```
There's also a half callback function (for half buffer), but you can figure out how to do that from here :)


