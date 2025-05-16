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

volatile uint8_t dataReady;
volatile uint8_t effectOn;
uint8_t effectSwitchDown;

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
}

void processAudio() {
	while(1) {
	  if (effectOn) {
		  if (dataReady) {
			  dataReady = 0;
			  for (uint8_t i = 0; i < HALF_BUFFER_SIZE; i += 2) {
				  float sample = inBufPtr[i]*INT16_TO_FLOAT;
				  float output = flanger.flange(sample);
				  outBufPtr[i] = output*FLOAT_TO_INT16;
			  }
		  }
	  } else {
		  for(uint8_t i = 0; i < HALF_BUFFER_SIZE; i += 2) {
			  outBufPtr[i] = inBufPtr[i];
		  }
	  }

	  if (!effectSwitchDown && HAL_GPIO_ReadPin(REVERB_SWITCH_GPIO_Port, REVERB_SWITCH_Pin)) {
		  effectSwitchDown = 1;
		  effectOn = !effectOn;
		  HAL_GPIO_WritePin(REVERB_ON_GPIO_Port, REVERB_ON_Pin, (GPIO_PinState)effectOn);
	  } else if (effectSwitchDown && !HAL_GPIO_ReadPin(REVERB_SWITCH_GPIO_Port, REVERB_SWITCH_Pin)) {
		  effectSwitchDown = 0;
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
		conf.pll = Disabled;
		conf.clockDivQ = Q_2;
		conf.clockDivP = P_8;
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
	SelectCodecClock(CLKDIV_OUT);

	// Indicate codec initialized
	HAL_GPIO_WritePin(CODEC_INITIALIZED_GPIO_Port, CODEC_INITIALIZED_Pin, GPIO_PIN_SET);

	HAL_Delay(1);

	OverflowFlags overflowFlags = ReadOverflowFlags();
	AdcFlagRegister flagRegister = ReadAdcFlagRegister();
	ModulePowerStatus modulePower = ReadModulePowerStatus();
	dataReady = 1;
}
