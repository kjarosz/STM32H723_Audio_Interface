/*
 * tvl320.c
 *
 *  Created on: Jul 18, 2023
 *      Author: Kamil
 */

#include "tlv320.h"

#include <bitset>

#define TLV320_ACTIVE_PAGE_REGISTER             0
#define TLV320_RESET_REGISTER					1
#define TLV320_SAMPLE_RATE_REGISTER             2
#define TLV320_PLL_REGISTER_A  					3
#define TLV320_PLL_REGISTER_B  					4
#define TLV320_PLL_REGISTER_C  					5
#define TLV320_PLL_REGISTER_D  					6
#define TLV320_CODEC_DATA_PATH_REGISTER			7
#define TLV320_AUDIO_SERIAL_DATA_REGISTER_A     8
#define TLV320_AUDIO_SERIAL_DATA_REGISTER_B     9
#define TLV320_AUDIO_SERIAL_DATA_REGISTER_C     10
#define TLV320_CODEC_OVERFLOW_FLAG_REGISTER		11
#define TLV320_DIGITAL_FILTER_CONTROL_REGISTER  12
#define TLV320_HEADSET_DETECTION_REGISTER_A     13
#define TLV320_HEADSET_DETECTION_REGISTER_B     14
#define TLV320_ADC_PGA_REGISTER					15
#define TLV320_ADC_AUX_PGA_REGISTER				16
#define TLV320_MIC1_ADC_CONTROL_REGISTER		19
#define TLV320_MIC2_ADC_CONTROL_REGISTER        21
#define TLV320_MICBIAS_REGISTER					25
#define TLV320_AGC_CONTROL_REGISTER_A			26
#define TLV320_AGC_CONTROL_REGISTER_B			27
#define TLV320_AGC_CONTROL_REGISTER_C			28
#define TLV320_ADC_FLAG_REGISTER				36
#define TLV320_DAC_POWER_REGISTER				37
#define TLV320_HP_OUTPUT_DRIVER_REGISTER  		38
#define TLV320_HP_OUTPUT_STAGE_REGISTER			40
#define TLV320_DAC_OUTPUT_SWITCH_REGISTER       41
#define TLV320_OUTPUT_DRIVER_POP_RED_REGISTER   42
#define TLV320_DAC_DIGITAL_VOLUME_REGISTER 		43
#define TLV320_DAC_1_TO_LEFT_LOP_VOL_REGISTER   82
#define TLV320_LEFT_LOP_OUTPUT_LEVEL_REGISTER   86
#define TLV320_MODULE_POWER_STATUS_REGISTER     94
#define TLV320_CODEC_CLOCK_REGISTER				101
#define TLV320_CODEC_CLOCK_GEN_CONTROL_REGISTER 102

namespace TLV320 {
	bool maskedEquals(uint8_t fieldA, uint8_t fieldB, uint8_t mask) {
		return (fieldA & mask) == (fieldB & mask);
	}
}

void TLV320::HardwareReset(GPIO_TypeDef* codecResetPort, uint16_t codecResetPin)
{
	HAL_GPIO_WritePin(codecResetPort, codecResetPin, GPIO_PIN_RESET);
	HAL_Delay(1);
	HAL_GPIO_WritePin(codecResetPort, codecResetPin, GPIO_PIN_SET);
	HAL_Delay(10);
}

void TLV320::ActivatePage0(void)
{
	TLV320_WriteRegister(TLV320_ACTIVE_PAGE_REGISTER, 0x00);
}

void TLV320::SoftwareReset(void)
{
	TLV320::ActivatePage0();
	TLV320_WriteRegister(TLV320_RESET_REGISTER, 0b10000000);
}

void TLV320::ResetSampleRate(void)
{
	TLV320_WriteRegister(TLV320_SAMPLE_RATE_REGISTER, 0x00);
	uint8_t registerValue = TLV320_ReadRegister(TLV320_SAMPLE_RATE_REGISTER);
	if (registerValue != 0x00) Error_Handler();
}

void TLV320::ConfigureClockDividers(TLV320::ClockDivisionConfig config)
{
	uint8_t field =
		  (config.pll << 7)
		| (config.clockDivQ << 3)
		| (config.clockDivP);
	TLV320_WriteRegister(TLV320_PLL_REGISTER_A, field);
	uint8_t r_field = TLV320_ReadRegister(TLV320_PLL_REGISTER_A);
	if (field != r_field) Error_Handler();

	field = config.clockDivJ << 2;
	TLV320_WriteRegister(TLV320_PLL_REGISTER_B, field);
	r_field = TLV320_ReadRegister(TLV320_PLL_REGISTER_B);
	if (field != r_field) Error_Handler();

}

void TLV320::WriteCodecDataPath(TLV320::CodecDataPathConf config)
{
	uint8_t field =
		  (config.fs_ref << 7)
		| (config.adcDualRate << 6)
		| (config.dacDualRate << 5)
		| (config.dacDataPath << 3);
	TLV320_WriteRegister(TLV320_CODEC_DATA_PATH_REGISTER, field);
	uint8_t r_field = TLV320_ReadRegister(TLV320_CODEC_DATA_PATH_REGISTER);
	if (!TLV320::maskedEquals(field, r_field, 0b11111100)) Error_Handler();
}

void TLV320::ConfigureAudioSerialData(TLV320::AudioSerialData config)
{
	uint8_t fieldA =
		  (config.bclkOutput << 7)
		| (config.wclkOutput << 6)
		| (config.highZDoutWhenSending << 5)
		| (config.continuousClockTransmission << 4);
	uint8_t fieldB =
		  (config.transferMode << 6)
		| (config.wordLength << 4)
		| (config.bitClockRate << 3)
		| (config.dacResync << 2)
		| (config.adcResync << 1)
		| (config.softMuteOnResync);

	TLV320_WriteRegister(TLV320_AUDIO_SERIAL_DATA_REGISTER_A, fieldA);
	TLV320_WriteRegister(TLV320_AUDIO_SERIAL_DATA_REGISTER_B, fieldB);
	TLV320_WriteRegister(TLV320_AUDIO_SERIAL_DATA_REGISTER_C, config.wordOffset);

	uint8_t r_fieldA = TLV320_ReadRegister(TLV320_AUDIO_SERIAL_DATA_REGISTER_A);
	uint8_t r_fieldB = TLV320_ReadRegister(TLV320_AUDIO_SERIAL_DATA_REGISTER_B);
	uint8_t r_fieldC = TLV320_ReadRegister(TLV320_AUDIO_SERIAL_DATA_REGISTER_C);

	if (!TLV320::maskedEquals(fieldA, r_fieldA, 0b11110000)
	 || !TLV320::maskedEquals(fieldB, r_fieldB, 0b11111111)
	 || (config.wordOffset != r_fieldC)
	 ) {
		Error_Handler();
	}
}

void TLV320::ConfigureDigitalFilterControl(TLV320::DigitalFilterControl conf)
{
	uint8_t field =
		  (conf.adcHighPassFilter << 6)
		| (conf.dacDigitalEffects << 3)
		| (conf.dacDeemphasis << 2);

	TLV320_WriteRegister(TLV320_DIGITAL_FILTER_CONTROL_REGISTER, field);
	uint8_t r_field = TLV320_ReadRegister(TLV320_DIGITAL_FILTER_CONTROL_REGISTER);

	if (!TLV320::maskedEquals(field, r_field, 0b11001100)) Error_Handler();
}

void TLV320::DisableHeadsetDetection(void)
{
	TLV320_WriteRegister(TLV320_HEADSET_DETECTION_REGISTER_A, 0x00);
	TLV320_WriteRegister(TLV320_HEADSET_DETECTION_REGISTER_B, 0x00);
}

void TLV320::AdcPga(TLV320::Flag on)
{
	// Argument is inverted
	// Bit 7 is a mute flag. 0x00 = Unmuted, 0x80 = muted
	// Remaining bits are for gain in 0.5 dB steps. Ex: 0b000 0010 = 1 dB gain
	uint8_t field = !on << 7;

	TLV320_WriteRegister(TLV320_ADC_PGA_REGISTER, field);
	uint8_t r_field = TLV320_ReadRegister(TLV320_ADC_PGA_REGISTER);

	if (field != r_field) Error_Handler();
}

void TLV320::AdcAuxPga(TLV320::Flag on)
{
	uint8_t value = on ? 0x00 : 0x80;
	TLV320_WriteRegister(TLV320_ADC_AUX_PGA_REGISTER, on ? 0x00 : 0x80);
	uint8_t registerValue = TLV320_ReadRegister(TLV320_ADC_AUX_PGA_REGISTER);
	if (registerValue != value) Error_Handler();
}

void TLV320::ConfigureMic1(TLV320::Mic1AdcControl config)
{
	// Values 0b1001 - 0b1110 are reserved and cannot be written
	if (config.gain > 0b1000) {
		config.gain = 0b1111; // Disconnected
	}

	uint8_t field =
		  (config.mode << 7)
		| (config.gain << 3)
		| (config.channelPowerEnabled << 2)
		| (config.pgaSoftStep);

	TLV320_WriteRegister(TLV320_MIC1_ADC_CONTROL_REGISTER, field);
	uint8_t r_field = TLV320_ReadRegister(TLV320_MIC1_ADC_CONTROL_REGISTER);

	if (field != r_field) Error_Handler();
}

void TLV320::ConfigureMic2(TLV320::Mic2AdcControl config)
{
	// Values 0b1001 - 0b1110 are reserved and cannot be written
	if (config.gain > 0b1000) {
		config.gain = 0b1111; // Disconnected
	}

	uint8_t field =
		  (config.mode << 7)
		| (config.gain << 3);

	TLV320_WriteRegister(TLV320_MIC2_ADC_CONTROL_REGISTER, field);
	uint8_t r_field = TLV320_ReadRegister(TLV320_MIC2_ADC_CONTROL_REGISTER);

	if (!TLV320::maskedEquals(field, r_field, 0b11111000)) Error_Handler();
}

void TLV320::ConfigureMicBias(TLV320::MicBias bias)
{
	uint8_t field =
		  (bias << 6)
		| (0b00000110); // bits 2:1 must write ones

	TLV320_WriteRegister(TLV320_MICBIAS_REGISTER, field);
	uint8_t r_field = TLV320_ReadRegister(TLV320_MICBIAS_REGISTER);

	if (!TLV320::maskedEquals(field, r_field, 0b11000000)) Error_Handler();
}

void TLV320::ConfigureAutoGainControl(void)
{
	// Yet to be implemented. Reset for now
	TLV320_WriteRegister(TLV320_AGC_CONTROL_REGISTER_A, 0b00000000);
	TLV320_WriteRegister(TLV320_AGC_CONTROL_REGISTER_B, 0b11111110);
	TLV320_WriteRegister(TLV320_AGC_CONTROL_REGISTER_C, 0b00000000);
}

TLV320::AdcFlagRegister TLV320::ReadAdcFlagRegister(void)
{
	uint8_t r_field = TLV320_ReadRegister(TLV320_ADC_FLAG_REGISTER);
	TLV320::AdcFlagRegister result;
	result.pgaGainSettled	= (r_field & 0b10000000) >> 7;
	result.adcPowered		= (r_field & 0b01000000) >> 6;
	result.agcSignalDetected= (r_field & 0b00100000) >> 5;
	result.agcSaturated		= (r_field & 0b00010000) >> 4;
	return result;
}

void TLV320::ConfigureDac(TLV320::DacOutputConfig config)
{
	uint8_t dacPowerAndOutput = config.dacPower << 7;
	uint8_t highPowerOutDriver =
		  (config.driver << 3)
		| (config.shortCircuitProtection << 2)
		| (config.shortCircuitAutoPowerDown << 1);
	uint8_t highPowerOutStage =
		  (config.hpCommonModeVoltage << 6)
		| (config.softStep);
	uint8_t dacOutputSwitch = (config.dacOutput << 6);
	uint8_t dacDigitalVolume =
		  (config.dacMute << 7)
		| (config.gain);

	using namespace TLV320;
	TLV320_WriteRegister(TLV320_DAC_POWER_REGISTER, dacPowerAndOutput);
	uint8_t r_dacPowerAndOutput = TLV320_ReadRegister(TLV320_DAC_POWER_REGISTER);
	TLV320_WriteRegister(TLV320_HP_OUTPUT_DRIVER_REGISTER, highPowerOutDriver);
	uint8_t r_highPowerOutDriver = TLV320_ReadRegister(TLV320_HP_OUTPUT_DRIVER_REGISTER);
	TLV320_WriteRegister(TLV320_HP_OUTPUT_STAGE_REGISTER, highPowerOutStage);
	uint8_t r_highPowerOutStage = TLV320_ReadRegister(TLV320_HP_OUTPUT_STAGE_REGISTER);
	TLV320_WriteRegister(TLV320_DAC_OUTPUT_SWITCH_REGISTER, dacOutputSwitch);
	uint8_t r_dacOutputSwitch = TLV320_ReadRegister(TLV320_DAC_OUTPUT_SWITCH_REGISTER);
	TLV320_WriteRegister(TLV320_OUTPUT_DRIVER_POP_RED_REGISTER, 0x00);
	TLV320_WriteRegister(TLV320_DAC_DIGITAL_VOLUME_REGISTER, dacDigitalVolume);
	uint8_t r_dacDigitalVolume = TLV320_ReadRegister(TLV320_DAC_DIGITAL_VOLUME_REGISTER);

	if (!maskedEquals(dacPowerAndOutput, r_dacPowerAndOutput, 0b10000000)
	 && !maskedEquals(highPowerOutDriver, r_highPowerOutDriver, 0b00111110)
	 && !maskedEquals(highPowerOutStage, r_highPowerOutStage, 0b11000011)
	 && !maskedEquals(dacOutputSwitch, r_dacOutputSwitch, 0b11000000)
	 && dacDigitalVolume != r_dacDigitalVolume
	) {
		Error_Handler();
	}
}

void TLV320::RouteDac1ToLeftLop(void)
{
	TLV320_WriteRegister(TLV320_DAC_1_TO_LEFT_LOP_VOL_REGISTER, (1 << 7));
}

void TLV320::ConfigureLeftLopOutputLevel(TLV320::LeftLopOutputLevel config)
{
	if (config.gain > 0b1001) {
		config.gain = 0b1001; // 9 dB Max
	}

	uint8_t field =
		  (config.gain << 4)
		| (config.unmuted << 3)
		| (config.power);

	TLV320_WriteRegister(TLV320_LEFT_LOP_OUTPUT_LEVEL_REGISTER, field);
	uint8_t r_field = TLV320_ReadRegister(TLV320_LEFT_LOP_OUTPUT_LEVEL_REGISTER);

	if (!TLV320::maskedEquals(field, r_field, 0b11111000)) Error_Handler();
}

TLV320::OverflowFlags TLV320::ReadOverflowFlags(void)
{
	uint8_t r_field = TLV320_ReadRegister(TLV320_CODEC_OVERFLOW_FLAG_REGISTER);
	OverflowFlags result;
	result.adcOverflow = (r_field & 0b10000000) != 0 ? Enabled : Disabled;
	result.dacOverflow = (r_field & 0b00100000) != 0 ? Enabled : Disabled;
	result.pll_R       = (uint8_t)((r_field & 0b00001111));
	return result;
}

TLV320::ModulePowerStatus TLV320::ReadModulePowerStatus(void)
{
	uint8_t r_field = TLV320_ReadRegister(TLV320_MODULE_POWER_STATUS_REGISTER);
	TLV320::ModulePowerStatus result;
	result.dacFullyPowered		= (uint8_t)((r_field & 0b10000000) >> 7);
	result.leftLopPowered		= (uint8_t)((r_field & 0b00010000) >> 4);
	result.rightLopPowered		= (uint8_t)((r_field & 0b00001000) >> 3);
	result.hpoutDriverPowered	= (uint8_t)((r_field & 0b00000010) >> 1);
	return result;
}

void TLV320::SelectCodecClock(TLV320::CodecClockIn conf)
{
	TLV320_WriteRegister(TLV320_CODEC_CLOCK_REGISTER, conf);
	TLV320_WriteRegister(TLV320_CODEC_CLOCK_GEN_CONTROL_REGISTER, 0x00);
}
