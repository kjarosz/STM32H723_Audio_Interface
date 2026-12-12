#include "codec.h"

#include "main.h"
#include "tlv320.h"

extern I2C_HandleTypeDef hi2c1;  // defined by CubeMX in main.c

// I2C hooks the TLV320 driver needs.
void TLV320_WriteRegister(uint8_t registerAddress, uint8_t value) {
    if (HAL_I2C_Mem_Write(&hi2c1, TLV320_I2C_ADDRESS, registerAddress, I2C_MEMADD_SIZE_8BIT,
                          &value, 1, HAL_MAX_DELAY) != HAL_OK) {
        Error_Handler();
    }
}

uint8_t TLV320_ReadRegister(uint8_t registerAddress) {
    uint8_t value = 0;
    if (HAL_I2C_Mem_Read(&hi2c1, TLV320_I2C_ADDRESS, registerAddress, I2C_MEMADD_SIZE_8BIT,
                         &value, 1, HAL_MAX_DELAY) != HAL_OK) {
        Error_Handler();
    }
    return value;
}

void Codec_Init() {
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
        conf.bclkOutput = Disabled;  // Slave mode operation
        conf.wclkOutput = Disabled;  // Slave mode operation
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

    {
        Mic1AdcControl config;
        config.mode = Differential;
        config.gain = 0b0000;  // 0 dB
        config.channelPowerEnabled = Enabled;
        config.pgaSoftStep = OneStepPerSample;
        ConfigureMic1(config);
    }

    {
        Mic2AdcControl config;
        config.gain = 0b1111;  // Not connected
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
        config.gain = 0;  // 0 dB
        ConfigureDac(config);
    }

    {
        LeftLopOutputLevel config;
        config.gain = 0b0100;  // 0 dB
        config.unmuted = Enabled;
        config.power = Enabled;

        RouteDac1ToLeftLop();
        ConfigureLeftLopOutputLevel(config);
    }

    // CODEC_CLKIN uses CLKDIV_OUT
    SelectCodecClock(PLLDIV_OUT);

    HAL_GPIO_WritePin(CODEC_INITIALIZED_GPIO_Port, CODEC_INITIALIZED_Pin, GPIO_PIN_SET);

    HAL_Delay(1);

    // Read back for inspection in the debugger.
    [[maybe_unused]] volatile OverflowFlags overflowFlags = ReadOverflowFlags();
    [[maybe_unused]] volatile AdcFlagRegister flagRegister = ReadAdcFlagRegister();
    [[maybe_unused]] volatile ModulePowerStatus modulePower = ReadModulePowerStatus();
}
