/*
 * tlv320.h
 *
 *  Created on: Jul 18, 2023
 *      Author: Kamil
 */

#ifndef INC_TLV320_H_
#define INC_TLV320_H_

#include "main.h"
#include <stm32h723xx.h>
#include <sys/_stdint.h>

extern "C" {

/*
 * User code must implement these functions.
 * The library cannot guess where the I2C connection is.
 */
void TLV320_WriteRegister(uint8_t registerAddress, uint8_t value);
uint8_t TLV320_ReadRegister(uint8_t registerAddress);

}


void TLV320_Initialize();



namespace TLV320 {
	/*
	 * Structs and enums defining the registers in the codec chip
	 */
	typedef enum {
		Ok,
		Rejected
	} Result;

	typedef enum {
		Disabled = 0,
		Enabled = 1
	} Flag;

	typedef enum {
		Q_16 = 0b0000,
		Q_17 = 0b0001,
		Q_2 = 0b0010,
		Q_3, Q_4, Q_5, Q_6, Q_7, Q_8, Q_9,
		Q_10, Q_11, Q_12, Q_13, Q_14, Q_15
	} ClockDivQ;

	typedef enum {
		P_8 = 0b000,
		P_1 = 0b001,
		P_2,
		P_3,
		P_4,
		P_5,
		P_6,
		P_7
	} ClockDivP;

	struct ClockDivisionConfig {
		Flag pll:1;
		ClockDivQ clockDivQ:4;
		ClockDivP clockDivP:3;
		uint8_t clockDivJ:6;
	};


	typedef enum {
		FSRef_48KHz = 0,
		FSRef_441KHz = 1
	} FSRefType;

	typedef enum {
		Muted = 0b00,
		LeftChannel = 0b01,
		RightChannel = 0b10,
		Mix = 0b11
	} DACDataPath;

	struct CodecDataPathConf {
		FSRefType fs_ref:1;
		Flag adcDualRate:1;
		Flag dacDualRate:1;
		DACDataPath dacDataPath:2;
	};

	typedef enum {
		I2S = 0b00,
		DSP = 0b01,
		RIGHT_JUSTIFIED = 0b10,
		LEFT_JUSTIFIED = 0b11
	} SerialDataTransferMode;

	typedef enum {
		_16Bits = 0b00,
		_20Bits = 0b01,
		_24Bits = 0b10,
		_32Bits = 0b11
	} SerialDataWordLength;

	typedef enum {
		ContinuousTransfer = 0,
		Clock256BitsPerFrame = 1
	} BitClockRateControl;


	struct AudioSerialData {
		// Register8
		Flag bclkOutput:1;
		Flag wclkOutput:1;
		Flag highZDoutWhenSending:1;
		Flag continuousClockTransmission:1;
		uint8_t zeros:3;

		// Register9
		SerialDataTransferMode transferMode:2;
		SerialDataWordLength wordLength:2;
		BitClockRateControl bitClockRate:1;
		Flag dacResync:1;
		Flag adcResync:1;
		Flag softMuteOnResync:1;

		// Register10
		uint8_t wordOffset;
	};

	typedef enum {
		ADCHighPassFilter_Off = 0b00,
		Cutoff_0_0045 = 0b01, // -3 dB @ 0x0045 x ADC f_s
		Cutoff_0_0125 = 0b10, // -3 dB @ 0x0045 x ADC f_s
		Cutoff_0_0250 = 0b11  // -3 dB @ 0x0045 x ADC f_s
	} ADCHighPassFilter;

	struct DigitalFilterControl {
		ADCHighPassFilter adcHighPassFilter:2;
		Flag dacDigitalEffects:1;
		Flag dacDeemphasis:1;
	};

	typedef enum {
		SingleEnded = 0,
		Differential = 1
	} MicMode;

	typedef enum {
		OneStepPerSample = 0b00,
		OneStepPerTwoSamples = 0b01,
		NoSoftStep = 0b10
	} PgaSoftStep;

	struct Mic1AdcControl {
		MicMode mode:1;
		uint8_t gain:4;
		Flag channelPowerEnabled:1;
		PgaSoftStep pgaSoftStep:2;
	};

	struct Mic2AdcControl {
		MicMode mode:1;
		uint8_t gain:4;
	};

	struct AdcFlagRegister {
		uint8_t pgaGainSettled:1;
		uint8_t adcPowered:1;
		uint8_t agcSignalDetected:1;
		uint8_t agcSaturated:1;
	};

	typedef enum {
		PoweredDown = 0b00,
		At2V = 0b01,
		At2_5V = 0b10,
		AtAVdd = 0b11
	} MicBias;

	typedef enum {
		DifferentialOfHPOut = 0b000,
		ConstantVcmOut = 0b001,
		IndependentSingleEnd = 0b010
	} HPComDriver;

	typedef enum {
		Vcm1_35V = 0b00,
		Vcm1_5V = 0b01,
		Vcm1_65V = 0b10,
		Vcm1_8V = 0b11
	} HPCommonModeVoltage;

	typedef enum {
		DacOutSelectsDAC_1 = 0b00,
		DacOutSelectsDAC_3 = 0b01
	} DacOutput;

	struct DacOutputConfig {
		// Register 37
		Flag dacPower:1;

		// Register 38
		HPComDriver driver:3;
		Flag shortCircuitProtection:1;
		Flag shortCircuitAutoPowerDown:1;

		// Register 40
		HPCommonModeVoltage hpCommonModeVoltage:2;
		PgaSoftStep softStep:2;

		// Register 41
		DacOutput dacOutput:2;

		// Register 43
		Flag dacMute:1;
		uint8_t gain:7; // gain * -0.5 dB
	};

	struct LeftLopOutputLevel {
		uint8_t gain:4;
		Flag unmuted:1;
		Flag power:1;
	};

	struct ModulePowerStatus {
		uint8_t dacFullyPowered:1;
		uint8_t leftLopPowered:1;
		uint8_t rightLopPowered:1;
		uint8_t hpoutDriverPowered:1;
	};

	struct OverflowFlags {
		Flag adcOverflow:1;
		Flag dacOverflow:1;
		uint8_t pll_R:4;
	} ;

	typedef enum {
		PLLDIV_OUT = 0b0,
		CLKDIV_OUT = 0b1
	} CodecClockIn;

	void HardwareReset(GPIO_TypeDef* codecResetPort, uint16_t codecResetPin);
	void ActivatePage0(void);
	void SoftwareReset(void);
	void ResetSampleRate(void);
	void ConfigureClockDividers(ClockDivisionConfig config);
	void WriteCodecDataPath(CodecDataPathConf dataPathConf);
	void ConfigureAudioSerialData(AudioSerialData audioSerialDataConf);
	void ConfigureDigitalFilterControl(DigitalFilterControl conf);
	void DisableHeadsetDetection(void);
	void AdcPga(Flag on);
	void AdcAuxPga(Flag on);
	void ConfigureMic1(Mic1AdcControl config);
	void ConfigureMic2(Mic2AdcControl config);
	void ConfigureMicBias(MicBias bias);
	void ConfigureAutoGainControl(void);
	void ConfigureDac(DacOutputConfig config);
	void RouteDac1ToLeftLop(void);
	void ConfigureLeftLopOutputLevel(LeftLopOutputLevel config);
	void SelectCodecClock(CodecClockIn conf);

	OverflowFlags ReadOverflowFlags(void);
	AdcFlagRegister ReadAdcFlagRegister(void);
	ModulePowerStatus ReadModulePowerStatus(void);

}

#endif /* INC_TLV320_H_ */
