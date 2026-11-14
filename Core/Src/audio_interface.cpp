/*
 * audio_interface.cpp
 *
 *  Created on: May 13, 2025
 *      Author: Kamil
 */

#include "main.h"
#include "audio_interface.h"
#include "tlv320.h"
#include "dsp.h"
#include "flanger.h"



volatile int16_t *inBufPtr;
volatile int16_t *outBufPtr;
float32_t floatBufPtr[HALF_BUFFER_SIZE];

volatile uint8_t dataReady;
volatile uint8_t effectOn;
volatile uint8_t effectSwitchDown;

int16_t sin_lut[UINT16_MAX];
Flanger<float, MAX_DELAY> flanger;

volatile uint32_t params[PARAMETERS];
uint32_t oldParams[PARAMETERS];



void setFlangerParam(Parameter parameter, uint32_t intVal) {
	switch(parameter)
	{
	case PARAMETER_FREQUENCY:
		flanger.setPeriod(MIN_PERIOD + (MAX_PERIOD-MIN_PERIOD)*params[PARAMETER_FREQUENCY]*UINT12_TO_FLOAT);
		break;
	case PARAMETER_DELAY:
		flanger.setDelay(MIN_DELAY + (MAX_DELAY-MIN_DELAY)*params[PARAMETER_DELAY]*UINT12_TO_FLOAT);
		break;
	default:
		break;
	}
}

void initializeInterface() {
	TLV320_Initialize();
	HAL_Delay(50);

	for (uint8_t i = 0; i < PARAMETERS; i++) {
		setFlangerParam((Parameter) i, params[i]);
	}

	for (int32_t i = 0; i < UINT16_MAX; i++) {
	  double phase = i * 2 * PI / UINT16_MAX;
	  sin_lut[i] = (int16_t)(sin(phase) * INT16_MAX);
	}
}

void processAudio() {
  double frequency = 440.0;
  double sample_rate = 48000;
  uint16_t phase = 0;
  uint16_t phase_increment = (uint16_t)(frequency/sample_rate * 65536.0);
	while(1) {
    if (dataReady) {
//      if (effectOn) {
//			  arm_q15_to_float((const q15_t*)inBufPtr, floatBufPtr, HALF_BUFFER_SIZE);
//			  for (uint8_t i = 0; i < HALF_BUFFER_SIZE; i += 2) {
//				  floatBufPtr[i] = flanger.flange(floatBufPtr[i]);
//			  }
//			  arm_float_to_q15(floatBufPtr, (q15_t*)outBufPtr, HALF_BUFFER_SIZE);
//      } else {
			  for (uint16_t i = 0; i < HALF_BUFFER_SIZE; i++, phase += phase_increment) {
				  outBufPtr[i] = inBufPtr[i];
			  }
//		  }
      dataReady = 0;
	  }
	}
}

void TLV320_Initialize(void)
{
	using namespace TLV320;
	HardwareReset(CODEC_RESET_GPIO_Port, CODEC_RESET_Pin);
	SoftwareReset();
	ResetSampleRate();

	{
		ClockDivisionConfig conf;
		conf.pll = Enabled;
		conf.clockDivQ = Q_8;
		conf.clockDivP = P_1;
		conf.clockDivJ = 8;
		ConfigureClockDividers(conf);
	}

	{
		CodecDataPathConf conf;
		conf.fs_ref = FSRef_48KHz;
		conf.adcDualRate = Disabled;
		conf.dacDualRate = Disabled;
		conf.dacDataPath = LeftChannel;
		WriteCodecDataPath(conf);
	}

	{
		AudioSerialData conf;
		conf.bclkOutput = Disabled; // Slave mode operation
		conf.wclkOutput = Disabled; // Slave mode operation
		conf.highZDoutWhenSending = Disabled;
		conf.continuousClockTransmission = Disabled;

		conf.transferMode = I2S;
		conf.wordLength = _16Bits;
		conf.bitClockRate = ContinuousTransfer;
		conf.dacResync = Enabled;
		conf.adcResync = Enabled;
		conf.softMuteOnResync = Enabled;

		conf.wordOffset = 0b00000000;

		ConfigureAudioSerialData(conf);
	}

	{
		DigitalFilterControl conf;
		conf.adcHighPassFilter = ADCHighPassFilter_Off;
		conf.dacDigitalEffects = Disabled;
		conf.dacDeemphasis = Disabled;
		ConfigureDigitalFilterControl(conf);
	}

	DisableHeadsetDetection();
	AdcPga(Enabled);
	//AdcAuxPga(Disabled);

	{
		Mic1AdcControl config;
		config.mode = Differential;
		config.gain = 0b0000; // 0 dB
		config.channelPowerEnabled = Enabled;
		config.pgaSoftStep = OneStepPerSample;
		ConfigureMic1(config);
	}

	{
		Mic2AdcControl config;
		config.gain = 0b1111; // Not connected
		ConfigureMic2(config);
	}

	ConfigureAutoGainControl();

	{
		DacOutputConfig config;
		config.dacPower = Enabled;
		config.driver = IndependentSingleEnd;
		config.shortCircuitProtection = Enabled;
		config.shortCircuitAutoPowerDown = Enabled;
		config.hpCommonModeVoltage = Vcm1_65V;
		config.softStep = OneStepPerSample;
		config.dacOutput = DacOutSelectsDAC_1;
		config.dacMute = Disabled;
		config.gain = 0; // 0 dB
		ConfigureDac(config);
	}

	{
		LeftLopOutputLevel config;
		config.gain = 0b0100; // 0 dB
		config.unmuted = Enabled;
		config.power = Enabled;

		RouteDac1ToLeftLop();
		ConfigureLeftLopOutputLevel(config);
	}

	// CODEC_CLKIN uses CLKDIV_OUT
	SelectCodecClock(PLLDIV_OUT);

	// Indicate codec initialized
	HAL_GPIO_WritePin(CODEC_INITIALIZED_GPIO_Port, CODEC_INITIALIZED_Pin, GPIO_PIN_SET);

	HAL_Delay(1);

	OverflowFlags overflowFlags = ReadOverflowFlags();
	AdcFlagRegister flagRegister = ReadAdcFlagRegister();
	ModulePowerStatus modulePower = ReadModulePowerStatus();
	dataReady = 1;
}
