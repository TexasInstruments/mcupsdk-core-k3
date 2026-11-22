/*
 *  Copyright (C) 2024 Texas Instruments Incorporated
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

/*
 * SWASRC conversion chain: planning, memory layout, kernel setup, audio I/O
 * and the two processing stages. Ratio control is in swasrc_ctrl.c.
 *
 * Data path (the two FIFOs are single-producer / single-consumer):
 *
 *   writeInput --> RX FIFO (Q31 @ fin)
 *                    | stage A: Q31 -> float, [SSRC_in]
 *                  ASRC input block (float @ anchor_in, filled to 'blockSize' frames)
 *                    | stage B: ASRC, [SSRC_out], float -> Q31
 *                  TX FIFO (Q31 @ fout) --> readOutput
 *
 * Every kernel works on fixed size blocks, only the ASRC output length varies.
 * SSRC_out takes it in fixed chunks and keeps the rest (less than one chunk) in
 * its own input ring until the next block. With a power of two channel count
 * the Q31 <-> float kernels read the RX FIFO and write the TX FIFO in place.
 */

#include "swasrc_priv.h"

/* ========================================================================== */
/*                         Filter coefficient tables                          */
/* ========================================================================== */

/* ASRC polyphase prototype filters (read-only, the selected one is copied
 * into the instance memory). Mapping as in AUDIOLIB_asrc_d.c: up-conversion
 * and same rate use the input rate's "_to_48kHz" table, down-conversion has a
 * dedicated anti-alias table. */
static const float gSwAsrcH32_32to48[] = {
#include "AUDIOLIB_asrc/filt_coeffs/h32_32kHz_to_48kHz_rfmt.h"
};
static const float gSwAsrcH32_44to32[] = {
#include "AUDIOLIB_asrc/filt_coeffs/h32_44_1kHz_to_32kHz_rfmt.h"
};
static const float gSwAsrcH32_44to48[] = {
#include "AUDIOLIB_asrc/filt_coeffs/h32_44_1kHz_to_48kHz_rfmt.h"
};
static const float gSwAsrcH32_48to32[] = {
#include "AUDIOLIB_asrc/filt_coeffs/h32_48kHz_to_32kHz_rfmt.h"
};
static const float gSwAsrcH32_48to44[] = {
#include "AUDIOLIB_asrc/filt_coeffs/h32_48kHz_to_44_1kHz_rfmt.h"
};
static const float gSwAsrcH32_48to48[] = {
#include "AUDIOLIB_asrc/filt_coeffs/h32_48kHz_to_48kHz_rfmt.h"
};

typedef struct
{
    const float *pTable;
    uint32_t     bytes;
    const char  *pName;
} SwAsrc_FilterTable;

enum { SWASRC_F32TO48 = 0, SWASRC_F44TO32, SWASRC_F44TO48, SWASRC_F48TO32, SWASRC_F48TO44, SWASRC_F48TO48 };

static const SwAsrc_FilterTable gSwAsrcFilters[] = {
    { gSwAsrcH32_32to48, sizeof(gSwAsrcH32_32to48), "h32_32kHz_to_48kHz"   },
    { gSwAsrcH32_44to32, sizeof(gSwAsrcH32_44to32), "h32_44_1kHz_to_32kHz" },
    { gSwAsrcH32_44to48, sizeof(gSwAsrcH32_44to48), "h32_44_1kHz_to_48kHz" },
    { gSwAsrcH32_48to32, sizeof(gSwAsrcH32_48to32), "h32_48kHz_to_32kHz"   },
    { gSwAsrcH32_48to44, sizeof(gSwAsrcH32_48to44), "h32_48kHz_to_44_1kHz" },
    { gSwAsrcH32_48to48, sizeof(gSwAsrcH32_48to48), "h32_48kHz_to_48kHz"   },
};

/* SSRC half-band filters, shared by every x2 / x4 conversion */
static const float gSwAsrcSsrcDn1[] __attribute__((aligned(AUDIOLIB_L2DATA_ALIGNMENT))) = {
#include "AUDIOLIB_ssrc/filt_coeffs/halfband_filter_stage1_downsample2x_rfmt.h"
};
static const float gSwAsrcSsrcDn2[] __attribute__((aligned(AUDIOLIB_L2DATA_ALIGNMENT))) = {
#include "AUDIOLIB_ssrc/filt_coeffs/halfband_filter_stage2_downsample2x_rfmt.h"
};
static const float gSwAsrcSsrcUp1[] __attribute__((aligned(AUDIOLIB_L2DATA_ALIGNMENT))) = {
#include "AUDIOLIB_ssrc/filt_coeffs/halfband_filter_stage1_upsample2x_rfmt.h"
};
static const float gSwAsrcSsrcUp2[] __attribute__((aligned(AUDIOLIB_L2DATA_ALIGNMENT))) = {
#include "AUDIOLIB_ssrc/filt_coeffs/halfband_filter_stage2_upsample2x_rfmt.h"
};

/* ========================================================================== */
/*                         Small helpers                                      */
/* ========================================================================== */

static inline bool swasrc_isPow2(uint32_t x)
{
    return (x != 0U) && ((x & (x - 1U)) == 0U);
}

/* Smallest power of two >= x */
static uint32_t swasrc_clp2(uint32_t x)
{
    uint32_t p = 1U;

    while (p < x)
    {
        p <<= 1U;
    }
    return p;
}

static inline uint32_t swasrc_max(uint32_t a, uint32_t b)
{
    return (a > b) ? a : b;
}

static inline uint32_t swasrc_ceilDiv(uint32_t num, uint32_t den)
{
    return (num + den - 1U) / den;
}

static uint32_t swasrc_secToTicks(double sec, double tickSec)
{
    uint32_t ticks = (uint32_t)((sec / tickSec) + 0.5);

    return (ticks == 0U) ? 1U : ticks;
}

/*
 * The 15 supported rates: the anchor of each rate's family (32 / 44.1 / 48 kHz)
 * and the matching AUDIOLIB rate enums. The ASRC enum is only defined for the
 * anchors, the only rates the ASRC runs at.
 */
typedef struct
{
    uint32_t           hz;
    uint32_t           anchorHz;
    sample_rate_t      asrcRate;
    ssrc_sample_rate_t ssrcRate;
} SwAsrc_Rate;

static const SwAsrc_Rate gSwAsrcRates[] = {
    {   8000U, 32000U, SAMPLE_RATE_NA,    SSRC_SAMPLE_RATE_8000   },
    {  11025U, 44100U, SAMPLE_RATE_NA,    SSRC_SAMPLE_RATE_11025  },
    {  12000U, 48000U, SAMPLE_RATE_NA,    SSRC_SAMPLE_RATE_12000  },
    {  16000U, 32000U, SAMPLE_RATE_NA,    SSRC_SAMPLE_RATE_16000  },
    {  22050U, 44100U, SAMPLE_RATE_NA,    SSRC_SAMPLE_RATE_22050  },
    {  24000U, 48000U, SAMPLE_RATE_NA,    SSRC_SAMPLE_RATE_24000  },
    {  32000U, 32000U, SAMPLE_RATE_32000, SSRC_SAMPLE_RATE_32000  },
    {  44100U, 44100U, SAMPLE_RATE_44100, SSRC_SAMPLE_RATE_44100  },
    {  48000U, 48000U, SAMPLE_RATE_48000, SSRC_SAMPLE_RATE_48000  },
    {  64000U, 32000U, SAMPLE_RATE_NA,    SSRC_SAMPLE_RATE_64000  },
    {  88200U, 44100U, SAMPLE_RATE_NA,    SSRC_SAMPLE_RATE_88200  },
    {  96000U, 48000U, SAMPLE_RATE_NA,    SSRC_SAMPLE_RATE_96000  },
    { 128000U, 32000U, SAMPLE_RATE_NA,    SSRC_SAMPLE_RATE_128000 },
    { 176400U, 44100U, SAMPLE_RATE_NA,    SSRC_SAMPLE_RATE_176400 },
    { 192000U, 48000U, SAMPLE_RATE_NA,    SSRC_SAMPLE_RATE_192000 },
};

/* Table entry of a rate, NULL if the rate is not supported */
static const SwAsrc_Rate *swasrc_rate(uint32_t hz)
{
    const SwAsrc_Rate *pRate = NULL;
    uint32_t           i;

    for (i = 0U; i < (sizeof(gSwAsrcRates) / sizeof(gSwAsrcRates[0])); i++)
    {
        if (gSwAsrcRates[i].hz == hz)
        {
            pRate = &gSwAsrcRates[i];
            break;
        }
    }
    return pRate;
}

/* ========================================================================== */
/*                         FIFO access                                        */
/* ========================================================================== */

/* Producer side. Writes all or nothing, returns false if there is no room. */
static bool swasrc_fifoWrite(SwAsrc_Fifo *pFifo, const uint8_t *pSrc, uint32_t len)
{
    uint32_t wr = pFifo->wrBytes;
    uint32_t idx, first;

    if (len > (pFifo->sizeBytes - (wr - pFifo->rdBytes)))
    {
        return false;
    }

    idx   = wr & (pFifo->sizeBytes - 1U);
    first = pFifo->sizeBytes - idx;
    if (first > len)
    {
        first = len;
    }
    memcpy(&pFifo->pBuf[idx], pSrc, first);
    if (len > first)
    {
        memcpy(pFifo->pBuf, pSrc + first, len - first);
    }

    swasrc_publish(&pFifo->wrBytes, wr + len);
    return true;
}

/* Consumer side. Reads all or nothing, returns false if not enough data. */
static bool swasrc_fifoRead(SwAsrc_Fifo *pFifo, uint8_t *pDst, uint32_t len)
{
    uint32_t rd = pFifo->rdBytes;
    uint32_t idx, first;

    if (len > (pFifo->wrBytes - rd))
    {
        return false;
    }

    idx   = rd & (pFifo->sizeBytes - 1U);
    first = pFifo->sizeBytes - idx;
    if (first > len)
    {
        first = len;
    }
    memcpy(pDst, &pFifo->pBuf[idx], first);
    if (len > first)
    {
        memcpy(pDst + first, pFifo->pBuf, len - first);
    }

    swasrc_publish(&pFifo->rdBytes, rd + len);
    return true;
}

/*
 * In-place access for a side that always moves in the same power-of-two block:
 * its position is then always a multiple of the block, so a block never
 * straddles the FIFO end. The caller checks fill / free first and publishes
 * after the kernel has run.
 */
static inline uint8_t *swasrc_fifoRdPtr(const SwAsrc_Fifo *pFifo)
{
    return &pFifo->pBuf[pFifo->rdBytes & (pFifo->sizeBytes - 1U)];
}

static inline uint8_t *swasrc_fifoWrPtr(const SwAsrc_Fifo *pFifo)
{
    return &pFifo->pBuf[pFifo->wrBytes & (pFifo->sizeBytes - 1U)];
}

static inline void swasrc_fifoConsume(SwAsrc_Fifo *pFifo, uint32_t len)
{
    swasrc_publish(&pFifo->rdBytes, pFifo->rdBytes + len);
}

static inline void swasrc_fifoCommit(SwAsrc_Fifo *pFifo, uint32_t len)
{
    swasrc_publish(&pFifo->wrBytes, pFifo->wrBytes + len);
}

static void swasrc_fifoInit(SwAsrc_Fifo *pFifo, uint8_t *pBuf, uint32_t sizeBytes)
{
    pFifo->pBuf      = pBuf;
    pFifo->sizeBytes = sizeBytes;
    pFifo->wrBytes   = 0U;
    pFifo->rdBytes   = 0U;
}

/* ========================================================================== */
/*                         Planning                                           */
/* ========================================================================== */

/* Validates the configuration, fills in the defaults (*pEff) and derives the plan */
static SwAsrc_Status swasrc_plan(const SwAsrc_Config *pCfg, SwAsrc_Config *pEff, SwAsrc_Plan *pPlan)
{
    SwAsrc_Plan *p = pPlan;
    uint32_t     minPrime;
    double       hwIn, hwOut;

    if (pCfg == NULL)
    {
        return SWASRC_E_PARAM;
    }
    *pEff = *pCfg;
    memset(p, 0, sizeof(*p));

    if ((swasrc_rate(pEff->inRate) == NULL) || (swasrc_rate(pEff->outRate) == NULL))
    {
        return SWASRC_E_RATE;
    }
    if (pEff->blockSize == 0U)
    {
        pEff->blockSize = 256U;
    }
    if (pEff->maxTrimPpm == 0.0f)
    {
        pEff->maxTrimPpm = SWASRC_DEFAULT_TRIM_PPM;
    }
    if (pEff->hwInRate == 0.0f)
    {
        pEff->hwInRate = (float)pEff->inRate;
    }
    if (pEff->hwOutRate == 0.0f)
    {
        pEff->hwOutRate = (float)pEff->outRate;
    }
    hwIn  = (double)pEff->hwInRate  / (double)pEff->inRate;
    hwOut = (double)pEff->hwOutRate / (double)pEff->outRate;
    if ((pEff->numChannels == 0U) || (pEff->numChannels > SWASRC_MAX_CHANNELS) ||
        (pEff->inChunkFrames == 0U) || (pEff->outChunkFrames == 0U) ||
        !(pEff->ctrlPeriodSec > 0.0f) || (pEff->maxTrimPpm < 0.0f) ||
        ((pEff->blockSize != 128U) && (pEff->blockSize != 256U)) ||
        ((pEff->kernelImpl != SWASRC_KERNEL_OPTIMIZED) && (pEff->kernelImpl != SWASRC_KERNEL_NATC)) ||
        (hwIn  < (1.0 - SWASRC_RATIO_TOLERANCE)) || (hwIn  > (1.0 + SWASRC_RATIO_TOLERANCE)) ||
        (hwOut < (1.0 - SWASRC_RATIO_TOLERANCE)) || (hwOut > (1.0 + SWASRC_RATIO_TOLERANCE)))
    {
        return SWASRC_E_PARAM;
    }

    p->inRate     = pEff->inRate;
    p->outRate    = pEff->outRate;
    p->numCh      = pEff->numChannels;
    p->frameBytes = p->numCh * SWASRC_SAMPLE_BYTES;
    p->blockSize  = pEff->blockSize;
    p->funcStyle  = (pEff->kernelImpl == SWASRC_KERNEL_NATC) ? (int8_t)AUDIOLIB_FUNCTION_NATC :
                                                              (int8_t)AUDIOLIB_FUNCTION_OPTIMIZED;
    p->zeroCopy   = swasrc_isPow2(p->numCh);

    /* Stage plan: fin -> anchor_in (SSRC_in), anchor_in -> anchor_out (ASRC), anchor_out -> fout (SSRC_out) */
    p->anchorIn  = swasrc_rate(p->inRate)->anchorHz;
    p->anchorOut = swasrc_rate(p->outRate)->anchorHz;
    p->inUp      = (p->inRate < p->anchorIn);
    p->inFactor  = p->inUp ? (p->anchorIn / p->inRate) : (p->inRate / p->anchorIn);
    p->inStage   = (p->inFactor > 1U);
    p->outUp     = (p->outRate > p->anchorOut);
    p->outFactor = p->outUp ? (p->outRate / p->anchorOut) : (p->anchorOut / p->outRate);
    p->outStage  = (p->outFactor > 1U);
    if (((p->inFactor != 1U) && (p->inFactor != 2U) && (p->inFactor != 4U)) ||
        ((p->outFactor != 1U) && (p->outFactor != 2U) && (p->outFactor != 4U)))
    {
        return SWASRC_E_RATE;
    }

    /* Block geometry */
    p->ssrcInFrames     = p->inUp ? (p->blockSize / p->inFactor) : p->blockSize;
    p->ssrcInOutFrames  = p->inUp ? p->blockSize : (p->blockSize / p->inFactor);
    p->ssrcOutInFrames  = p->outUp ? SWASRC_SSRC_OUT_UP_FRAMES : SWASRC_SSRC_OUT_DOWN_FRAMES;
    p->ssrcOutOutFrames = p->outUp ? (p->ssrcOutInFrames * p->outFactor) : (p->ssrcOutInFrames / p->outFactor);
    p->nominalOutFrames = swasrc_ceilDiv(p->blockSize * p->anchorOut, p->anchorIn);
    p->maxOutFrames     = p->nominalOutFrames + SWASRC_ASRC_MAX_MODULO;
    p->txPeriodFrames   = swasrc_ceilDiv(p->blockSize * p->outRate, p->anchorIn);
    /* One stage B call writes the whole output of one ASRC block to the TX FIFO:
     * with SSRC_out every complete chunk of leftover plus worst case ASRC output */
    p->txBlockFrames    = p->outStage ?
                          ((((p->ssrcOutInFrames - 1U) + p->maxOutFrames) / p->ssrcOutInFrames) * p->ssrcOutOutFrames) :
                          (((p->maxOutFrames * p->outRate) / p->anchorOut) + 1U);

    /* Output prime level: default two block periods plus one SSRC_out chunk */
    minPrime = swasrc_max(p->txPeriodFrames, pEff->outChunkFrames);
    if (pEff->txPrimeFrames == 0U)
    {
        pEff->txPrimeFrames = (2U * p->txPeriodFrames) + (p->outStage ? p->ssrcOutOutFrames : 0U);
    }
    if (pEff->txPrimeFrames < minPrime)
    {
        return SWASRC_E_PARAM;
    }
    p->txPrimeFrames = pEff->txPrimeFrames;

    /* FIFO sizes, powers of two. RX: several stage A blocks or 12.5 ms. TX: the
     * prime level, one block of level jitter and the block being written. */
    p->rxFifoBytes  = swasrc_clp2(swasrc_max(swasrc_max(4U * p->ssrcInFrames, p->inRate / 80U),
                                             2U * pEff->inChunkFrames) * p->frameBytes);
    p->txFifoBytes  = swasrc_clp2((p->txPrimeFrames + (2U * p->txBlockFrames)) * p->frameBytes);

    /* Ratio: side frames -> anchor frames, hardware rates in the anchor domain */
    p->rxToAnchor   = (double)p->anchorIn  / (double)p->inRate;
    p->txToAnchor   = (double)p->anchorOut / (double)p->outRate;
    p->hwAnchorIn   = (double)pEff->hwInRate  * p->rxToAnchor;
    p->hwAnchorOut  = (double)pEff->hwOutRate * p->txToAnchor;
    p->nominalRatio = p->hwAnchorOut / p->hwAnchorIn;

    /* ASRC prototype filter */
    if (p->anchorIn == 32000U)
    {
        p->filterIdx = SWASRC_F32TO48;
    }
    else if ((p->anchorIn == 44100U) && (p->anchorOut == 32000U))
    {
        p->filterIdx = SWASRC_F44TO32;
    }
    else if (p->anchorIn == 44100U)
    {
        p->filterIdx = SWASRC_F44TO48;
    }
    else if (p->anchorOut == 32000U)
    {
        p->filterIdx = SWASRC_F48TO32;
    }
    else if (p->anchorOut == 44100U)
    {
        p->filterIdx = SWASRC_F48TO44;
    }
    else
    {
        p->filterIdx = SWASRC_F48TO48;
    }

    /* Control loop timing and level correction clamp */
    p->tickSec       = (double)pEff->ctrlPeriodSec;
    p->warmupTicks   = swasrc_secToTicks(SWASRC_WARMUP_SEC, p->tickSec);
    p->settleTicks   = swasrc_secToTicks(SWASRC_SETTLE_SEC, p->tickSec);
    p->setpointTicks = swasrc_secToTicks(SWASRC_SETPOINT_SEC, p->tickSec);
    p->maxTrimPpm    = (double)pEff->maxTrimPpm;

    return SWASRC_OK;
}

/* ========================================================================== */
/*                         Memory layout                                      */
/* ========================================================================== */

/* Bump allocator over the caller's block. With base 0 it only measures. */
typedef struct
{
    uintptr_t base;
    uint32_t  offset;
    uint32_t  maxAlign;
} SwAsrc_Alloc;

static void *swasrc_alloc(SwAsrc_Alloc *pA, uint32_t bytes, uint32_t align)
{
    uint32_t off = (pA->offset + align - 1U) & ~(align - 1U);

    pA->offset = off + bytes;
    if (align > pA->maxAlign)
    {
        pA->maxAlign = align;
    }
    return (void *)(pA->base + off);
}

/* SSRC geometry and buffers, from the AUDIOLIB getters */
typedef struct
{
    AUDIOLIB_ssrc_InitArgs       args;
    AUDIOLIB_ssrc_bufferParams_t ring;
    uint32_t                     outFrames;
    uint32_t                     coeffBytes;
    uint32_t                     handleBytes;
} SwAsrc_SsrcGeom;

/* Everything that lives in the instance memory block */
typedef struct
{
    SwAsrc_Obj      *pObj;
    SwAsrc_SsrcGeom  ssrcIn, ssrcOut;
    float           *pSsrcInRing, *pSsrcOutRing, *pSsrcInCoeffs, *pSsrcOutCoeffs, *pSsrcOutBlock;
    float           *pAsrcNonInterleaved, *pAsrcOut, *pAsrcIn, *pAsrcFilterRem, *pAsrcCoeffs;
    float           *pRingWork;
    int32_t         *pRxWorkQ31, *pTxWorkQ31;
    uint8_t         *pRxFifo, *pTxFifo;
    void            *pAsrcHandle, *pMatTransHandle, *pSsrcInHandle, *pSsrcOutHandle, *pQ2fHandle, *pF2qHandle;
    AUDIOLIB_asrc_InitArgs asrcArgs;
    uint32_t         asrcOutFrames;
    AUDIOLIB_typeConversion_InitArgs convArgs;
} SwAsrc_Layout;

static SwAsrc_Status swasrc_ssrcGeom(const SwAsrc_Plan *p, uint32_t inHz, uint32_t outHz, uint32_t inFrames,
                                     SwAsrc_SsrcGeom *pGeom)
{
    ssrc_sample_rate_t inRate  = swasrc_rate(inHz)->ssrcRate;
    ssrc_sample_rate_t outRate = swasrc_rate(outHz)->ssrcRate;
    int32_t            val;

    memset(pGeom, 0, sizeof(*pGeom));
    if (AUDIOLIB_ssrc_checkValidRatio(inRate, outRate) != AUDIOLIB_SUCCESS)
    {
        return SWASRC_E_RATE;
    }

    pGeom->args.funcStyle        = p->funcStyle;
    pGeom->args.inputSampleCount = inFrames;
    pGeom->args.sampleDataType   = AUDIOLIB_FLOAT32;
    pGeom->args.inputSampleRate  = inRate;
    pGeom->args.outputSampleRate = outRate;
    pGeom->args.numChannels      = (uint8_t)p->numCh;
    pGeom->args.dataFormat       = AUDIOLIB_DATA_FORMAT_INTERLEAVED;
    pGeom->args.bufferFormat     = AUDIOLIB_SSRC_BUFFER_FORMAT_PING_PONG_CIRCULAR;
    pGeom->args.enableMMA        = 0U;
    pGeom->args.mmaSize          = DSPLIB_MMA_SIZE_32_BIT;

    /* Circular input buffer: aligned to its own size (one ring), x4 adds a second half as intermediate */
    if ((AUDIOLIB_ssrc_getCircularBufferParams(inRate, outRate, inFrames, (uint8_t)p->numCh, AUDIOLIB_FLOAT32,
                                               &pGeom->ring) != AUDIOLIB_SUCCESS) ||
        !swasrc_isPow2(pGeom->ring.alignment) ||
        ((pGeom->ring.alignment / sizeof(float)) < (inFrames * p->numCh)))
    {
        return SWASRC_E_KERNEL;
    }

    val = AUDIOLIB_ssrc_getOutBufferLength(inRate, outRate, inFrames);
    if (val <= 0)
    {
        return SWASRC_E_KERNEL;
    }
    pGeom->outFrames = (uint32_t)val;

    val = AUDIOLIB_ssrc_getFilterCoeffSize(inRate, outRate, AUDIOLIB_SSRC_BUFFER_FORMAT_PING_PONG_CIRCULAR,
                                           0U, DSPLIB_MMA_SIZE_32_BIT, AUDIOLIB_FLOAT32);
    if (val <= 0)
    {
        return SWASRC_E_KERNEL;
    }
    pGeom->coeffBytes = (uint32_t)val;

    val = AUDIOLIB_ssrc_getHandleSize(&pGeom->args);
    if (val <= 0)
    {
        return SWASRC_E_KERNEL;
    }
    pGeom->handleBytes = (uint32_t)val;

    return SWASRC_OK;
}

/*
 * Lays out every buffer of the instance in the block at pA->base, largest
 * alignment first so a block aligned to the largest alignment has no gaps.
 * Run once with base 0 to measure, then again on the real block.
 */
static SwAsrc_Status swasrc_layout(const SwAsrc_Plan *p, SwAsrc_Alloc *pA, SwAsrc_Layout *pL)
{
    const uint32_t frameBytes = p->frameBytes;
    SwAsrc_Status  st;
    int32_t        val;
    uint32_t       bytes, txWorkFrames;
    bool           outRingFirst;

    memset(pL, 0, sizeof(*pL));

    /* ---- Kernel geometry from the library getters ---------------------- */
    if (p->inStage)
    {
        st = swasrc_ssrcGeom(p, p->inRate, p->anchorIn, p->ssrcInFrames, &pL->ssrcIn);
        if ((st != SWASRC_OK) || (pL->ssrcIn.outFrames != p->ssrcInOutFrames))
        {
            return (st != SWASRC_OK) ? st : SWASRC_E_KERNEL;
        }
    }
    if (p->outStage)
    {
        st = swasrc_ssrcGeom(p, p->anchorOut, p->outRate, p->ssrcOutInFrames, &pL->ssrcOut);
        if ((st != SWASRC_OK) || (pL->ssrcOut.outFrames != p->ssrcOutOutFrames))
        {
            return (st != SWASRC_OK) ? st : SWASRC_E_KERNEL;
        }
    }

    val = AUDIOLIB_asrc_getOutBufferLength(swasrc_rate(p->anchorIn)->asrcRate, swasrc_rate(p->anchorOut)->asrcRate,
                                           p->blockSize);
    if ((val <= 0) || ((uint32_t)val > p->maxOutFrames))
    {
        return SWASRC_E_KERNEL;
    }
    pL->asrcOutFrames = (uint32_t)val;

    pL->asrcArgs.funcStyle              = p->funcStyle;
    pL->asrcArgs.maxSampleCountPerBlock = p->blockSize;
    pL->asrcArgs.sampleDataType         = AUDIOLIB_FLOAT32;
    pL->asrcArgs.inputSampleRate        = swasrc_rate(p->anchorIn)->asrcRate;
    pL->asrcArgs.outputSampleRate       = swasrc_rate(p->anchorOut)->asrcRate;
    pL->asrcArgs.numChannels            = (uint8_t)p->numCh;
    pL->asrcArgs.dataFormat             = AUDIOLIB_DATA_FORMAT_INTERLEAVED;
    pL->asrcArgs.frameModuloFactor      = SWASRC_FRAME_MODULO;

    pL->convArgs.funcStyle = p->funcStyle;
    pL->convArgs.testQ31   = 1U;    /* Q31 (2^31 scale), 0 would be Q23 */

    /* ---- SSRC rings: aligned to their own size, largest first ------------ */
    outRingFirst = p->inStage && p->outStage && (pL->ssrcOut.ring.alignment > pL->ssrcIn.ring.alignment);
    if (outRingFirst)
    {
        pL->pSsrcOutRing = swasrc_alloc(pA, pL->ssrcOut.ring.bufferSize, pL->ssrcOut.ring.alignment);
    }
    if (p->inStage)
    {
        pL->pSsrcInRing = swasrc_alloc(pA, pL->ssrcIn.ring.bufferSize, pL->ssrcIn.ring.alignment);
    }
    if (p->outStage && !outRingFirst)
    {
        pL->pSsrcOutRing = swasrc_alloc(pA, pL->ssrcOut.ring.bufferSize, pL->ssrcOut.ring.alignment);
    }

    /* ---- ASRC buffers. Sizes are those of the TI reference example (larger
     *      than the library minimum), checked against the getters. ---------- */
    bytes = p->numCh * p->blockSize * SWASRC_ASRC_DOUBLE_BUF * SWASRC_SAMPLE_BYTES * (uint32_t)sizeof(float);
    val   = AUDIOLIB_asrc_getNonInterleavedDataBufSize((uint8_t)p->numCh, p->blockSize, AUDIOLIB_FLOAT32,
                                                       AUDIOLIB_DATA_FORMAT_INTERLEAVED);
    if (val <= 0)
    {
        return SWASRC_E_KERNEL;
    }
    pL->pAsrcNonInterleaved = swasrc_alloc(pA, swasrc_max(bytes, (uint32_t)val), 4096U);

    pL->pAsrcOut = swasrc_alloc(pA, (p->maxOutFrames + (2U * p->blockSize)) * frameBytes, 512U);

    pL->pObj = swasrc_alloc(pA, (uint32_t)sizeof(SwAsrc_Obj), 128U);

    /* ---- FIFOs ----------------------------------------------------------- */
    pL->pRxFifo = swasrc_alloc(pA, p->rxFifoBytes, 128U);
    pL->pTxFifo = swasrc_alloc(pA, p->txFifoBytes, 128U);

    /* ---- ASRC input, filter state and coefficients ----------------------- */
    pL->pAsrcIn = swasrc_alloc(pA, p->blockSize * frameBytes, 128U);

    bytes = p->numCh * (SWASRC_FRAME_MODULO - 1U) * SWASRC_SAMPLE_BYTES * (uint32_t)sizeof(float);
    val   = AUDIOLIB_asrc_getFilterRembufSize((uint8_t)p->numCh, AUDIOLIB_FLOAT32, SWASRC_FRAME_MODULO);
    if (val < 0)
    {
        return SWASRC_E_KERNEL;
    }
    pL->pAsrcFilterRem = swasrc_alloc(pA, swasrc_max(bytes, (uint32_t)val), 128U);

    val = AUDIOLIB_asrc_getFilterCoeffSize(AUDIOLIB_FLOAT32);
    if ((val <= 0) || ((uint32_t)val > gSwAsrcFilters[p->filterIdx].bytes))
    {
        return SWASRC_E_KERNEL;
    }
    pL->pAsrcCoeffs = swasrc_alloc(pA, gSwAsrcFilters[p->filterIdx].bytes, AUDIOLIB_L2DATA_ALIGNMENT);

    /* ---- SSRC coefficients and output ------------------------------------ */
    if (p->inStage)
    {
        pL->pSsrcInCoeffs = swasrc_alloc(pA, pL->ssrcIn.coeffBytes, AUDIOLIB_L2DATA_ALIGNMENT);
    }
    if (p->outStage)
    {
        pL->pSsrcOutCoeffs = swasrc_alloc(pA, pL->ssrcOut.coeffBytes, AUDIOLIB_L2DATA_ALIGNMENT);
        pL->pSsrcOutBlock  = swasrc_alloc(pA, p->ssrcOutOutFrames * frameBytes, 128U);
    }

    /* ---- Work buffers ---------------------------------------------------- */
    if (!p->zeroCopy)
    {
        /* Blocks may straddle the RX FIFO / SSRC_in ring end: go through linear buffers */
        pL->pRxWorkQ31 = swasrc_alloc(pA, p->ssrcInFrames * frameBytes, 128U);
        if (p->inStage)
        {
            pL->pRingWork = swasrc_alloc(pA, p->ssrcInFrames * frameBytes, 128U);
        }
    }
    /* float -> Q31 before the TX FIFO when not converted in place: without
     * SSRC_out (variable ASRC output) or when blocks may straddle the FIFO end */
    txWorkFrames = (!p->outStage) ? p->txBlockFrames : ((!p->zeroCopy) ? p->ssrcOutOutFrames : 0U);
    if (txWorkFrames != 0U)
    {
        pL->pTxWorkQ31 = swasrc_alloc(pA, txWorkFrames * frameBytes, 128U);
    }

    /* ---- Kernel handles -------------------------------------------------- */
    val = AUDIOLIB_asrc_getHandleSize(&pL->asrcArgs);
    if (val <= 0)
    {
        return SWASRC_E_KERNEL;
    }
    pL->pAsrcHandle = swasrc_alloc(pA, (uint32_t)val, 128U);

    val = DSPLIB_matTrans_getHandleSize(NULL);
    if (val <= 0)
    {
        return SWASRC_E_KERNEL;
    }
    pL->pMatTransHandle = swasrc_alloc(pA, (uint32_t)val, 128U);

    if (p->inStage)
    {
        pL->pSsrcInHandle = swasrc_alloc(pA, pL->ssrcIn.handleBytes, 128U);
    }
    if (p->outStage)
    {
        pL->pSsrcOutHandle = swasrc_alloc(pA, pL->ssrcOut.handleBytes, 128U);
    }

    val = AUDIOLIB_typeConversion_getHandleSize(&pL->convArgs);
    if (val <= 0)
    {
        return SWASRC_E_KERNEL;
    }
    pL->pQ2fHandle = swasrc_alloc(pA, (uint32_t)val, 128U);
    pL->pF2qHandle = swasrc_alloc(pA, (uint32_t)val, 128U);

    return SWASRC_OK;
}

/* ========================================================================== */
/*                         Kernel initialization                              */
/* ========================================================================== */

static SwAsrc_Status swasrc_asrcInit(SwAsrc_Obj *pObj, SwAsrc_Layout *pL)
{
    const SwAsrc_Plan     *p = &pObj->plan;
    AUDIOLIB_bufParams2D_t bufIn  = {AUDIOLIB_FLOAT32, p->numCh, p->blockSize, (int32_t)p->frameBytes};
    AUDIOLIB_bufParams2D_t bufOut = {AUDIOLIB_FLOAT32, p->numCh, pL->asrcOutFrames, (int32_t)p->frameBytes};

    pObj->asrcHandle          = pL->pAsrcHandle;
    pObj->matTransHandle      = pL->pMatTransHandle;
    pObj->pAsrcIn             = pL->pAsrcIn;
    pObj->pAsrcOut            = pL->pAsrcOut;
    pObj->pAsrcNonInterleaved = pL->pAsrcNonInterleaved;
    pObj->pAsrcFilterRem      = pL->pAsrcFilterRem;
    pObj->pAsrcCoeffs         = pL->pAsrcCoeffs;
    memcpy(pObj->pAsrcCoeffs, gSwAsrcFilters[p->filterIdx].pTable, gSwAsrcFilters[p->filterIdx].bytes);

    pL->asrcArgs.matTransHandle         = pObj->matTransHandle;
    pObj->asrcInArgs.inputSampleCount   = p->blockSize;
    pObj->asrcOutArgs.outputSampleCount = 0U;

    if ((AUDIOLIB_asrc_init_checkParams(pObj->asrcHandle, &bufIn, &bufOut, &pL->asrcArgs) != AUDIOLIB_SUCCESS) ||
        (AUDIOLIB_asrc_init(pObj->asrcHandle, &bufIn, &bufOut, &pL->asrcArgs) != AUDIOLIB_SUCCESS) ||
        (AUDIOLIB_asrc_set(pObj->asrcHandle, AUDIOLIB_ASRC_MODE_RESET, (double)p->anchorOut / (double)p->anchorIn,
                           pObj->pAsrcNonInterleaved, pObj->pAsrcIn) != AUDIOLIB_SUCCESS) ||
        (AUDIOLIB_asrc_set(pObj->asrcHandle, AUDIOLIB_ASRC_MODE_SET, pObj->ratio,
                           pObj->pAsrcNonInterleaved, pObj->pAsrcIn) != AUDIOLIB_SUCCESS) ||
        (AUDIOLIB_asrc_exec_checkParams(pObj->asrcHandle, pObj->pAsrcIn, pObj->pAsrcNonInterleaved,
                                        pObj->pAsrcCoeffs, pObj->pAsrcFilterRem, pObj->pAsrcOut,
                                        &pObj->asrcInArgs, &pObj->asrcOutArgs) != AUDIOLIB_SUCCESS))
    {
        return SWASRC_E_KERNEL;
    }
    return SWASRC_OK;
}

static SwAsrc_Status swasrc_ssrcInit(const SwAsrc_Plan *p, SwAsrc_Ssrc *pSsrc, SwAsrc_SsrcGeom *pGeom,
                                     void *pHandle, float *pRing, float *pCoeffs, float *pOut)
{
    AUDIOLIB_bufParams2D_t bufIn  = {AUDIOLIB_FLOAT32, p->numCh, pGeom->args.inputSampleCount, (int32_t)p->frameBytes};
    AUDIOLIB_bufParams2D_t bufOut = {AUDIOLIB_FLOAT32, p->numCh, pGeom->outFrames, (int32_t)p->frameBytes};

    pSsrc->handle     = pHandle;
    pSsrc->pRing      = pRing;
    pSsrc->ringElems  = pGeom->ring.alignment / (uint32_t)sizeof(float);
    pSsrc->wrIdx      = 0U;
    pSsrc->chunkElems = pGeom->args.inputSampleCount * p->numCh;
    pSsrc->fillElems  = 0U;
    pSsrc->pCoeffs    = pCoeffs;
    pSsrc->pOut       = pOut;

    if ((AUDIOLIB_ssrc_copyFilterCoeffs(pGeom->args.inputSampleRate, pGeom->args.outputSampleRate,
                                        AUDIOLIB_SSRC_BUFFER_FORMAT_PING_PONG_CIRCULAR, 0U, DSPLIB_MMA_SIZE_32_BIT,
                                        AUDIOLIB_FLOAT32, gSwAsrcSsrcDn1, gSwAsrcSsrcDn2, gSwAsrcSsrcUp1,
                                        gSwAsrcSsrcUp2, (int32_t)pGeom->coeffBytes, pCoeffs) != AUDIOLIB_SUCCESS) ||
        (AUDIOLIB_ssrc_init_checkParams(pHandle, &bufIn, &bufOut, &pGeom->args) != AUDIOLIB_SUCCESS) ||
        (AUDIOLIB_ssrc_init(pHandle, &bufIn, &bufOut, &pGeom->args) != AUDIOLIB_SUCCESS) ||
        /* Mandatory after every init: clears the filter history in the ring */
        (AUDIOLIB_ssrc_set(pHandle, AUDIOLIB_SSRC_MODE_RESET, pRing, NULL) != AUDIOLIB_SUCCESS) ||
        (AUDIOLIB_ssrc_exec_checkParams(pHandle, pRing, NULL, pCoeffs, pOut) != AUDIOLIB_SUCCESS))
    {
        return SWASRC_E_KERNEL;
    }
    return SWASRC_OK;
}

/* One AUDIOLIB_typeConversion instance for a fixed block of interleaved frames */
static SwAsrc_Status swasrc_convInit(const SwAsrc_Plan *p, SwAsrc_Layout *pL, void *pHandle,
                                     uint32_t inType, uint32_t outType, uint32_t frames, void *pIn, void *pOut)
{
    AUDIOLIB_bufParams2D_t bufIn  = {inType,  p->numCh, frames, (int32_t)p->frameBytes};
    AUDIOLIB_bufParams2D_t bufOut = {outType, p->numCh, frames, (int32_t)p->frameBytes};

    if ((AUDIOLIB_typeConversion_init_checkParams(pHandle, &bufIn, &bufOut, &pL->convArgs) != AUDIOLIB_SUCCESS) ||
        (AUDIOLIB_typeConversion_init(pHandle, &bufIn, &bufOut, &pL->convArgs) != AUDIOLIB_SUCCESS) ||
        (AUDIOLIB_typeConversion_exec_checkParams(pHandle, pIn, pOut) != AUDIOLIB_SUCCESS))
    {
        return SWASRC_E_KERNEL;
    }
    return SWASRC_OK;
}

/* ========================================================================== */
/*                         Kernel execution helpers                           */
/* ========================================================================== */

/* Q31 <-> float on one fixed size block. A failure only counts. */
static inline void swasrc_convert(SwAsrc_Obj *pObj, AUDIOLIB_kernelHandle handle, void *pIn, void *pOut)
{
    if (AUDIOLIB_typeConversion_exec(handle, pIn, pOut) != AUDIOLIB_SUCCESS)
    {
        swasrc_statInc(&pObj->stats.asrcErrors);
    }
}

/* Appends 'elems' floats to the next chunk in the SSRC ring, wrapping at the ring end */
static void swasrc_ringWrite(SwAsrc_Ssrc *pSsrc, const float *pSrc, uint32_t elems)
{
    uint32_t pos   = (pSsrc->wrIdx + pSsrc->fillElems) & (pSsrc->ringElems - 1U);
    uint32_t room  = pSsrc->ringElems - pos;
    uint32_t first = (elems < room) ? elems : room;

    memcpy(&pSsrc->pRing[pos], pSrc, first * sizeof(float));
    if (elems > first)
    {
        memcpy(pSsrc->pRing, &pSrc[first], (elems - first) * sizeof(float));
    }
    pSsrc->fillElems += elems;
}

/* The next chunk is complete in the ring: run the kernel into pOut, move on to the next chunk */
static bool swasrc_ssrcRun(SwAsrc_Ssrc *pSsrc, float *pOut)
{
    AUDIOLIB_STATUS st = AUDIOLIB_ssrc_exec(pSsrc->handle, pSsrc->pRing, NULL, pSsrc->pCoeffs, pOut);

    pSsrc->wrIdx     = (pSsrc->wrIdx + pSsrc->chunkElems) & (pSsrc->ringElems - 1U);
    pSsrc->fillElems = 0U;
    return (st == AUDIOLIB_SUCCESS);
}

/* ========================================================================== */
/*                         Processing stages                                  */
/* ========================================================================== */

/*
 * Stage A: RX FIFO -> Q31 to float -> [SSRC_in] -> ASRC input block.
 * Each call appends ssrcInOutFrames to pAsrcIn; blockSize is a whole number of
 * them (1 call with SSRC_in up or off, 2 or 4 with SSRC_in down).
 * True if a block was processed.
 */
static bool swasrc_stageIn(SwAsrc_Obj *pObj)
{
    const SwAsrc_Plan *p       = &pObj->plan;
    const uint32_t     inBytes = p->ssrcInFrames * p->frameBytes;
    float             *pDst;
    void              *pQ31;

    if ((swasrc_fifoFill(&pObj->rxFifo) < inBytes) || ((pObj->asrcInFill + p->ssrcInOutFrames) > p->blockSize))
    {
        return false;
    }
    pDst = &pObj->pAsrcIn[pObj->asrcInFill * p->numCh];

    /* Q31 source: in place in the RX FIFO, or copied out when the block may straddle its end */
    if (p->zeroCopy)
    {
        pQ31 = swasrc_fifoRdPtr(&pObj->rxFifo);
    }
    else
    {
        (void)swasrc_fifoRead(&pObj->rxFifo, (uint8_t *)pObj->pRxWorkQ31, inBytes);
        pQ31 = pObj->pRxWorkQ31;
    }

    if (p->inStage)
    {
        SwAsrc_Ssrc *pSsrc = &pObj->ssrcIn;

        /* The new block goes where the SSRC kernel reads it next */
        if (p->zeroCopy)
        {
            swasrc_convert(pObj, pObj->q2fHandle, pQ31, &pSsrc->pRing[pSsrc->wrIdx]);
            swasrc_fifoConsume(&pObj->rxFifo, inBytes);
        }
        else
        {
            swasrc_convert(pObj, pObj->q2fHandle, pQ31, pObj->pRingWork);
            swasrc_ringWrite(pSsrc, pObj->pRingWork, pSsrc->chunkElems);
        }

        if (!swasrc_ssrcRun(pSsrc, pDst))
        {
            /* Keep the timeline intact with a block of silence */
            swasrc_statInc(&pObj->stats.asrcErrors);
            memset(pDst, 0, p->ssrcInOutFrames * p->frameBytes);
        }
    }
    else
    {
        /* No SSRC_in: one call converts a whole ASRC block straight into pAsrcIn */
        swasrc_convert(pObj, pObj->q2fHandle, pQ31, pDst);
        if (p->zeroCopy)
        {
            swasrc_fifoConsume(&pObj->rxFifo, inBytes);
        }
    }

    pObj->asrcInFill += p->ssrcInOutFrames;
    return true;
}

/*
 * SSRC_out on the ASRC output: appends 'frames' to the SSRC_out ring and, for
 * every complete chunk, runs SSRC_out and float to Q31 into the TX FIFO. The
 * rest (less than one chunk) stays in the ring for the next ASRC block.
 * The caller has checked that the TX FIFO has room for all complete chunks.
 */
static void swasrc_ssrcOutPush(SwAsrc_Obj *pObj, const float *pSrc, uint32_t frames)
{
    const SwAsrc_Plan *p        = &pObj->plan;
    const uint32_t     outBytes = p->ssrcOutOutFrames * p->frameBytes;
    SwAsrc_Ssrc       *pSsrc    = &pObj->ssrcOut;
    uint32_t           elems    = frames * p->numCh;
    uint32_t           take;

    while (elems != 0U)
    {
        take = pSsrc->chunkElems - pSsrc->fillElems;
        if (take > elems)
        {
            take = elems;
        }
        swasrc_ringWrite(pSsrc, pSrc, take);
        pSrc  += take;
        elems -= take;

        if (pSsrc->fillElems == pSsrc->chunkElems)
        {
            if (!swasrc_ssrcRun(pSsrc, pSsrc->pOut))
            {
                swasrc_statInc(&pObj->stats.asrcErrors);
                memset(pSsrc->pOut, 0, outBytes);
            }

            /* float -> Q31 straight into the TX FIFO when the block cannot straddle its end */
            if (p->zeroCopy)
            {
                swasrc_convert(pObj, pObj->f2qHandle, pSsrc->pOut, swasrc_fifoWrPtr(&pObj->txFifo));
                swasrc_fifoCommit(&pObj->txFifo, outBytes);
            }
            else
            {
                swasrc_convert(pObj, pObj->f2qHandle, pSsrc->pOut, pObj->pTxWorkQ31);
                (void)swasrc_fifoWrite(&pObj->txFifo, (const uint8_t *)pObj->pTxWorkQ31, outBytes);
            }
        }
    }
}

/*
 * Stage B: full ASRC input block -> ASRC -> [SSRC_out] -> float to Q31 -> TX FIFO.
 * Runs only when the TX FIFO can take the whole output of the block.
 * True if a block was processed.
 */
static bool swasrc_stageAsrc(SwAsrc_Obj *pObj)
{
    const SwAsrc_Plan *p = &pObj->plan;
    AUDIOLIB_STATUS    st;
    uint32_t           outFrames, needBytes, txFill, rxFill;
    double             level;
    uintptr_t          key;

    if (pObj->asrcInFill < p->blockSize)
    {
        return false;
    }
    if (p->outStage)
    {
        /* Complete SSRC_out chunks from the leftover in the ring plus worst case ASRC output */
        needBytes = (((pObj->ssrcOut.fillElems / p->numCh) + p->maxOutFrames) / p->ssrcOutInFrames) *
                    p->ssrcOutOutFrames * p->frameBytes;
    }
    else
    {
        needBytes = p->txBlockFrames * p->frameBytes;
    }
    if (swasrc_fifoFree(&pObj->txFifo) < needBytes)
    {
        return false;
    }

    /* ASRC at the latest ratio from SwAsrc_control(), output length varies with the ratio */
    st = AUDIOLIB_asrc_set(pObj->asrcHandle, AUDIOLIB_ASRC_MODE_SET, pObj->ratio,
                           pObj->pAsrcNonInterleaved, pObj->pAsrcIn);
    if (st == AUDIOLIB_SUCCESS)
    {
        st = AUDIOLIB_asrc_exec(pObj->asrcHandle, pObj->pAsrcIn, pObj->pAsrcNonInterleaved, pObj->pAsrcCoeffs,
                                pObj->pAsrcFilterRem, pObj->pAsrcOut, &pObj->asrcInArgs, &pObj->asrcOutArgs);
    }
    outFrames = pObj->asrcOutArgs.outputSampleCount;
    if ((st != AUDIOLIB_SUCCESS) || (outFrames == 0U) || (outFrames > p->maxOutFrames))
    {
        swasrc_statInc(&pObj->stats.asrcErrors);
        /* Keep the timeline intact with one block of silence */
        outFrames = p->nominalOutFrames;
        memset(pObj->pAsrcOut, 0, outFrames * p->frameBytes);
    }
    pObj->asrcInFill = 0U;

    if (p->outStage)
    {
        swasrc_ssrcOutPush(pObj, pObj->pAsrcOut, outFrames);
    }
    else
    {
        /* Fixed size kernel: converts the worst case length, only outFrames are queued */
        swasrc_convert(pObj, pObj->f2qHandle, pObj->pAsrcOut, pObj->pTxWorkQ31);
        if (!swasrc_fifoWrite(&pObj->txFifo, (const uint8_t *)pObj->pTxWorkQ31, outFrames * p->frameBytes))
        {
            swasrc_statInc(&pObj->stats.txOverflows);
        }
    }

    /* Buffered audio of the whole chain in anchor_out frames, sampled at the same
     * point of every block cycle so the block sawtooth largely cancels:
     * TX FIFO + SSRC_out leftover (anchor_out) + RX FIFO + ASRC input (anchor_in, x ratio).
     * The ASRC input block was just emptied above, so its term is 0 at this point. */
    txFill = swasrc_fifoFill(&pObj->txFifo);
    rxFill = swasrc_fifoFill(&pObj->rxFifo);
    level  = ((double)txFill / (double)p->frameBytes) * p->txToAnchor;
    if (p->outStage)
    {
        level += (double)(pObj->ssrcOut.fillElems / p->numCh);
    }
    level += ((((double)rxFill / (double)p->frameBytes) * p->rxToAnchor) + (double)pObj->asrcInFill) * pObj->ratio;

    key = HwiP_disable();
    if (txFill > pObj->stats.txFillMaxBytes)
    {
        pObj->stats.txFillMaxBytes = txFill;
    }
    pObj->stats.blocksProcessed++;
    pObj->levelSum += level;
    pObj->levelCount++;
    HwiP_restore(key);

    return true;
}

/* ========================================================================== */
/*                         API: setup                                         */
/* ========================================================================== */

void SwAsrc_defaultConfig(SwAsrc_Config *pCfg)
{
    if (pCfg != NULL)
    {
        memset(pCfg, 0, sizeof(*pCfg));
        pCfg->ctrlPeriodSec = 0.1f;
        pCfg->blockSize     = 256U;
        pCfg->maxTrimPpm    = SWASRC_DEFAULT_TRIM_PPM;
    }
}

SwAsrc_Status SwAsrc_getMemSize(const SwAsrc_Config *pCfg, uint32_t *pBytes, uint32_t *pAlign)
{
    SwAsrc_Config eff;
    SwAsrc_Plan   plan;
    SwAsrc_Layout layout;
    SwAsrc_Alloc  alloc = {0U, 0U, 1U};
    SwAsrc_Status st;

    if ((pBytes == NULL) || (pAlign == NULL))
    {
        return SWASRC_E_PARAM;
    }
    st = swasrc_plan(pCfg, &eff, &plan);
    if (st == SWASRC_OK)
    {
        st = swasrc_layout(&plan, &alloc, &layout);
    }
    *pBytes = (st == SWASRC_OK) ? alloc.offset : 0U;
    *pAlign = (st == SWASRC_OK) ? alloc.maxAlign : 0U;
    return st;
}

SwAsrc_Status SwAsrc_create(SwAsrc_Handle *pHandle, const SwAsrc_Config *pCfg, void *pMem, uint32_t memBytes)
{
    SwAsrc_Config eff;
    SwAsrc_Plan   plan;
    SwAsrc_Layout layout;
    SwAsrc_Alloc  alloc = {0U, 0U, 1U};
    SwAsrc_Obj   *pObj;
    SwAsrc_Status st;

    if ((pHandle == NULL) || (pMem == NULL))
    {
        return SWASRC_E_PARAM;
    }
    *pHandle = NULL;

    /* Plan, then measure: the same layout run on a block aligned to the largest
     * alignment gives the same offsets, so the measured size is exact */
    st = swasrc_plan(pCfg, &eff, &plan);
    if (st == SWASRC_OK)
    {
        st = swasrc_layout(&plan, &alloc, &layout);
    }
    if (st != SWASRC_OK)
    {
        return st;
    }
    if ((memBytes < alloc.offset) || (((uintptr_t)pMem % alloc.maxAlign) != 0U))
    {
        return SWASRC_E_MEM;
    }

    memset(pMem, 0, alloc.offset);
    alloc.base   = (uintptr_t)pMem;
    alloc.offset = 0U;
    (void)swasrc_layout(&plan, &alloc, &layout);

    pObj           = layout.pObj;
    pObj->cfg      = eff;
    pObj->plan     = plan;
    pObj->memBytes = alloc.offset;
    pObj->ratio    = plan.nominalRatio;

    swasrc_fifoInit(&pObj->rxFifo, layout.pRxFifo, plan.rxFifoBytes);
    swasrc_fifoInit(&pObj->txFifo, layout.pTxFifo, plan.txFifoBytes);

    pObj->pRxWorkQ31 = layout.pRxWorkQ31;
    pObj->pRingWork  = layout.pRingWork;
    pObj->pTxWorkQ31 = layout.pTxWorkQ31;

    /* ASRC */
    st = swasrc_asrcInit(pObj, &layout);

    /* SSRC stages. SSRC_in writes into the ASRC input block, SSRC_out into its own block. */
    if ((st == SWASRC_OK) && plan.inStage)
    {
        st = swasrc_ssrcInit(&plan, &pObj->ssrcIn, &layout.ssrcIn, layout.pSsrcInHandle,
                             layout.pSsrcInRing, layout.pSsrcInCoeffs, pObj->pAsrcIn);
    }
    if ((st == SWASRC_OK) && plan.outStage)
    {
        st = swasrc_ssrcInit(&plan, &pObj->ssrcOut, &layout.ssrcOut, layout.pSsrcOutHandle,
                             layout.pSsrcOutRing, layout.pSsrcOutCoeffs, layout.pSsrcOutBlock);
    }

    /* Q31 -> float: one stage A input block. float -> Q31: one SSRC_out output
     * block, or without SSRC_out the worst case ASRC output. */
    pObj->q2fHandle = layout.pQ2fHandle;
    pObj->f2qHandle = layout.pF2qHandle;
    if (st == SWASRC_OK)
    {
        st = swasrc_convInit(&plan, &layout, pObj->q2fHandle, AUDIOLIB_INT32, AUDIOLIB_FLOAT32, plan.ssrcInFrames,
                             layout.pRxFifo, plan.inStage ? (void *)layout.pSsrcInRing : (void *)pObj->pAsrcIn);
    }
    if (st == SWASRC_OK)
    {
        st = swasrc_convInit(&plan, &layout, pObj->f2qHandle, AUDIOLIB_FLOAT32, AUDIOLIB_INT32,
                             plan.outStage ? plan.ssrcOutOutFrames : plan.maxOutFrames,
                             plan.outStage ? (void *)layout.pSsrcOutBlock : (void *)pObj->pAsrcOut,
                             plan.zeroCopy && plan.outStage ? (void *)layout.pTxFifo : (void *)pObj->pTxWorkQ31);
    }

    /* Ratio control */
    if ((st == SWASRC_OK) && (swasrc_ctrlInit(pObj) != SystemP_SUCCESS))
    {
        st = SWASRC_E_KERNEL;
    }

    if (st == SWASRC_OK)
    {
        pObj->stats.txFillMinBytes = plan.txFifoBytes;
        *pHandle = pObj;
    }
    return st;
}

void SwAsrc_delete(SwAsrc_Handle handle)
{
    if (handle != NULL)
    {
        handle->running  = false;
        handle->txPrimed = false;
    }
}

void SwAsrc_reset(SwAsrc_Handle handle)
{
    SwAsrc_Obj *pObj = handle;

    if (pObj == NULL)
    {
        return;
    }

    pObj->txPrimed   = false;
    pObj->asrcInFill = 0U;
    swasrc_fifoInit(&pObj->rxFifo, pObj->rxFifo.pBuf, pObj->rxFifo.sizeBytes);
    swasrc_fifoInit(&pObj->txFifo, pObj->txFifo.pBuf, pObj->txFifo.sizeBytes);

    (void)AUDIOLIB_asrc_set(pObj->asrcHandle, AUDIOLIB_ASRC_MODE_RESET,
                            (double)pObj->plan.anchorOut / (double)pObj->plan.anchorIn,
                            pObj->pAsrcNonInterleaved, pObj->pAsrcIn);
    if (pObj->plan.inStage)
    {
        pObj->ssrcIn.wrIdx     = 0U;
        pObj->ssrcIn.fillElems = 0U;
        (void)AUDIOLIB_ssrc_set(pObj->ssrcIn.handle, AUDIOLIB_SSRC_MODE_RESET, pObj->ssrcIn.pRing, NULL);
    }
    if (pObj->plan.outStage)
    {
        pObj->ssrcOut.wrIdx     = 0U;
        pObj->ssrcOut.fillElems = 0U;
        (void)AUDIOLIB_ssrc_set(pObj->ssrcOut.handle, AUDIOLIB_SSRC_MODE_RESET, pObj->ssrcOut.pRing, NULL);
    }
}

/* ========================================================================== */
/*                         API: audio I/O and processing                      */
/* ========================================================================== */

uint32_t SwAsrc_writeInput(SwAsrc_Handle handle, const int32_t *pIn, uint32_t frames)
{
    SwAsrc_Obj *pObj   = handle;
    uint32_t    queued = 0U;
    uint32_t    fill;
    uintptr_t   key;

    /* Counted for the rate measurement whatever happens to the data. Only this
     * function writes the counter, the latch reads it with one 32-bit load. */
    pObj->inFrames += frames;

    if (pObj->running)
    {
        if (swasrc_fifoWrite(&pObj->rxFifo, (const uint8_t *)pIn, frames * pObj->plan.frameBytes))
        {
            queued = frames;
        }
        else
        {
            swasrc_statInc(&pObj->stats.rxOverflows);
        }

        fill = swasrc_fifoFill(&pObj->rxFifo);
        key  = HwiP_disable();
        if (fill > pObj->stats.rxFillMaxBytes)
        {
            pObj->stats.rxFillMaxBytes = fill;
        }
        HwiP_restore(key);
    }
    return queued;
}

void SwAsrc_readOutput(SwAsrc_Handle handle, int32_t *pOut, uint32_t frames)
{
    SwAsrc_Obj    *pObj   = handle;
    const uint32_t bytes  = frames * pObj->plan.frameBytes;
    bool           played = false;
    uint32_t       fill;
    uintptr_t      key;

    pObj->outFrames += frames;

    if (pObj->running)
    {
        fill = swasrc_fifoFill(&pObj->txFifo);

        if (!pObj->txPrimed && (fill >= (pObj->plan.txPrimeFrames * pObj->plan.frameBytes)))
        {
            pObj->txPrimed = true;
            swasrc_statInc(&pObj->stats.txPrimes);
        }

        if (pObj->txPrimed)
        {
            played = swasrc_fifoRead(&pObj->txFifo, (uint8_t *)pOut, bytes);
            if (played)
            {
                fill = swasrc_fifoFill(&pObj->txFifo);
                key  = HwiP_disable();
                if (fill < pObj->stats.txFillMinBytes)
                {
                    pObj->stats.txFillMinBytes = fill;
                }
                HwiP_restore(key);
            }
            else
            {
                /* Ran dry: mute and re-prime instead of clicking on every late block */
                pObj->txPrimed = false;
                swasrc_statInc(&pObj->stats.txUnderruns);
            }
        }
    }

    if (!played)
    {
        memset(pOut, 0, bytes);
    }
}

uint32_t SwAsrc_process(SwAsrc_Handle handle)
{
    SwAsrc_Obj *pObj   = handle;
    uint32_t    blocks = 0U;
    bool        progress;

    if (!pObj->running)
    {
        return 0U;
    }

    /* Drain everything available, stage B first so it frees the ASRC input block
     * for stage A. A stage held up by a full TX FIFO is retried on the next call. */
    do
    {
        progress = swasrc_stageAsrc(pObj);
        if (progress)
        {
            blocks++;
        }
        progress = swasrc_stageIn(pObj) || progress;
    } while (progress);

    return blocks;
}

/* ========================================================================== */
/*                         API: status                                        */
/* ========================================================================== */

void SwAsrc_getStats(SwAsrc_Handle handle, SwAsrc_Stats *pStats, bool clearPeriod)
{
    SwAsrc_Obj *pObj = handle;
    uintptr_t   key;

    key     = HwiP_disable();
    *pStats = pObj->stats;
    if (clearPeriod)
    {
        pObj->stats.txFillMinBytes = pObj->plan.txFifoBytes;
        pObj->stats.txFillMaxBytes = 0U;
        pObj->stats.rxFillMaxBytes = 0U;
    }
    pStats->running = pObj->running;
    pStats->primed  = pObj->txPrimed;
    pStats->ratioPpm = (int32_t)(((pObj->ratio / pObj->plan.nominalRatio) - 1.0) * 1.0e6);
    HwiP_restore(key);

    /* No playback during the period: report 0 instead of the "not seen" marker */
    if (pStats->txFillMinBytes == pObj->plan.txFifoBytes)
    {
        pStats->txFillMinBytes = 0U;
    }
}

void SwAsrc_getInfo(SwAsrc_Handle handle, SwAsrc_Info *pInfo)
{
    const SwAsrc_Plan *p = &handle->plan;

    memset(pInfo, 0, sizeof(*pInfo));
    pInfo->anchorIn       = p->anchorIn;
    pInfo->anchorOut      = p->anchorOut;
    pInfo->ssrcInFactor   = p->inFactor;
    pInfo->ssrcInUp       = p->inUp;
    pInfo->ssrcOutFactor  = p->outFactor;
    pInfo->ssrcOutUp      = p->outUp;
    pInfo->inBlockFrames  = p->ssrcInFrames;
    pInfo->asrcInFrames   = p->blockSize;
    pInfo->asrcOutFrames  = p->nominalOutFrames;
    pInfo->outBlockFrames = p->outStage ? p->ssrcOutOutFrames : p->nominalOutFrames;
    pInfo->rxFifoBytes    = p->rxFifoBytes;
    pInfo->txFifoBytes    = p->txFifoBytes;
    pInfo->txPrimeBytes   = p->txPrimeFrames * p->frameBytes;
    pInfo->memBytes       = handle->memBytes;
    pInfo->nominalRatio   = p->nominalRatio;
    pInfo->zeroCopy       = p->zeroCopy;
    pInfo->asrcFilterName = gSwAsrcFilters[p->filterIdx].pName;
    pInfo->kernelImpl     = (p->funcStyle == (int8_t)AUDIOLIB_FUNCTION_NATC) ? SWASRC_KERNEL_NATC : SWASRC_KERNEL_OPTIMIZED;
}
