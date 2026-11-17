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
 * \file  test_mcasp_packed_data.c
 * \brief Comprehensive tests for MCASP packed data transfer.
 *
 *   INTERNAL LOOPBACK  – dlbCtl=0x7  (TX serializer wired to RX internally;
 *                        data is verified byte-for-byte in the RX buffer)
 *
 * Unit tests (wordByteCount / rotation formulas) are mode-independent.
 *
 * Test groups:
 *   13723 – wordByteCount from mask (all word sizes)
 *   13722 – TX XROT formula  (Table 12-12, all slot×word×order×align combos)
 *   13721 – RX RROT formula  (Table 12-14, all slot×word×order×align combos)
 *   13720 – Slot x word matrix: internal loopback, every slot >= word pair x MSB/LSB x left/right
 */

/* ========================================================================== */
/*                             Include Files                                  */
/* ========================================================================== */

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <kernel/dpl/DebugP.h>
#include <kernel/dpl/CacheP.h>
#include "ti_drivers_config.h"
#include "ti_drivers_open_close.h"
#include "ti_board_open_close.h"
#include <drivers/mcasp/v1/mcasp.h>
#include <drivers/mcasp/v1/mcasp_priv.h>
#include <drivers/hw_include/cslr_mcasp.h>
#include <unity.h>

/* ========================================================================== */
/*                           Macro Definitions                                */
/* ========================================================================== */

#define TEST_PKD_BUF_BYTES      (1280U)
#define TEST_PKD_MSG_COUNT      (2U)
#define TEST_PKD_TEST_COUNT     (2U)

/* dlbCtl values */
#define TEST_PKD_LBCTL_INTERNAL (0x7U)  /* enable internal digital loopback */
#define TEST_PKD_LBCTL_EXTERNAL (0x0U)  /* disable loopback → real TX pin    */

/* XFMT/RFMT field constants */
#define XFMT_XRVRS_MSB          (0x8000U)
#define XFMT_XDATDLY_1          (0x010000U)
#define XFMT_XSSZ_16            (0x70U)    /* XSSZ=7  (16-bit) */
#define XFMT_XSSZ_32            (0xF0U)    /* XSSZ=15 (32-bit) */
#define XFMT_XROT_0             (0x00U)
#define XFMT_XROT_4             (0x04U)

/* ========================================================================== */
/*                           External Declarations                            */
/* ========================================================================== */

extern MCASP_Handle       gMcaspHandle[];
extern MCASP_OpenParams   gMcaspOpenParams[];
extern MCASP_Config       gMcaspConfig[];
extern uint8_t            gTxLoopjobBuf0[];
extern uint8_t            gRxLoopjobBuf0[];

/* ========================================================================== */
/*                           Global Variables                                 */
/* ========================================================================== */

static uint8_t gPkdTxBuf[TEST_PKD_MSG_COUNT][TEST_PKD_BUF_BYTES] __attribute__((aligned(256)));
static uint8_t gPkdRxBuf[TEST_PKD_MSG_COUNT][TEST_PKD_BUF_BYTES] __attribute__((aligned(256)));
static MCASP_Transaction gPkdTxnTx[TEST_PKD_MSG_COUNT];
static MCASP_Transaction gPkdTxnRx[TEST_PKD_MSG_COUNT];
volatile uint32_t gPkdCntTx = 0U;
volatile uint32_t gPkdCntRx = 0U;

/* ========================================================================== */
/*                     Test Table Definitions                                 */
/* ========================================================================== */

typedef struct
{
    uint32_t    mask;           /* XMASK/RMASK for a word of N significant bits */
    uint32_t    expectedWbc;
    const char *desc;
} TestPkd_MaskEntry_t;

/*
 * XMASK/RMASK is always the lowest N bits of the word (the mask is applied
 * before XROT on TX and after RROT on RX, TRM Figures 12-25 / 12-26), so the
 * mask depends only on the word size. Left/right alignment inside the slot
 * comes from XROT / RROT, not from the mask.
 * wordByteCount = ceil(popcount/8).
 */
static const TestPkd_MaskEntry_t gMaskTable[] =
{
    { 0x00000000U, 0U, "w=0  0x00000000 → wbc=0 (invalid)" },
    { 0x0000000FU, 1U, "w=4  0x0000000F → wbc=1" },
    { 0x000000FFU, 1U, "w=8  0x000000FF → wbc=1" },
    { 0x00000FFFU, 2U, "w=12 0x00000FFF → wbc=2" },
    { 0x0000FFFFU, 2U, "w=16 0x0000FFFF → wbc=2" },
    { 0x000FFFFFU, 3U, "w=20 0x000FFFFF → wbc=3" },
    { 0x00FFFFFFU, 3U, "w=24 0x00FFFFFF → wbc=3" },
    { 0x0FFFFFFFU, 4U, "w=28 0x0FFFFFFF → wbc=4" },
    { 0xFFFFFFFFU, 4U, "w=32 0xFFFFFFFF → wbc=4" },
};

#define MASK_TABLE_COUNT  (sizeof(gMaskTable) / sizeof(gMaskTable[0]))

/*
 * Rotation table: pre-computed expected XROT/RROT for every
 * (slotSize × wordSize × msbFirst × leftAlign) combination.
 *
 * Expected values computed from:
 *   TX XROT: Table 12-12 (Integer, AM275x TRM)
 *   RX RROT: Table 12-14 (Integer, AM275x TRM)
 * WORD = ceil(wordSize/4)*4, rotation encoded as bits/4 % 8.
 */
typedef struct
{
    uint32_t    slotSize;
    uint32_t    wordSize;
    uint8_t     msbFirst;   /* 1=MSB, 0=LSB */
    uint8_t     leftAlign;  /* 1=Left, 0=Right */
    uint32_t    expTxRot;
    uint32_t    expRxRot;
    const char *desc;
} TestPkd_RotEntry_t;

/* Reference C implementations (mirror the SysConfig JS formulas) */
static uint32_t TestPkd_refTxRot(uint32_t slot, uint32_t word,
                                  uint8_t msb, uint8_t left)
{
    uint32_t WORD = ((word + 3U) / 4U) * 4U;
    /* TRM Table 12-12, integer representation */
    uint32_t rotBits = msb ? (left ? WORD : slot)
                           : (left ? 0U : ((32U - (slot - WORD)) % 32U));
    return (rotBits / 4U) % 8U;
}

static uint32_t TestPkd_refRxRot(uint32_t slot, uint32_t word,
                                  uint8_t msb, uint8_t left)
{
    uint32_t WORD = ((word + 3U) / 4U) * 4U;
    /* TRM Table 12-14, integer representation */
    uint32_t rotBits = msb ? (left ? (slot - WORD) : 0U)
                           : (left ? (32U - slot) : (32U - WORD));
    return (rotBits / 4U) % 8U;
}

/*
 * Table covers slot ∈ {8,12,16,20,24,28,32} and representative word sizes.
 * All 4 (order × align) combinations for each (slot, word) pair.
 */
static const TestPkd_RotEntry_t gRotTable[] =
{
    /* --- slot=8 --- */
    {  8U, 4U,1U,0U,2U,0U,"s=8  w=4  MSB right"},
    {  8U, 4U,1U,1U,1U,1U,"s=8  w=4  MSB left" },
    {  8U, 4U,0U,0U,7U,7U,"s=8  w=4  LSB right"},
    {  8U, 4U,0U,1U,0U,6U,"s=8  w=4  LSB left" },
    {  8U, 8U,1U,0U,2U,0U,"s=8  w=8  MSB right"},
    {  8U, 8U,1U,1U,2U,0U,"s=8  w=8  MSB left" },
    {  8U, 8U,0U,0U,0U,6U,"s=8  w=8  LSB right"},
    {  8U, 8U,0U,1U,0U,6U,"s=8  w=8  LSB left" },

    /* --- slot=12 --- */
    { 12U, 4U,1U,0U,3U,0U,"s=12 w=4  MSB right"},
    { 12U, 4U,1U,1U,1U,2U,"s=12 w=4  MSB left" },
    { 12U, 4U,0U,0U,6U,7U,"s=12 w=4  LSB right"},
    { 12U, 4U,0U,1U,0U,5U,"s=12 w=4  LSB left" },
    { 12U,12U,1U,0U,3U,0U,"s=12 w=12 MSB right"},
    { 12U,12U,1U,1U,3U,0U,"s=12 w=12 MSB left" },
    { 12U,12U,0U,0U,0U,5U,"s=12 w=12 LSB right"},
    { 12U,12U,0U,1U,0U,5U,"s=12 w=12 LSB left" },

    /* --- slot=16 --- */
    { 16U, 4U,1U,0U,4U,0U,"s=16 w=4  MSB right"},
    { 16U, 4U,1U,1U,1U,3U,"s=16 w=4  MSB left" },
    { 16U, 4U,0U,0U,5U,7U,"s=16 w=4  LSB right"},
    { 16U, 4U,0U,1U,0U,4U,"s=16 w=4  LSB left" },
    { 16U, 8U,1U,0U,4U,0U,"s=16 w=8  MSB right"},
    { 16U, 8U,1U,1U,2U,2U,"s=16 w=8  MSB left" },
    { 16U, 8U,0U,0U,6U,6U,"s=16 w=8  LSB right"},
    { 16U, 8U,0U,1U,0U,4U,"s=16 w=8  LSB left" },
    { 16U,12U,1U,0U,4U,0U,"s=16 w=12 MSB right"},
    { 16U,12U,1U,1U,3U,1U,"s=16 w=12 MSB left" },
    { 16U,12U,0U,0U,7U,5U,"s=16 w=12 LSB right"},
    { 16U,12U,0U,1U,0U,4U,"s=16 w=12 LSB left" },
    { 16U,16U,1U,0U,4U,0U,"s=16 w=16 MSB right"},
    { 16U,16U,1U,1U,4U,0U,"s=16 w=16 MSB left" },
    { 16U,16U,0U,0U,0U,4U,"s=16 w=16 LSB right"},
    { 16U,16U,0U,1U,0U,4U,"s=16 w=16 LSB left" },

    /* --- slot=20 --- */
    { 20U, 8U,1U,0U,5U,0U,"s=20 w=8  MSB right"},
    { 20U, 8U,1U,1U,2U,3U,"s=20 w=8  MSB left" },
    { 20U, 8U,0U,0U,5U,6U,"s=20 w=8  LSB right"},
    { 20U, 8U,0U,1U,0U,3U,"s=20 w=8  LSB left" },
    { 20U,16U,1U,0U,5U,0U,"s=20 w=16 MSB right"},
    { 20U,16U,1U,1U,4U,1U,"s=20 w=16 MSB left" },
    { 20U,16U,0U,0U,7U,4U,"s=20 w=16 LSB right"},
    { 20U,16U,0U,1U,0U,3U,"s=20 w=16 LSB left" },
    { 20U,20U,1U,0U,5U,0U,"s=20 w=20 MSB right"},
    { 20U,20U,1U,1U,5U,0U,"s=20 w=20 MSB left" },
    { 20U,20U,0U,0U,0U,3U,"s=20 w=20 LSB right"},
    { 20U,20U,0U,1U,0U,3U,"s=20 w=20 LSB left" },

    /* --- slot=24 --- */
    { 24U, 8U,1U,0U,6U,0U,"s=24 w=8  MSB right"},
    { 24U, 8U,1U,1U,2U,4U,"s=24 w=8  MSB left" },
    { 24U, 8U,0U,0U,4U,6U,"s=24 w=8  LSB right"},
    { 24U, 8U,0U,1U,0U,2U,"s=24 w=8  LSB left" },
    { 24U,16U,1U,0U,6U,0U,"s=24 w=16 MSB right"},
    { 24U,16U,1U,1U,4U,2U,"s=24 w=16 MSB left" },
    { 24U,16U,0U,0U,6U,4U,"s=24 w=16 LSB right"},
    { 24U,16U,0U,1U,0U,2U,"s=24 w=16 LSB left" },
    { 24U,20U,1U,0U,6U,0U,"s=24 w=20 MSB right"},
    { 24U,20U,1U,1U,5U,1U,"s=24 w=20 MSB left" },
    { 24U,20U,0U,0U,7U,3U,"s=24 w=20 LSB right"},
    { 24U,20U,0U,1U,0U,2U,"s=24 w=20 LSB left" },
    { 24U,24U,1U,0U,6U,0U,"s=24 w=24 MSB right"},
    { 24U,24U,1U,1U,6U,0U,"s=24 w=24 MSB left" },
    { 24U,24U,0U,0U,0U,2U,"s=24 w=24 LSB right"},
    { 24U,24U,0U,1U,0U,2U,"s=24 w=24 LSB left" },

    /* --- slot=28 --- */
    { 28U,16U,1U,0U,7U,0U,"s=28 w=16 MSB right"},
    { 28U,16U,1U,1U,4U,3U,"s=28 w=16 MSB left" },
    { 28U,16U,0U,0U,5U,4U,"s=28 w=16 LSB right"},
    { 28U,16U,0U,1U,0U,1U,"s=28 w=16 LSB left" },
    { 28U,28U,1U,0U,7U,0U,"s=28 w=28 MSB right"},
    { 28U,28U,1U,1U,7U,0U,"s=28 w=28 MSB left" },
    { 28U,28U,0U,0U,0U,1U,"s=28 w=28 LSB right"},
    { 28U,28U,0U,1U,0U,1U,"s=28 w=28 LSB left" },

    /* --- slot=32 --- */
    { 32U, 4U,1U,0U,0U,0U,"s=32 w=4  MSB right"},
    { 32U, 4U,1U,1U,1U,7U,"s=32 w=4  MSB left" },
    { 32U, 4U,0U,0U,1U,7U,"s=32 w=4  LSB right"},
    { 32U, 4U,0U,1U,0U,0U,"s=32 w=4  LSB left" },
    { 32U, 8U,1U,0U,0U,0U,"s=32 w=8  MSB right"},
    { 32U, 8U,1U,1U,2U,6U,"s=32 w=8  MSB left" },
    { 32U, 8U,0U,0U,2U,6U,"s=32 w=8  LSB right"},
    { 32U, 8U,0U,1U,0U,0U,"s=32 w=8  LSB left" },
    { 32U,12U,1U,0U,0U,0U,"s=32 w=12 MSB right"},
    { 32U,12U,1U,1U,3U,5U,"s=32 w=12 MSB left" },
    { 32U,12U,0U,0U,3U,5U,"s=32 w=12 LSB right"},
    { 32U,12U,0U,1U,0U,0U,"s=32 w=12 LSB left" },
    { 32U,16U,1U,0U,0U,0U,"s=32 w=16 MSB right"},
    { 32U,16U,1U,1U,4U,4U,"s=32 w=16 MSB left" },
    { 32U,16U,0U,0U,4U,4U,"s=32 w=16 LSB right"},
    { 32U,16U,0U,1U,0U,0U,"s=32 w=16 LSB left" },
    { 32U,20U,1U,0U,0U,0U,"s=32 w=20 MSB right"},
    { 32U,20U,1U,1U,5U,3U,"s=32 w=20 MSB left" },
    { 32U,20U,0U,0U,5U,3U,"s=32 w=20 LSB right"},
    { 32U,20U,0U,1U,0U,0U,"s=32 w=20 LSB left" },
    { 32U,24U,1U,0U,0U,0U,"s=32 w=24 MSB right"},
    { 32U,24U,1U,1U,6U,2U,"s=32 w=24 MSB left" },
    { 32U,24U,0U,0U,6U,2U,"s=32 w=24 LSB right"},
    { 32U,24U,0U,1U,0U,0U,"s=32 w=24 LSB left" },
    { 32U,28U,1U,0U,0U,0U,"s=32 w=28 MSB right"},
    { 32U,28U,1U,1U,7U,1U,"s=32 w=28 MSB left" },
    { 32U,28U,0U,0U,7U,1U,"s=32 w=28 LSB right"},
    { 32U,28U,0U,1U,0U,0U,"s=32 w=28 LSB left" },
    { 32U,32U,1U,0U,0U,0U,"s=32 w=32 MSB right"},
    { 32U,32U,1U,1U,0U,0U,"s=32 w=32 MSB left" },
    { 32U,32U,0U,0U,0U,0U,"s=32 w=32 LSB right"},
    { 32U,32U,0U,1U,0U,0U,"s=32 w=32 LSB left" },
};

#define ROT_TABLE_COUNT  (sizeof(gRotTable) / sizeof(gRotTable[0]))

/* ========================================================================== */
/*                     Helper Structures and Functions                        */
/* ========================================================================== */

typedef struct
{
    uint32_t txMask;
    uint32_t txFmt;
    uint32_t rxMask;
    uint32_t rxFmt;
    uint32_t txSlotSize;
    uint32_t rxSlotSize;
    uint32_t dlbCtl;
    uint8_t  isPackedData;
} TestPkd_HwSave_t;

static void TestPkd_saveHwCfg(uint32_t instId, TestPkd_HwSave_t *s)
{
    MCASP_Attrs *a = (MCASP_Attrs *)gMcaspConfig[instId].attrs;
    s->txMask     = a->hwCfg.tx.mask;
    s->txFmt      = a->hwCfg.tx.fmt;
    s->rxMask     = a->hwCfg.rx.mask;
    s->rxFmt      = a->hwCfg.rx.fmt;
    s->txSlotSize = a->txSlotSize;
    s->rxSlotSize = a->rxSlotSize;
    s->dlbCtl     = a->hwCfg.gbl.dlbCtl;
    s->isPackedData = a->isPackedData;
}

static void TestPkd_restoreHwCfg(uint32_t instId, const TestPkd_HwSave_t *s)
{
    MCASP_Attrs *a = (MCASP_Attrs *)gMcaspConfig[instId].attrs;
    a->hwCfg.tx.mask = s->txMask;
    a->hwCfg.tx.fmt  = s->txFmt;
    a->hwCfg.rx.mask = s->rxMask;
    a->hwCfg.rx.fmt  = s->rxFmt;
    a->txSlotSize    = s->txSlotSize;
    a->rxSlotSize    = s->rxSlotSize;
    a->hwCfg.gbl.dlbCtl = s->dlbCtl;
    a->isPackedData  = s->isPackedData;
}

void TestMcasp_pkd_txcb(MCASP_Handle handle, MCASP_Transaction *txn)
{
    gPkdCntTx++;
    if (gPkdCntTx < TEST_PKD_TEST_COUNT)
    {
        (void)MCASP_submitTx(handle, txn);
    }
}

void TestMcasp_pkd_rxcb(MCASP_Handle handle, MCASP_Transaction *txn)
{
    gPkdCntRx++;
    if (gPkdCntRx < TEST_PKD_TEST_COUNT)
    {
        (void)MCASP_submitRx(handle, txn);
    }
}

/* ========================================================================== */
/*          Slot size x word size matrix (slot, word in {8,16,24,32})         */
/* ========================================================================== */

#define TEST_PKD_MATRIX_SIZES   (4U)

static const uint32_t gPkdMatrixBits[TEST_PKD_MATRIX_SIZES] = { 8U, 16U, 24U, 32U };

/*
 * XMASK/RMASK for a word of 'wordBits' significant bits. The format unit
 * applies the mask first, then XROT, then XRVRS (TRM Figure 12-25), and the
 * DMA writes each sample right-justified into XBUF, so the mask always covers
 * the low 'wordBits' bits. Alignment inside the slot comes from XROT / RROT.
 */
static uint32_t TestPkd_maskForWord(uint32_t wordBits)
{
    return (wordBits >= 32U) ? 0xFFFFFFFFU : ((1U << wordBits) - 1U);
}

/* Encoded XSSZ/RSSZ field (slot size in bits: (field + 1) * 2). */
static uint32_t TestPkd_slotSizeField(uint32_t slotBits)
{
    return ((slotBits / 2U) - 1U) << CSL_MCASP_XFMT_XSSZ_SHIFT;
}

/*
 * Apply a slot-size x word-size configuration for the given bit order and
 * alignment. The mask is the low 'word' bits (TestPkd_maskForWord); alignment
 * comes from XROT / RROT (TRM Tables 12-12 / 12-14), and MSB-first sets
 * XRVRS / RRVRS.
 */
static void TestPkd_setSlotWord(uint32_t instId, uint32_t slotBits,
                                uint32_t wordBits, uint8_t msb, uint8_t left,
                                uint32_t dlbCtl)
{
    MCASP_Attrs *a = (MCASP_Attrs *)gMcaspConfig[instId].attrs;
    uint32_t txRot = TestPkd_refTxRot(slotBits, wordBits, msb, left);
    uint32_t rxRot = TestPkd_refRxRot(slotBits, wordBits, msb, left);
    uint32_t rvrs  = msb ? XFMT_XRVRS_MSB : 0U;

    a->isPackedData  = 1U;
    a->hwCfg.tx.mask = TestPkd_maskForWord(wordBits);
    a->hwCfg.tx.fmt  = rvrs | XFMT_XDATDLY_1 |
                       TestPkd_slotSizeField(slotBits) | txRot;
    a->txSlotSize    = slotBits;
    a->hwCfg.rx.mask = TestPkd_maskForWord(wordBits);
    a->hwCfg.rx.fmt  = rvrs | XFMT_XDATDLY_1 |
                       TestPkd_slotSizeField(slotBits) | rxRot;
    a->rxSlotSize    = slotBits;
    a->hwCfg.gbl.dlbCtl = dlbCtl;
}

/*
 * Internal loopback for a given word size. The buffer holds 'wbc' bytes per
 * sample, so the transaction count is TEST_PKD_BUF_BYTES / wbc. The matrix
 * word sizes are whole bytes (8/16/24/32 bits), so each sample is compared
 * as-is (little-endian, wbc bytes per sample).
 */
static int32_t TestPkd_runLoopbackWord(uint32_t instId, MCASP_OpenParams *op,
                                       uint32_t slotBits, uint32_t wordBits,
                                       uint8_t left)
{
    int32_t      status = SystemP_SUCCESS;
    MCASP_Handle handle;
    MCASP_Attrs *attrs = (MCASP_Attrs *)gMcaspConfig[instId].attrs;
    uint32_t     wbc   = (wordBits + 7U) / 8U;
    /* The driver requires the transaction byte count to be a multiple of
     * wbc * water level. */
    uint32_t     unit  = wbc * ((attrs->rxFifoWaterLevel != 0U) ? attrs->rxFifoWaterLevel : 1U);
    uint32_t     count = ((TEST_PKD_BUF_BYTES / unit) * unit) / wbc;
    /* XMASK/RMASK programmed for this slot/word/alignment (for the log only) */
    uint32_t     hwMask = TestPkd_maskForWord(wordBits);
    uint32_t     i, j, k;

    MCASP_close(gMcaspHandle[instId]);
    gMcaspHandle[instId] = NULL;

    op->txLoopjobBuf       = gTxLoopjobBuf0;
    op->rxLoopjobBuf       = gRxLoopjobBuf0;
    op->txCallbackFxn      = TestMcasp_pkd_txcb;
    op->rxCallbackFxn      = TestMcasp_pkd_rxcb;
    op->txLoopjobBufLength = count;     /* loopjob length is in words */
    op->rxLoopjobBufLength = count;

    handle = MCASP_open(instId, op);
    if (handle == NULL)
    {
        status = SystemP_FAILURE;
    }

    if (status == SystemP_SUCCESS)
    {
        gPkdCntTx = 0U;
        gPkdCntRx = 0U;

        for (i = 0U; i < TEST_PKD_MSG_COUNT; i++)
        {
            for (j = 0U; j < TEST_PKD_BUF_BYTES; j++)
            {
                /* Distinct per message and per byte so a swap is detected */
                gPkdTxBuf[i][j] = (uint8_t)((j * 7U) + (i * 53U) + 1U);
                gPkdRxBuf[i][j] = 0U;
            }
        }
        memset(gTxLoopjobBuf0, 0, TEST_PKD_BUF_BYTES);
        memset(gRxLoopjobBuf0, 0, TEST_PKD_BUF_BYTES);

        CacheP_wb(gPkdTxBuf,      sizeof(gPkdTxBuf),  CacheP_TYPE_ALL);
        CacheP_wb(gPkdRxBuf,      sizeof(gPkdRxBuf),  CacheP_TYPE_ALL);
        CacheP_wb(gTxLoopjobBuf0, TEST_PKD_BUF_BYTES, CacheP_TYPE_ALL);
        CacheP_wb(gRxLoopjobBuf0, TEST_PKD_BUF_BYTES, CacheP_TYPE_ALL);

        for (i = 0U; i < TEST_PKD_MSG_COUNT; i++)
        {
            gPkdTxnRx[i].buf     = (void *)&gPkdRxBuf[i][0];
            gPkdTxnRx[i].count   = count;
            gPkdTxnRx[i].timeout = 0xFFFFFFU;
            MCASP_submitRx(handle, &gPkdTxnRx[i]);
        }
        for (i = 0U; i < TEST_PKD_MSG_COUNT; i++)
        {
            gPkdTxnTx[i].buf     = (void *)&gPkdTxBuf[i][0];
            gPkdTxnTx[i].count   = count;
            gPkdTxnTx[i].timeout = 0xFFFFFFU;
            MCASP_submitTx(handle, &gPkdTxnTx[i]);
        }

        status = MCASP_startTransferRx(handle);
        if (status == SystemP_SUCCESS)
        {
            status = MCASP_startTransferTx(handle);
        }

        if (status == SystemP_SUCCESS)
        {
            while ((gPkdCntTx < TEST_PKD_TEST_COUNT) ||
                   (gPkdCntRx < TEST_PKD_TEST_COUNT)) {}

            MCASP_stopTransferRx(handle);
            MCASP_stopTransferTx(handle);

            {
                MCASP_Transaction *t;
                do { t = MCASP_withdrawRx(handle); } while (t != NULL);
                do { t = MCASP_withdrawTx(handle); } while (t != NULL);
            }

            if (op->transferMode == MCASP_TRANSFER_MODE_DMA)
            {
                CacheP_inv(gPkdRxBuf, sizeof(gPkdRxBuf), CacheP_TYPE_ALL);
            }
        }

        /* Word sizes are whole bytes (wbc * 8 == wordBits), so compare every
         * byte of each sample as-is. */
        for (i = 0U; i < TEST_PKD_MSG_COUNT && status == SystemP_SUCCESS; i++)
        {
            for (j = 0U; j + wbc <= (count * wbc); j += wbc)
            {
                uint32_t txWord = 0U, rxWord = 0U;
                for (k = 0U; k < wbc; k++)
                {
                    txWord |= ((uint32_t)gPkdTxBuf[i][j + k]) << (8U * k);
                    rxWord |= ((uint32_t)gPkdRxBuf[i][j + k]) << (8U * k);
                }
                if (txWord != rxWord)
                {
                    DebugP_logError("msg %u sample %u: tx 0x%08X rx 0x%08X (hw mask 0x%08X)\r\n",
                                    i, j / wbc, txWord, rxWord, hwMask);
                    status = SystemP_FAILURE;
                    break;
                }
            }
        }
    }

    if (handle != NULL)
    {
        MCASP_close(handle);
    }
    gMcaspHandle[instId] = NULL;
    return status;
}

/* ========================================================================== */
/*                          Test Functions                                    */
/* ========================================================================== */

/* 13723: wordByteCount from mask (all word sizes) */
static void TestMcasp_pkd_wordByteCount(void *args)
{
    uint32_t i;
    for (i = 0U; i < MASK_TABLE_COUNT; i++)
    {
        TEST_ASSERT_EQUAL_UINT32_MESSAGE(
            gMaskTable[i].expectedWbc,
            MCASP_getWordByteCountFromMask(gMaskTable[i].mask),
            gMaskTable[i].desc);
    }
}

/*
 * 13722: TX XROT – all (slot × word × MSB/LSB × Left/Right) combinations.
 * Reference C implementation mirrors TRM Table 12-12 (Integer representation).
 */
static void TestMcasp_pkd_txRotAllCombinations(void *args)
{
    uint32_t i, computed;
    for (i = 0U; i < ROT_TABLE_COUNT; i++)
    {
        computed = TestPkd_refTxRot(gRotTable[i].slotSize, gRotTable[i].wordSize,
                                     gRotTable[i].msbFirst, gRotTable[i].leftAlign);
        TEST_ASSERT_EQUAL_UINT32_MESSAGE(gRotTable[i].expTxRot, computed,
                                          gRotTable[i].desc);
    }
}

/*
 * 13721: RX RROT – all (slot × word × MSB/LSB × Left/Right) combinations.
 * Reference C implementation mirrors TRM Table 12-14 (Integer representation).
 */
static void TestMcasp_pkd_rxRotAllCombinations(void *args)
{
    uint32_t i, computed;
    for (i = 0U; i < ROT_TABLE_COUNT; i++)
    {
        computed = TestPkd_refRxRot(gRotTable[i].slotSize, gRotTable[i].wordSize,
                                     gRotTable[i].msbFirst, gRotTable[i].leftAlign);
        TEST_ASSERT_EQUAL_UINT32_MESSAGE(gRotTable[i].expRxRot, computed,
                                          gRotTable[i].desc);
    }
}

/*
 * 13720: Slot x word matrix – internal loopback for every slot/word pair with
 * word <= slot (10 pairs) x {MSB, LSB first} x {left, right aligned}
 * (32 configurations: left/right is identical when word == slot, so only
 * right-aligned is run for those 4 pairs). The mask is always the low 'word'
 * bits (applied before the rotate, TRM Figure 12-25); XROT / RROT and XRVRS
 * follow TRM Tables 12-12 / 12-14 (integer representation).
 */
static void TestMcasp_pkd_slotWordLoopbackMatrix(void *args)
{
    MCASP_OpenParams *op     = (MCASP_OpenParams *)args;
    uint32_t          instId = (uint32_t)(op - &gMcaspOpenParams[0]);
    TestPkd_HwSave_t  saved;
    uint32_t          sIdx, wIdx, order, align;
    char              msg[64];

    TestPkd_saveHwCfg(instId, &saved);

    for (sIdx = 0U; sIdx < TEST_PKD_MATRIX_SIZES; sIdx++)
    {
        for (wIdx = 0U; wIdx <= sIdx; wIdx++)
        {
            for (order = 0U; order < 2U; order++)
            {
                for (align = 0U; align < ((wIdx == sIdx) ? 1U : 2U); align++)
                {
                    uint32_t slotBits = gPkdMatrixBits[sIdx];
                    uint32_t wordBits = gPkdMatrixBits[wIdx];
                    uint8_t  msb      = (uint8_t)(1U - order);
                    uint8_t  left     = (uint8_t)align;
                    int32_t  status;

                    TestPkd_setSlotWord(instId, slotBits, wordBits, msb, left,
                                        TEST_PKD_LBCTL_INTERNAL);
                    status = TestPkd_runLoopbackWord(instId, op, slotBits, wordBits, left);
                    TestPkd_restoreHwCfg(instId, &saved);

                    snprintf(msg, sizeof(msg), "loopback slot=%u word=%u %s %s mismatch",
                             slotBits, wordBits, msb ? "MSB" : "LSB",
                             left ? "left" : "right");
                    TEST_ASSERT_EQUAL_INT32_MESSAGE(SystemP_SUCCESS, status, msg);
                }
            }
        }
    }
}


/* ========================================================================== */

void TestMcasp_packedDataTests(void)
{
    /* --- Unit tests: wordByteCount --- */
    RUN_TEST(TestMcasp_pkd_wordByteCount,              13723, NULL);

    /* --- Unit tests: TX XROT / RX RROT all combinations --- */
    RUN_TEST(TestMcasp_pkd_txRotAllCombinations,       13722, NULL);
    RUN_TEST(TestMcasp_pkd_rxRotAllCombinations,       13721, NULL);

    /* --- Slot size x word size matrix (slot, word in {8,16,24,32}) --- */
    RUN_TEST(TestMcasp_pkd_slotWordLoopbackMatrix,     13720,
             (void*)&gMcaspOpenParams[CONFIG_MCASP0]);
}
