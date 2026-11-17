/*
 *  Copyright (C) 2026 Texas Instruments Incorporated
 *
 *  Redistribution and use in source and binary forms, with or without
 *  modification, are permitted provided that the following conditions
 *  are met:
 *
 *    Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *
 *    Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the
 *    distribution.
 *
 *    Neither the name of Texas Instruments Incorporated nor the names of
 *    its contributors may be used to endorse or promote products derived
 *    from this software without specific prior written permission.
 *
 *  THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 *  "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 *  LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
 *  A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 *  OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 *  SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 *  LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 *  DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 *  THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 *  (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 *  OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/* ========================================================================== */
/*                             Include Files                                  */
/* ========================================================================== */

#include <kernel/dpl/ClockP.h>
#include "ti_drivers_open_close.h"

/* ========================================================================== */
/*                         Structure Declarations                             */
/* ========================================================================== */

typedef struct {
    uint8_t reg;
    uint8_t val;
} Adc_RegCfg;

typedef struct {
    uint8_t reg;
    uint8_t val;
} Dac_RegCfg;

/* ========================================================================== */
/*                            Global Variables                                */
/* ========================================================================== */

Adc_RegCfg gPcm6240RegInst0[] =
{
    /* Page select 0 */
    {0x00, 0x00},
    /* Reset */
    {0x01, 0x01},
    /* Page select 0 */
    {0x00, 0x00},
    /* Disable sleep */
    {0x02, 0x09},
    /* High impedance for unused cycles */
    {0x07, 0x31},
    /* CH1 at slot 0 */
    {0x0B, 0x00},
    /* CH2 at slot 1 */
    {0x0C, 0x01},
    /* Set micbias to 5v */
    {0x3b, 0x70},
    /* CH1 Microphone input */
    {0x3c, 0x10},
    /* CH2 Microphone input */
    {0x41, 0x10},
    /* Input channel enable */
    {0x74, 0xC0},
    /* Power up micbias and power up all ADC channels */
    {0x75, 0xE0},
};

Adc_RegCfg gPcm6240RegInst1[] =
{
    /* Page select 0 */
    {0x00, 0x00},
    /* Reset */
    {0x01, 0x01},
    /* Page select 0 */
    {0x00, 0x00},
    /* Disable sleep */
    {0x02, 0x09},
    /* High impedance for unused cycles */
    {0x07, 0x31},
    /* Input channel disable */
    {0x74, 0x00},
};

Dac_RegCfg gTad5212Reg[] =
{
    /* Page select 0 */
    {0x00, 0x00},
    /* Disable sleep */
    {0x02, 0x01},
    /* I2S, 32b mode */
    {0x1A, 0x70},
    /* CH1 - Input from DAC, Mono single ended output at OUT1P */
    {0x64, 0x28},
    /* CH1 - Line Out driver with 300ohm impedance, 0dB gain */
    {0x65, 0x20},
    /* CH1 - 0dB gain */
    {0x67, 0xC9},
    /* CH2 - Input from DAC, Mono single ended output at OUT2P */
    {0x6B, 0x28},
    /* CH2 - Line Out driver with 300ohm impedance, 0dB gain */
    {0x6C, 0x20},
    /* CH2 - 0dB gain */
    {0x6E, 0xC9},
    /* PASI channel2 input is right slot0 */
    {0x29, 0x30},
    /* Enable output CH1 CH2 */
    {0x76, 0x0C},
    {0x78, 0x40},
};

/* ========================================================================== */
/*                          Function Declerations                             */
/* ========================================================================== */

/* Configure PCM6240 */
int32_t Board_adcConfig(I2C_Handle handle, uint8_t devAddr, uint32_t instNum);
/* Configure TAD5212 */
int32_t Board_dacConfig(I2C_Handle handle, uint8_t devAddr);

/* ========================================================================== */
/*                          Function Definitions                              */
/* ========================================================================== */

int32_t Board_codecConfig(void)
{
    int32_t status = SystemP_SUCCESS;

    /* Configure TAD5212 instances */
    {
        I2C_Handle      i2cHandle;
        i2cHandle = gI2cHandle[CONFIG_I2C0];

        status = Board_dacConfig(i2cHandle, 0x50);
        DebugP_assert(status == SystemP_SUCCESS);
    }

    /* Configure PCM6240 instances */
    {
        I2C_Handle      i2cHandle;
        i2cHandle = gI2cHandle[CONFIG_I2C0];

        status = Board_adcConfig(i2cHandle, 0x48, 0);
        DebugP_assert(status == SystemP_SUCCESS);

        /* Disable second instance and give Hi-Z in unused cycles */
        status = Board_adcConfig(i2cHandle, 0x49, 1);
        DebugP_assert(status == SystemP_SUCCESS);
    }

    return status;
}

int32_t Board_dacConfig(I2C_Handle handle, uint8_t devAddr)
{
    int32_t status = SystemP_SUCCESS;
    uint32_t count = sizeof(gTad5212Reg)/sizeof(Adc_RegCfg);
    uint32_t i = 0;
    I2C_Transaction i2cTransaction;
    uint8_t txBuffer[2];

    status = I2C_probe(handle, devAddr);
    DebugP_assert(status == SystemP_SUCCESS);

    ClockP_usleep(100);

    for(i = 0; i < count; i++)
    {
        I2C_Transaction_init(&i2cTransaction);
        i2cTransaction.writeBuf   = txBuffer;
        i2cTransaction.writeCount = 2;
        i2cTransaction.targetAddress = devAddr;
        txBuffer[0] = gTad5212Reg[i].reg;
        txBuffer[1] = gTad5212Reg[i].val;
        status = I2C_transfer(handle, &i2cTransaction);

        if(status != SystemP_SUCCESS)
        {
            break;
        }

        ClockP_usleep(100);
    }

    return status;
}

int32_t Board_adcConfig(I2C_Handle handle, uint8_t devAddr, uint32_t inst)
{
    int32_t status = SystemP_SUCCESS;
    uint32_t count = 0;
    uint32_t i = 0;
    I2C_Transaction i2cTransaction;
    uint8_t txBuffer[2];

    status = I2C_probe(handle, devAddr);
    DebugP_assert(status == SystemP_SUCCESS);

    ClockP_usleep(200);

    if(inst == 0)
    {
        count = sizeof(gPcm6240RegInst0)/sizeof(gPcm6240RegInst0[0]);
    }
    else if(inst == 1)
    {
        count = sizeof(gPcm6240RegInst1)/sizeof(gPcm6240RegInst1[0]);
    }

    for(i = 0; i < count; i++)
    {
        I2C_Transaction_init(&i2cTransaction);
        i2cTransaction.writeBuf   = txBuffer;
        i2cTransaction.writeCount = 2;
        i2cTransaction.targetAddress = devAddr;
        if(inst == 0)
        {
            txBuffer[0] = gPcm6240RegInst0[i].reg;
            txBuffer[1] = gPcm6240RegInst0[i].val;
        }
        else if(inst == 1)
        {
            txBuffer[0] = gPcm6240RegInst1[i].reg;
            txBuffer[1] = gPcm6240RegInst1[i].val;
        }

        status = I2C_transfer(handle, &i2cTransaction);

        if(status != SystemP_SUCCESS)
        {
            break;
        }

        ClockP_usleep(200);
    }

    return status;
}

/* ========================================================================== */
/*          Per slot-size word-length selection for the TAD5212 / PCM6240   */
/* ========================================================================== */

/*
 * TAD5212 register 0x1A (P0_R26): PASI_WLEN is bits [5:4], Table 6-3
 * "Primary Audio Serial Interface Data Word-Length":
 *   00 = 16 bits, 01 = 20 bits, 10 = 24 bits, 11 = 32 bits (default).
 * There is no 8-bit setting, so slot / word sizes of 8 bits are not tested.
 * The other bits keep the value the multichannel example programs
 * (0x70 = "I2S, 32b mode"), so only the word-length field changes.
 */
#define BOARD_DAC_WLEN_REG          (0x1AU)

static int32_t Board_dacWordLengthValue(uint32_t slotBits, uint8_t *value)
{
    switch (slotBits)
    {
        case 16U: *value = 0x40U; return SystemP_SUCCESS; /* PASI_WLEN = 00 */
        case 24U: *value = 0x60U; return SystemP_SUCCESS; /* PASI_WLEN = 10 */
        case 32U: *value = 0x70U; return SystemP_SUCCESS; /* PASI_WLEN = 11 */
        default:  return SystemP_FAILURE;                  /* 8 bits: not supported */
    }
}

int32_t Board_dacSetWordLength(uint32_t slotBits)
{
    int32_t         status = SystemP_SUCCESS;
    I2C_Handle      handle = gI2cHandle[CONFIG_I2C0];
    uint8_t         wlen;
    uint8_t         devAddr;
    uint8_t         txBuffer[2];
    I2C_Transaction i2cTransaction;

    if (Board_dacWordLengthValue(slotBits, &wlen) != SystemP_SUCCESS)
    {
        return SystemP_FAILURE;
    }

    /* The stereo configuration programs a single DAC at 0x50 */
    for (devAddr = 0x50U; devAddr <= 0x50U; devAddr++)
    {
        /* Page 0 */
        I2C_Transaction_init(&i2cTransaction);
        txBuffer[0] = 0x00U; txBuffer[1] = 0x00U;
        i2cTransaction.writeBuf = txBuffer; i2cTransaction.writeCount = 2;
        i2cTransaction.targetAddress = devAddr;
        status += I2C_transfer(handle, &i2cTransaction);

        I2C_Transaction_init(&i2cTransaction);
        txBuffer[0] = BOARD_DAC_WLEN_REG; txBuffer[1] = wlen;
        i2cTransaction.writeBuf = txBuffer; i2cTransaction.writeCount = 2;
        i2cTransaction.targetAddress = devAddr;
        status += I2C_transfer(handle, &i2cTransaction);

        ClockP_usleep(100);
    }
    return status;
}

/*
 * PCM6240 register 0x07 (P0_R7): ASI_WLEN is bits [5:4], Table 3 "Audio Output
 * Channel Data Word-Length": 00 = 16 bits, 01 = 20 bits, 10 = 24 bits,
 * 11 = 32 bits (default). The other bits keep the value the multichannel
 * example programs (0x31), so only the word-length field changes.
 */
#define BOARD_ADC_WLEN_REG          (0x07U)

static int32_t Board_adcWordLengthValue(uint32_t slotBits, uint8_t *value)
{
    switch (slotBits)
    {
        case 16U: *value = 0x01U; return SystemP_SUCCESS; /* ASI_WLEN = 00 */
        case 24U: *value = 0x21U; return SystemP_SUCCESS; /* ASI_WLEN = 10 */
        case 32U: *value = 0x31U; return SystemP_SUCCESS; /* ASI_WLEN = 11 */
        default:  return SystemP_FAILURE;                  /* 8 bits: not supported */
    }
}

int32_t Board_adcSetWordLength(uint32_t slotBits)
{
    int32_t         status = SystemP_SUCCESS;
    I2C_Handle      handle = gI2cHandle[CONFIG_I2C0];
    uint8_t         wlen;
    uint8_t         devAddr;
    uint8_t         txBuffer[2];
    I2C_Transaction i2cTransaction;

    if (Board_adcWordLengthValue(slotBits, &wlen) != SystemP_SUCCESS)
    {
        return SystemP_FAILURE;
    }

    for (devAddr = 0x48U; devAddr <= 0x49U; devAddr++)
    {
        /* Page 0 */
        I2C_Transaction_init(&i2cTransaction);
        txBuffer[0] = 0x00U; txBuffer[1] = 0x00U;
        i2cTransaction.writeBuf = txBuffer; i2cTransaction.writeCount = 2;
        i2cTransaction.targetAddress = devAddr;
        status += I2C_transfer(handle, &i2cTransaction);

        I2C_Transaction_init(&i2cTransaction);
        txBuffer[0] = BOARD_ADC_WLEN_REG; txBuffer[1] = wlen;
        i2cTransaction.writeBuf = txBuffer; i2cTransaction.writeCount = 2;
        i2cTransaction.targetAddress = devAddr;
        status += I2C_transfer(handle, &i2cTransaction);

        ClockP_usleep(100);
    }
    return status;
}
