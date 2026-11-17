/*
 * Copyright (C) 2026 Texas Instruments Incorporated
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 *   Redistributions of source code must retain the above copyright
 *   notice, this list of conditions and the following disclaimer.
 *
 *   Redistributions in binary form must reproduce the above copyright
 *   notice, this list of conditions and the following disclaimer in the
 *   documentation and/or other materials provided with the distribution.
 *
 *   Neither the name of Texas Instruments Incorporated nor the names of
 *   its contributors may be used to endorse or promote products derived
 *   from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
 * A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 * OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * \file  test_mcasp_slot_word_playback.c
 * \brief Codec playback for McASP slot size = word size of 16, 24 and 32 bits.
 *
 * Structure follows examples/drivers/mcasp/mcasp_stereo_playback: the McASP
 * generates its own clocks from the syscfg, the TAD5212 DAC and PCM6240 ADCs
 * are configured through Board_codecConfig() and buffers are streamed from
 * memory.
 *
 * The codec word length (TAD5212 PASI_WLEN, PCM6240 ASI_WLEN) follows the
 * slot size and has no 8-bit setting, so only slot size = word size is run,
 * for 16, 24 and 32 bits, for MSB and LSB first and left and right alignment
 * (12 configurations). The test:
 *   1. programs XMASK / XFMT / RFMT (slot size, rotation from TRM Tables
 *      12-12 / 12-14),
 *   2. switches the DAC and ADC word length to the slot size,
 *   3. plays a known ramp pattern until 'y' is entered on the UART terminal
 *      ("Stop the demo? (y/n)", as in the example),
 *   4. checks that no TX underrun occurred.
 * The data on the pins can be captured with a logic analyser and compared
 * with the ramp; the pattern is distinct per sample so a shift or a loss is
 * visible.
 */

/* ========================================================================== */
/*                             Include Files                                  */
/* ========================================================================== */

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <kernel/dpl/DebugP.h>
#include <kernel/dpl/ClockP.h>
#include <kernel/dpl/CacheP.h>
#include <drivers/i2c.h>
#include <drivers/mcasp.h>
#include <drivers/mcasp/v1/mcasp_priv.h>
#include <drivers/hw_include/cslr_mcasp.h>
#include "ti_drivers_config.h"
#include "ti_drivers_open_close.h"
#include "ti_board_open_close.h"
#include <unity.h>

/* ========================================================================== */
/*                           Macro Definitions                                */
/* ========================================================================== */

#define TEST_PLAY_BUF_COUNT     (4U)
/* 1152 = lcm of wbc x water level for 16-bit (2x32=64), 24-bit (3x24=72, 3x32=96)
 * and 32-bit (4x32=128) words, so the transaction count is always a multiple of
 * the FIFO water level for every size */
#define TEST_PLAY_BUF_BYTES     (1536)
#define TEST_PLAY_SIZES         (3U)   /* TAD5212 / PCM6240 word lengths: 16, 24, 32 */

/* XFMT fields */
#define XFMT_XRVRS_MSB          (0x8000U)
#define XFMT_XDATDLY_1          (0x010000U)

/* ========================================================================== */
/*                         External declarations                              */
/* ========================================================================== */

int32_t Board_codecConfig(void);
int32_t Board_dacSetWordLength(uint32_t wordBits);
int32_t Board_adcSetWordLength(uint32_t wordBits);

extern MCASP_Handle      gMcaspHandle[];
extern MCASP_OpenParams  gMcaspOpenParams[];
extern MCASP_Config      gMcaspConfig[];

/* ========================================================================== */
/*                           Global Variables                                 */
/* ========================================================================== */

/* Transmit and receive buffers / transactions, as in mcasp_multichannel_playback */
static uint8_t           gPlayBuf[TEST_PLAY_BUF_COUNT][TEST_PLAY_BUF_BYTES]   __attribute__((aligned(256)));
static uint8_t           gPlayBufRx[TEST_PLAY_BUF_COUNT][TEST_PLAY_BUF_BYTES] __attribute__((aligned(256)));
static uint8_t           gPlayLoopjobTx[TEST_PLAY_BUF_BYTES]                  __attribute__((aligned(256)));
static uint8_t           gPlayLoopjobRx[TEST_PLAY_BUF_BYTES]                  __attribute__((aligned(256)));
static MCASP_Transaction gPlayTxn[TEST_PLAY_BUF_COUNT];
static MCASP_Transaction gPlayTxnRx[TEST_PLAY_BUF_COUNT];
static const uint32_t    gPlaySizes[TEST_PLAY_SIZES] = { 16U, 24U, 32U };

/* ========================================================================== */
/*                            Helper functions                                */
/* ========================================================================== */

static uint32_t TestPlay_wordMask(uint32_t wordBits)
{
    return (wordBits >= 32U) ? 0xFFFFFFFFU : ((1U << wordBits) - 1U);
}

/* XSSZ / RSSZ field value: slot size in bits is (field + 1) * 2. */
static uint32_t TestPlay_slotField(uint32_t slotBits)
{
    return ((slotBits / 2U) - 1U) << 4U;
}

/* Ramp samples are written as little-endian words of 'wbc' bytes. */
static void TestPlay_fillRamp(uint32_t wbc, uint32_t wordMask)
{
    uint32_t i, j, k, n = 0U;
    for (i = 0U; i < TEST_PLAY_BUF_COUNT; i++)
    {
        for (j = 0U; j + wbc <= TEST_PLAY_BUF_BYTES; j += wbc)
        {
            uint32_t sample = (n++ * 0x010203U + 1U) & wordMask;
            for (k = 0U; k < wbc; k++)
            {
                gPlayBuf[i][j + k] = (uint8_t)(sample >> (8U * k));
            }
        }
    }
    CacheP_wb(gPlayBuf, sizeof(gPlayBuf), CacheP_TYPE_ALL);
}

/*
 * TX XROT, TRM Table 12-12 (integer representation); same as
 * TestPkd_refTxRot in the loopback matrix. WORD is the word size rounded up to
 * a multiple of 4 bits, SLOT the slot size in bits.
 */
static uint32_t TestPlay_txRot(uint32_t slot, uint32_t word, uint8_t msb, uint8_t left)
{
    uint32_t WORD = ((word + 3U) / 4U) * 4U;
    uint32_t rotBits = msb ? (left ? WORD : slot)
                           : (left ? 0U : ((32U - (slot - WORD)) % 32U));
    return (rotBits / 4U) % 8U;
}

/* RX RROT, TRM Table 12-14 (integer representation); same as TestPkd_refRxRot. */
static uint32_t TestPlay_rxRot(uint32_t slot, uint32_t word, uint8_t msb, uint8_t left)
{
    uint32_t WORD = ((word + 3U) / 4U) * 4U;
    uint32_t rotBits = msb ? (left ? (slot - WORD) : 0U)
                           : (left ? (32U - slot) : (32U - WORD));
    return (rotBits / 4U) % 8U;
}

/*
 * Bit-clock dividers that keep the frame near 48 kHz for each slot size (2
 * slots per frame). The stereo syscfg is generated for one slot size; this
 * test changes the slot size at run time, so the dividers are set here. The
 * AUX clock implied by the working 24-bit chime example (HCLKXDIV 3, CLKXDIV 7
 * -> 47.619 kHz) is 48 MHz:
 *   16-bit: 1 x 31 -> 48.387 kHz    24-bit: 3 x 7 -> 47.619 kHz
 *   32-bit: 2 x 8  -> 46.875 kHz (the stereo default)
 */
static void TestPlay_clockDividers(uint32_t slotBits, uint32_t *hclkDiv, uint32_t *clkDiv)
{
    switch (slotBits)
    {
        case 16U: *hclkDiv = 1U; *clkDiv = 31U; break;
        case 24U: *hclkDiv = 3U; *clkDiv = 7U;  break;
        default:  *hclkDiv = 2U; *clkDiv = 8U;  break;  /* 32 */
    }
}

/* Replace only the divider fields of ACLK(X/R)CTL [4:0] and AHCLK(X/R)CTL [11:0]. */
static void TestPlay_setClock(MCASP_ClockConfig *clk, uint32_t hclkDiv, uint32_t clkDiv)
{
    clk->aClk  = (clk->aClk  & ~0x1FU)  | ((clkDiv  - 1U) & 0x1FU);
    clk->hiClk = (clk->hiClk & ~0xFFFU) | ((hclkDiv - 1U) & 0xFFFU);
}

/* As in the example: a completed TX buffer is queued for RX and vice versa. */
static void TestPlay_txcb(MCASP_Handle handle, MCASP_Transaction *txn)
{
    (void)MCASP_submitRx(handle, txn);
}

static void TestPlay_rxcb(MCASP_Handle handle, MCASP_Transaction *txn)
{
    (void)MCASP_submitTx(handle, txn);
}

/*
 * Play one slot x word combination. Returns SystemP_SUCCESS when all
 * transactions completed and no TX underrun was flagged.
 */
static int32_t TestPlay_runCombo(uint32_t slotBits, uint32_t wordBits,
                                 uint8_t msb, uint8_t left)
{
    int32_t              status = SystemP_SUCCESS;
    MCASP_OpenParams    *op     = &gMcaspOpenParams[CONFIG_MCASP0];
    MCASP_Attrs         *a      = (MCASP_Attrs *)gMcaspConfig[CONFIG_MCASP0].attrs;
    const CSL_McaspRegs *pReg   = (const CSL_McaspRegs *)a->baseAddr;
    MCASP_Handle         mcaspHandle;
    uint32_t             wbc    = (wordBits + 7U) / 8U;
    /* Transaction byte count must be a multiple of wbc * water level, so use
     * the largest such multiple that fits the buffer (as in the loopback matrix) */
    uint32_t             unit   = wbc * ((a->rxFifoWaterLevel != 0U) ? a->rxFifoWaterLevel : 1U);
    uint32_t             count  = ((TEST_PLAY_BUF_BYTES / unit) * unit) / wbc;
    uint32_t             i;
    uint32_t             xstat;
    char                 valueChar;
    int32_t              scanStatus;
    /* Saved configuration, restored on exit */
    const uint32_t       savedMask = a->hwCfg.tx.mask;
    const uint32_t       savedFmt  = a->hwCfg.tx.fmt;
    const uint32_t       savedSize = a->txSlotSize;
    const uint32_t       savedRxMask = a->hwCfg.rx.mask;
    const uint32_t       savedRxFmt  = a->hwCfg.rx.fmt;
    const uint32_t       savedRxSize = a->rxSlotSize;
    const uint8_t        savedPacked = a->isPackedData;
    const MCASP_ClockConfig savedTxClk = a->hwCfg.tx.clk;
    const MCASP_ClockConfig savedRxClk = a->hwCfg.rx.clk;
    uint32_t             hclkDiv;
    uint32_t             clkDiv;

    /* Slot / word configuration for this combination, before the driver open */
    a->isPackedData  = 1U;
    a->hwCfg.tx.mask = TestPlay_wordMask(wordBits);
    a->hwCfg.tx.fmt  = (msb ? XFMT_XRVRS_MSB : 0U) | XFMT_XDATDLY_1 |
                       TestPlay_slotField(slotBits) |
                       TestPlay_txRot(slotBits, wordBits, msb, left);
    a->txSlotSize    = slotBits;
    a->hwCfg.rx.mask = TestPlay_wordMask(wordBits);
    a->hwCfg.rx.fmt  = (msb ? XFMT_XRVRS_MSB : 0U) | XFMT_XDATDLY_1 |
                       TestPlay_slotField(slotBits) |
                       TestPlay_rxRot(slotBits, wordBits, msb, left);
    a->rxSlotSize    = slotBits;

    /* Keep the frame rate near 48 kHz for this slot size */
    TestPlay_clockDividers(slotBits, &hclkDiv, &clkDiv);
    TestPlay_setClock(&a->hwCfg.tx.clk, hclkDiv, clkDiv);
    TestPlay_setClock(&a->hwCfg.rx.clk, hclkDiv, clkDiv);

    op->txCallbackFxn      = TestPlay_txcb;
    op->rxCallbackFxn      = TestPlay_rxcb;
    op->txLoopjobBuf       = gPlayLoopjobTx;
    op->txLoopjobBufLength = count;      /* words */
    op->rxLoopjobBuf       = gPlayLoopjobRx;
    op->rxLoopjobBufLength = count;

    /* Fill the TX ramp and clear the RX / loopjob buffers */
    TestPlay_fillRamp(wbc, TestPlay_wordMask(wordBits));
    memset(gPlayBufRx, 0, sizeof(gPlayBufRx));
    memset(gPlayLoopjobTx, 0, sizeof(gPlayLoopjobTx));
    memset(gPlayLoopjobRx, 0, sizeof(gPlayLoopjobRx));
    CacheP_wb(gPlayBufRx, sizeof(gPlayBufRx), CacheP_TYPE_ALL);
    CacheP_wb(gPlayLoopjobTx, sizeof(gPlayLoopjobTx), CacheP_TYPE_ALL);
    CacheP_wb(gPlayLoopjobRx, sizeof(gPlayLoopjobRx), CacheP_TYPE_ALL);

    /* The generated code opens the driver at start-up (as in the stereo
     * example); close it, then re-open with this combination's format */
    if (gMcaspHandle[CONFIG_MCASP0] != NULL)
    {
        MCASP_close(gMcaspHandle[CONFIG_MCASP0]);
        gMcaspHandle[CONFIG_MCASP0] = NULL;
    }
    gMcaspHandle[CONFIG_MCASP0] = MCASP_open(CONFIG_MCASP0, op);
    if (NULL == gMcaspHandle[CONFIG_MCASP0])
    {
        DebugP_logError("MCASP open failed for instance 0 !!!\r\n");
        status = SystemP_FAILURE;
    }

    ClockP_usleep(100);

    if (status == SystemP_SUCCESS)
    {
        /* Configure codec, then set the DAC / ADC word length for this slot size */
        status = Board_codecConfig();
        if (status == SystemP_SUCCESS)
        {
            status = Board_dacSetWordLength(wordBits);
        }
        if (status == SystemP_SUCCESS)
        {
            status = Board_adcSetWordLength(wordBits);
        }
    }

    if (status == SystemP_SUCCESS)
    {
        mcaspHandle = MCASP_getHandle(CONFIG_MCASP0);

        /* Prepare and submit audio transaction transmit objects */
        for (i = 0U; i < TEST_PLAY_BUF_COUNT; i++)
        {
            gPlayTxn[i].buf     = (void *)&gPlayBuf[i][0];
            gPlayTxn[i].count   = count;
            gPlayTxn[i].timeout = 0xFFFFFFU;
            (void)MCASP_submitTx(mcaspHandle, &gPlayTxn[i]);
        }

        /* Prepare and submit audio transaction receive objects */
        for (i = 0U; i < TEST_PLAY_BUF_COUNT; i++)
        {
            gPlayTxnRx[i].buf     = (void *)&gPlayBufRx[i][0];
            gPlayTxnRx[i].count   = count;
            gPlayTxnRx[i].timeout = 0xFFFFFFU;
            (void)MCASP_submitRx(mcaspHandle, &gPlayTxnRx[i]);
        }

        CSL_REG32_WR(&pReg->XSTAT, (uint32_t)0x1FFU);

        /* Trigger McASP receive operation */
        status = MCASP_startTransferRx(mcaspHandle);
        DebugP_assert(status == SystemP_SUCCESS);

        /* Trigger McASP transmit operation */
        status = MCASP_startTransferTx(mcaspHandle);
        DebugP_assert(status == SystemP_SUCCESS);

        DebugP_log("[PLAY] slot %u word %u %s %s playing. Enter your response on UART terminal",
                   slotBits, wordBits, msb ? "MSB" : "LSB", left ? "left" : "right");
        do
        {
            DebugP_log("\r\nStop the demo? (y/n) : ");
            scanStatus = DebugP_scanf("%c", &valueChar);
            DebugP_assert(scanStatus == SystemP_SUCCESS);
        } while (valueChar != 'y');

        xstat = CSL_REG32_RD(&pReg->XSTAT);
        if (xstat & CSL_MCASP_XSTAT_XUNDRN_MASK)
        {
            DebugP_log("[PLAY] slot %u word %u %s %s: TX underrun, XSTAT=0x%08X\r\n",
                            slotBits, wordBits, msb ? "MSB" : "LSB", left ? "left" : "right", xstat);
            status = SystemP_FAILURE;
        }

        MCASP_stopTransferTx(mcaspHandle);
        MCASP_stopTransferRx(mcaspHandle);
    }

    /* Leave the driver closed so the next combination can re-open it with its own format */
    if (gMcaspHandle[CONFIG_MCASP0] != NULL)
    {
        MCASP_Transaction *t;
        do { t = MCASP_withdrawTx(gMcaspHandle[CONFIG_MCASP0]); } while (t != NULL);
        do { t = MCASP_withdrawRx(gMcaspHandle[CONFIG_MCASP0]); } while (t != NULL);
        MCASP_close(gMcaspHandle[CONFIG_MCASP0]);
        gMcaspHandle[CONFIG_MCASP0] = NULL;
    }

    a->isPackedData  = savedPacked;
    a->hwCfg.tx.mask = savedMask;
    a->hwCfg.tx.fmt  = savedFmt;
    a->txSlotSize    = savedSize;
    a->hwCfg.rx.mask = savedRxMask;
    a->hwCfg.rx.fmt  = savedRxFmt;
    a->rxSlotSize    = savedRxSize;
    a->hwCfg.tx.clk  = savedTxClk;
    a->hwCfg.rx.clk  = savedRxClk;
    return status;
}

/* ========================================================================== */
/*                              Test functions                                */
/* ========================================================================== */

/*
 * Slot size = word size for 16, 24 and 32 bits x MSB/LSB first x left/right
 * aligned (12 configurations). The codec word length (TAD5212 / PCM6240)
 * follows the slot size, so only equal sizes are supported. Mask is the low
 * 'word' bits; XROT / RROT follow TRM Tables 12-12 / 12-14 (integer
 * representation).
 */
static void TestMcasp_playback_slotWordMatrix(void *args)
{
    uint32_t sIdx, order, align;
    char     msg[64];

    for (sIdx = 0U; sIdx < TEST_PLAY_SIZES; sIdx++)
    {
        for (order = 0U; order < 2U; order++)
        {
            for (align = 0U; align < 2U; align++)
            {
                uint8_t msb  = (uint8_t)(1U - order);
                uint8_t left = (uint8_t)align;
                int32_t status = TestPlay_runCombo(gPlaySizes[sIdx], gPlaySizes[sIdx],
                                                   msb, left);
                snprintf(msg, sizeof(msg), "playback slot=word=%u %s %s failed",
                         gPlaySizes[sIdx], msb ? "MSB" : "LSB",
                         left ? "left" : "right");
                TEST_ASSERT_EQUAL_INT32_MESSAGE(SystemP_SUCCESS, status, msg);
            }
        }
    }
}

/* ========================================================================== */
/*                                  Entry                                     */
/* ========================================================================== */

void test_main(void *args)
{
    UNITY_BEGIN();
    RUN_TEST(TestMcasp_playback_slotWordMatrix, 13717, NULL);
    UNITY_END();
}

void setUp(void) { }
void tearDown(void) { }

/* Callbacks referenced by the generated driver configuration */
void mcasp_txcb(MCASP_Handle handle, MCASP_Transaction *transaction)
{
    TestPlay_txcb(handle, transaction);
}

void mcasp_rxcb(MCASP_Handle handle, MCASP_Transaction *transaction)
{
    TestPlay_rxcb(handle, transaction);
}
