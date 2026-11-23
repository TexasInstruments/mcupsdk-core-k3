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

/**
 * \file   swasrc.c
 *
 * \brief  SWASRC conversion chain: chain parameters, memory map, kernel setup,
 *         audio I/O and the processing steps. Ratio control is in
 *         swasrc_ctrl.c, the FIFO in fifo/swasrc_fifo.c.
 *
 * Data path (the two FIFOs are single-producer / single-consumer):
 *
 *   SwAsrc_writeInput()  RX ISR:  input --> RX FIFO (Q31 @ fin)
 *
 *   SwAsrc_process()     task, per ASRC block:
 *     1. SwAsrc_runSsrcInStage()      RX FIFO -> Q31 to float -> [SSRC_in] -> ASRC input block
 *     2. SwAsrc_canRunSsrcOutStage()  TX FIFO can take the whole output of the block
 *     3. SwAsrc_runAsrc()             ASRC at the latest ratio
 *     4. SwAsrc_runSsrcOutStage()     [SSRC_out] -> float to Q31 -> TX FIFO
 *     5. SwAsrc_sampleLevel()         buffer level for the level correction
 *
 *   SwAsrc_readOutput()  TX ISR:  TX FIFO (Q31 @ fout) --> output
 *
 * [ ] = only when the rate needs it. The SSRC_in / SSRC_out stages always run: without
 *       their SSRC they only convert between Q31 and float.
 * Every kernel works on fixed size blocks, only the ASRC output length varies.
 * SSRC_out takes it in fixed chunks and keeps the rest (less than one chunk) in
 * its own input ring until the next block. With a power of two channel count
 * the Q31 <-> float kernels read the RX FIFO and write the TX FIFO in place.
 */

/* ========================================================================== */
/*                               Include Files                                */
/* ========================================================================== */

#include "swasrc_priv.h"

/* ========================================================================== */
/*                             Macros & Typedefs                              */
/* ========================================================================== */

/** \brief Index into gSwAsrcFilters[], one per anchor rate pair */
typedef enum
{
    SWASRC_F32TO48 = 0,     /* 32 kHz to 48 kHz family (up or same rate)   */
    SWASRC_F44TO32 = 1,     /* 44.1 kHz down to 32 kHz                     */
    SWASRC_F44TO48 = 2,     /* 44.1 kHz to 48 kHz family (up or same rate) */
    SWASRC_F48TO32 = 3,     /* 48 kHz down to 32 kHz                       */
    SWASRC_F48TO44 = 4,     /* 48 kHz down to 44.1 kHz                     */
    SWASRC_F48TO48 = 5      /* 48 kHz to 48 kHz                            */
} SwAsrc_FilterIdx;

/** \brief One ASRC prototype filter table */
typedef struct
{
    const float *pTable;    /* coefficients                       */
    uint32_t     bytes;     /* size of the table in bytes         */
    const char  *pName;     /* name printed by SwAsrc_getInfo()   */
} SwAsrc_FilterTable;

/**
 * \brief One supported rate. The same table is used for the input and the output rate.
 * The AUDIOLIB ASRC enum (sample_rate_t, AUDIOLIB_asrc.h) only has the anchors;
 * other rates use its SAMPLE_RATE_NA, which is never passed to the ASRC.
 */
typedef struct
{
    uint32_t           hz;          /* rate of this row, input or output        */
    uint32_t           anchorHz;    /* anchor of its family: 32 / 44.1 / 48 kHz */
    sample_rate_t      asrcRate;    /* AUDIOLIB ASRC enum, SAMPLE_RATE_NA if not an anchor */
    ssrc_sample_rate_t ssrcRate;    /* AUDIOLIB SSRC enum                       */
} SwAsrc_RateInfo;

/**
 * \brief Position in the caller's memory block while it is cut into aligned pieces.
 * Nothing is allocated: SwAsrc_carveMem() only hands out addresses inside the
 * block. With base 0 it only measures the size and the largest alignment.
 */
typedef struct
{
    uintptr_t base;         /* start of the caller's block (0 = measure only) */
    uint32_t  offset;       /* bytes used so far                              */
    uint32_t  maxAlign;     /* largest alignment requested so far             */
} SwAsrc_MemCursor;

/** \brief Init arguments and buffer sizes of one SSRC stage, from the AUDIOLIB getters */
typedef struct
{
    AUDIOLIB_ssrc_InitArgs       args;          /* kernel init arguments          */
    AUDIOLIB_ssrc_bufferParams_t ring;          /* circular input buffer size     */
    uint32_t                     outFrames;     /* output frames per kernel call  */
    uint32_t                     coeffBytes;    /* filter coefficient size        */
    uint32_t                     handleBytes;   /* kernel handle size             */
} SwAsrc_SsrcSizes;

/** \brief Address of every buffer in the instance memory block, and the kernel init arguments */
typedef struct
{
    SwAsrc_Obj                      *pObj;
    SwAsrc_SsrcSizes                 ssrcIn, ssrcOut;
    float                           *pSsrcInRing, *pSsrcOutRing, *pSsrcInCoeffs, *pSsrcOutCoeffs, *pSsrcOutBlock;
    float                           *pAsrcNonInterleaved, *pAsrcOut, *pAsrcIn, *pAsrcFilterRem, *pAsrcCoeffs;
    float                           *pRingWork;
    int32_t                         *pRxWorkQ31, *pTxWorkQ31;
    uint8_t                         *pRxFifo, *pTxFifo;
    void                            *pAsrcHandle, *pMatTransHandle, *pSsrcInHandle, *pSsrcOutHandle;
    void                            *pQ2fHandle, *pF2qHandle;
    AUDIOLIB_asrc_InitArgs           asrcArgs;
    uint32_t                         asrcOutFrames;
    AUDIOLIB_typeConversion_InitArgs convArgs;
} SwAsrc_MemMap;

/* ========================================================================== */
/*                           Function Declarations                            */
/* ========================================================================== */

static inline bool SwAsrc_isPowerOf2(uint32_t x);
static uint32_t SwAsrc_roundUpPowerOf2(uint32_t x);
static inline uint32_t SwAsrc_getMax(uint32_t a, uint32_t b);
static inline uint32_t SwAsrc_divideRoundUp(uint32_t num, uint32_t den);
static uint32_t SwAsrc_convertSecToTicks(float sec, float tickSec);
static const SwAsrc_RateInfo *SwAsrc_findRate(uint32_t hz);
static SwAsrc_Status SwAsrc_computeChainParams(const SwAsrc_Config *pCfg, SwAsrc_Config *pEff, SwAsrc_ChainParams *pParams);
static void *SwAsrc_carveMem(SwAsrc_MemCursor *pCur, uint32_t bytes, uint32_t align);
static SwAsrc_Status SwAsrc_getSsrcSizes(const SwAsrc_ChainParams *p, uint32_t inHz, uint32_t outHz, uint32_t inFrames,
                                         SwAsrc_SsrcSizes *pSizes);
static SwAsrc_Status SwAsrc_mapMemory(const SwAsrc_ChainParams *p, SwAsrc_MemCursor *pCur, SwAsrc_MemMap *pL);
static SwAsrc_Status SwAsrc_initAsrc(SwAsrc_Obj *pObj, SwAsrc_MemMap *pL);
static SwAsrc_Status SwAsrc_initSsrc(const SwAsrc_ChainParams *p, SwAsrc_SsrcStage *pSsrc, SwAsrc_SsrcSizes *pSizes,
                                     void *pHandle, float *pRing, float *pCoeffs, float *pOut);
static SwAsrc_Status SwAsrc_initConversion(const SwAsrc_ChainParams *p, SwAsrc_MemMap *pL, void *pHandle,
                                           uint32_t inType, uint32_t outType, uint32_t frames, void *pIn, void *pOut);
static inline void SwAsrc_convertFormat(SwAsrc_Obj *pObj, AUDIOLIB_kernelHandle handle, void *pIn, void *pOut);
static void SwAsrc_writeRing(SwAsrc_SsrcStage *pSsrc, const float *pSrc, uint32_t elems);
static bool SwAsrc_runSsrc(SwAsrc_SsrcStage *pSsrc, float *pOut);
static void SwAsrc_runInputChunk(SwAsrc_Obj *pObj);
static bool SwAsrc_runSsrcInStage(SwAsrc_Obj *pObj);
static bool SwAsrc_canRunSsrcOutStage(const SwAsrc_Obj *pObj);
static uint32_t SwAsrc_runAsrc(SwAsrc_Obj *pObj);
static void SwAsrc_pushSsrcOut(SwAsrc_Obj *pObj, const float *pSrc, uint32_t frames);
static void SwAsrc_runSsrcOutStage(SwAsrc_Obj *pObj, uint32_t frames);
static void SwAsrc_sampleLevel(SwAsrc_Obj *pObj);

/* ========================================================================== */
/*                              Global Variables                              */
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

/* ASRC prototype filter table per SwAsrc_FilterIdx */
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

/* Supported rates, see SwAsrc_RateInfo */
static const SwAsrc_RateInfo gSwAsrcRates[] = {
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

/* ========================================================================== */
/*                            Function Definitions                            */
/* ========================================================================== */

/**
 * \brief  Checks whether a value is a power of two.
 *
 * \param  x  Value to check
 *
 * \return true if x is a power of two (0 is not)
 */
static inline bool SwAsrc_isPowerOf2(uint32_t x)
{
    return (x != 0U) && ((x & (x - 1U)) == 0U);
}

/**
 * \brief  Rounds a value up to the next power of two.
 *
 * \param  x  Value to round
 *
 * \return Smallest power of two that is >= x
 */
static uint32_t SwAsrc_roundUpPowerOf2(uint32_t x)
{
    uint32_t p = 1U;

    while (p < x)
    {
        p <<= 1U;
    }
    return p;
}

/**
 * \brief  Returns the larger of two values.
 *
 * \param  a  First value
 * \param  b  Second value
 *
 * \return The larger value
 */
static inline uint32_t SwAsrc_getMax(uint32_t a, uint32_t b)
{
    return (a > b) ? a : b;
}

/**
 * \brief  Integer division that rounds up.
 *
 * \param  num  Numerator
 * \param  den  Denominator, not 0
 *
 * \return num / den rounded up
 */
static inline uint32_t SwAsrc_divideRoundUp(uint32_t num, uint32_t den)
{
    return (num + den - 1U) / den;
}

/**
 * \brief  Converts a time to a number of control periods, rounded to the nearest period.
 *
 * \param  sec      Time in seconds
 * \param  tickSec  Control period in seconds
 *
 * \return Number of control periods, at least 1
 */
static uint32_t SwAsrc_convertSecToTicks(float sec, float tickSec)
{
    uint32_t ticks = (uint32_t)((sec / tickSec) + 0.5f);

    return (ticks == 0U) ? 1U : ticks;
}

/**
 * \brief  Looks up a sample rate in the table of supported rates.
 *
 * \param  hz  Sample rate in Hz
 *
 * \return Table entry, or NULL if the rate is not supported
 */
static const SwAsrc_RateInfo *SwAsrc_findRate(uint32_t hz)
{
    const SwAsrc_RateInfo *pRate = NULL;
    uint32_t               i;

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

/**
 * \brief  Validates the configuration, fills in the defaults and computes the chain parameters:
 *         the anchor rates, the SSRC stages, block and FIFO sizes, the ASRC filter and the control
 *         timing.
 *
 * \param  pCfg     Configuration from the application
 * \param  pEff     [out] Configuration with the defaults filled in
 * \param  pParams  [out] Chain parameters
 *
 * \return SWASRC_OK, SWASRC_E_PARAM (invalid configuration) or SWASRC_E_RATE (rate not supported)
 */
static SwAsrc_Status SwAsrc_computeChainParams(const SwAsrc_Config *pCfg, SwAsrc_Config *pEff, SwAsrc_ChainParams *pParams)
{
    SwAsrc_ChainParams *p = pParams;
    uint32_t            minPrime;
    float               hwIn, hwOut;

    if (pCfg == NULL)
    {
        return SWASRC_E_PARAM;
    }
    *pEff = *pCfg;
    memset(p, 0, sizeof(*p));

    if ((SwAsrc_findRate(pEff->inRate) == NULL) || (SwAsrc_findRate(pEff->outRate) == NULL))
    {
        return SWASRC_E_RATE;
    }
    if (pEff->blockSize == 0U)
    {
        pEff->blockSize = SWASRC_BLOCK_SIZE_DEFAULT;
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
    hwIn  = pEff->hwInRate  / (float)pEff->inRate;
    hwOut = pEff->hwOutRate / (float)pEff->outRate;
    if ((pEff->numChannels == 0U) || (pEff->numChannels > SWASRC_MAX_CHANNELS) ||
        (pEff->inChunkFrames == 0U) || (pEff->outChunkFrames == 0U) ||
        !(pEff->ctrlPeriodSec > 0.0f) || (pEff->maxTrimPpm < 0.0f) ||
        ((pEff->blockSize != SWASRC_BLOCK_SIZE_SMALL) && (pEff->blockSize != SWASRC_BLOCK_SIZE_DEFAULT)) ||
        ((pEff->kernelImpl != SWASRC_KERNEL_OPTIMIZED) && (pEff->kernelImpl != SWASRC_KERNEL_NATC)) ||
        (hwIn  < (1.0f - (float)SWASRC_RATIO_TOLERANCE)) || (hwIn  > (1.0f + (float)SWASRC_RATIO_TOLERANCE)) ||
        (hwOut < (1.0f - (float)SWASRC_RATIO_TOLERANCE)) || (hwOut > (1.0f + (float)SWASRC_RATIO_TOLERANCE)))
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
    p->zeroCopy   = SwAsrc_isPowerOf2(p->numCh);

    /* Stages: fin -> anchor_in (SSRC_in), anchor_in -> anchor_out (ASRC), anchor_out -> fout (SSRC_out) */
    p->anchorIn  = SwAsrc_findRate(p->inRate)->anchorHz;
    p->anchorOut = SwAsrc_findRate(p->outRate)->anchorHz;
    p->inUp      = (p->inRate < p->anchorIn);
    p->inFactor  = p->inUp ? (p->anchorIn / p->inRate) : (p->inRate / p->anchorIn);
    p->inStage   = (p->inFactor > 1U);
    p->outUp     = (p->outRate > p->anchorOut);
    p->outFactor = p->outUp ? (p->outRate / p->anchorOut) : (p->anchorOut / p->outRate);
    p->outStage  = (p->outFactor > 1U);
    if (!SwAsrc_isPowerOf2(p->inFactor) || (p->inFactor > SWASRC_SSRC_MAX_FACTOR) ||
        !SwAsrc_isPowerOf2(p->outFactor) || (p->outFactor > SWASRC_SSRC_MAX_FACTOR))
    {
        return SWASRC_E_RATE;
    }

    /* Block geometry */
    p->ssrcInFrames     = p->inUp ? (p->blockSize / p->inFactor) : p->blockSize;
    p->ssrcInOutFrames  = p->inUp ? p->blockSize : (p->blockSize / p->inFactor);
    p->ssrcOutInFrames  = p->outUp ? SWASRC_SSRC_OUT_UP_FRAMES : SWASRC_SSRC_OUT_DOWN_FRAMES;
    p->ssrcOutOutFrames = p->outUp ? (p->ssrcOutInFrames * p->outFactor) : (p->ssrcOutInFrames / p->outFactor);
    p->nominalOutFrames = SwAsrc_divideRoundUp(p->blockSize * p->anchorOut, p->anchorIn);
    p->maxOutFrames     = p->nominalOutFrames + SWASRC_ASRC_MAX_MODULO;
    p->txPeriodFrames   = SwAsrc_divideRoundUp(p->blockSize * p->outRate, p->anchorIn);
    /* Step 4 writes the whole output of one ASRC block to the TX FIFO:
     * with SSRC_out every complete chunk of leftover plus worst case ASRC output */
    p->txBlockFrames    = p->outStage ?
                          ((((p->ssrcOutInFrames - 1U) + p->maxOutFrames) / p->ssrcOutInFrames) * p->ssrcOutOutFrames) :
                          (((p->maxOutFrames * p->outRate) / p->anchorOut) + 1U);

    /* Output prime level: default two block periods plus one SSRC_out chunk */
    minPrime = SwAsrc_getMax(p->txPeriodFrames, pEff->outChunkFrames);
    if (pEff->txPrimeFrames == 0U)
    {
        pEff->txPrimeFrames = (SWASRC_TX_PRIME_BLOCKS * p->txPeriodFrames) + (p->outStage ? p->ssrcOutOutFrames : 0U);
    }
    if (pEff->txPrimeFrames < minPrime)
    {
        return SWASRC_E_PARAM;
    }
    p->txPrimeFrames = pEff->txPrimeFrames;

    /* FIFO sizes, powers of two. RX: several input chunks or 12.5 ms. TX: the
     * prime level, one block of level jitter and the block being written. */
    p->rxFifoBytes  = SwAsrc_roundUpPowerOf2(SwAsrc_getMax(SwAsrc_getMax(SWASRC_RX_FIFO_STAGE_CALLS * p->ssrcInFrames,
                                                                         p->inRate / SWASRC_RX_FIFO_MIN_DIVISOR),
                                                           SWASRC_FIFO_MIN_CHUNKS * pEff->inChunkFrames) * p->frameBytes);
    p->txFifoBytes  = SwAsrc_roundUpPowerOf2((p->txPrimeFrames + (SWASRC_TX_FIFO_BLOCKS * p->txBlockFrames)) *
                                             p->frameBytes);

    /* Ratio: side frames -> anchor frames, hardware rates in the anchor domain */
    p->rxToAnchor   = (double)p->anchorIn  / (double)p->inRate;
    p->txToAnchor   = (double)p->anchorOut / (double)p->outRate;
    p->hwAnchorIn   = (float)((double)pEff->hwInRate  * p->rxToAnchor);
    p->hwAnchorOut  = (float)((double)pEff->hwOutRate * p->txToAnchor);
    p->nominalRatio = ((double)pEff->hwOutRate * p->txToAnchor) / ((double)pEff->hwInRate * p->rxToAnchor);

    /* ASRC prototype filter */
    if (p->anchorIn == SWASRC_ANCHOR_32K)
    {
        p->filterIdx = SWASRC_F32TO48;
    }
    else if ((p->anchorIn == SWASRC_ANCHOR_44K1) && (p->anchorOut == SWASRC_ANCHOR_32K))
    {
        p->filterIdx = SWASRC_F44TO32;
    }
    else if (p->anchorIn == SWASRC_ANCHOR_44K1)
    {
        p->filterIdx = SWASRC_F44TO48;
    }
    else if (p->anchorOut == SWASRC_ANCHOR_32K)
    {
        p->filterIdx = SWASRC_F48TO32;
    }
    else if (p->anchorOut == SWASRC_ANCHOR_44K1)
    {
        p->filterIdx = SWASRC_F48TO44;
    }
    else
    {
        p->filterIdx = SWASRC_F48TO48;
    }

    /* Control loop timing and level correction clamp */
    p->tickSec       = pEff->ctrlPeriodSec;
    p->warmupTicks   = SwAsrc_convertSecToTicks(SWASRC_WARMUP_SEC, p->tickSec);
    p->settleTicks   = SwAsrc_convertSecToTicks(SWASRC_SETTLE_SEC, p->tickSec);
    p->setpointTicks = SwAsrc_convertSecToTicks(SWASRC_SETPOINT_SEC, p->tickSec);
    p->maxTrimPpm    = pEff->maxTrimPpm;

    return SWASRC_OK;
}

/**
 * \brief  Takes the next aligned piece of the caller's memory block. Nothing is allocated: only
 *         the offset moves. With base 0 it only measures.
 *
 * \param  pCur   Memory cursor
 * \param  bytes  Size of the piece
 * \param  align  Alignment, a power of two
 *
 * \return Address of the piece (an offset from 0 when only measuring)
 */
static void *SwAsrc_carveMem(SwAsrc_MemCursor *pCur, uint32_t bytes, uint32_t align)
{
    uint32_t off = (pCur->offset + align - 1U) & ~(align - 1U);

    pCur->offset = off + bytes;
    if (align > pCur->maxAlign)
    {
        pCur->maxAlign = align;
    }
    return (void *)(pCur->base + off);
}

/**
 * \brief  Fills the SSRC init arguments and gets the buffer, coefficient and handle sizes from
 *         AUDIOLIB for one SSRC stage.
 *
 * \param  p         Chain parameters
 * \param  inHz      Input rate of the stage
 * \param  outHz     Output rate of the stage
 * \param  inFrames  Input frames per kernel call
 * \param  pSizes    [out] Init arguments and sizes
 *
 * \return SWASRC_OK, SWASRC_E_RATE (ratio not supported) or SWASRC_E_KERNEL (AUDIOLIB getter
 *         failed)
 */
static SwAsrc_Status SwAsrc_getSsrcSizes(const SwAsrc_ChainParams *p, uint32_t inHz, uint32_t outHz, uint32_t inFrames,
                                         SwAsrc_SsrcSizes *pSizes)
{
    ssrc_sample_rate_t inRate  = SwAsrc_findRate(inHz)->ssrcRate;
    ssrc_sample_rate_t outRate = SwAsrc_findRate(outHz)->ssrcRate;
    int32_t            val;

    memset(pSizes, 0, sizeof(*pSizes));
    if (AUDIOLIB_ssrc_checkValidRatio(inRate, outRate) != AUDIOLIB_SUCCESS)
    {
        return SWASRC_E_RATE;
    }

    pSizes->args.funcStyle        = p->funcStyle;
    pSizes->args.inputSampleCount = inFrames;
    pSizes->args.sampleDataType   = AUDIOLIB_FLOAT32;
    pSizes->args.inputSampleRate  = inRate;
    pSizes->args.outputSampleRate = outRate;
    pSizes->args.numChannels      = (uint8_t)p->numCh;
    pSizes->args.dataFormat       = AUDIOLIB_DATA_FORMAT_INTERLEAVED;
    pSizes->args.bufferFormat     = AUDIOLIB_SSRC_BUFFER_FORMAT_PING_PONG_CIRCULAR;
    pSizes->args.enableMMA        = 0U;
    pSizes->args.mmaSize          = DSPLIB_MMA_SIZE_32_BIT;

    /* Circular input buffer: aligned to its own size (one ring), x4 adds a second half as intermediate */
    if ((AUDIOLIB_ssrc_getCircularBufferParams(inRate, outRate, inFrames, (uint8_t)p->numCh, AUDIOLIB_FLOAT32,
                                               &pSizes->ring) != AUDIOLIB_SUCCESS) ||
        !SwAsrc_isPowerOf2(pSizes->ring.alignment) ||
        ((pSizes->ring.alignment / sizeof(float)) < (inFrames * p->numCh)))
    {
        return SWASRC_E_KERNEL;
    }

    val = AUDIOLIB_ssrc_getOutBufferLength(inRate, outRate, inFrames);
    if (val <= 0)
    {
        return SWASRC_E_KERNEL;
    }
    pSizes->outFrames = (uint32_t)val;

    val = AUDIOLIB_ssrc_getFilterCoeffSize(inRate, outRate, AUDIOLIB_SSRC_BUFFER_FORMAT_PING_PONG_CIRCULAR,
                                           0U, DSPLIB_MMA_SIZE_32_BIT, AUDIOLIB_FLOAT32);
    if (val <= 0)
    {
        return SWASRC_E_KERNEL;
    }
    pSizes->coeffBytes = (uint32_t)val;

    val = AUDIOLIB_ssrc_getHandleSize(&pSizes->args);
    if (val <= 0)
    {
        return SWASRC_E_KERNEL;
    }
    pSizes->handleBytes = (uint32_t)val;

    return SWASRC_OK;
}

/**
 * \brief  Places every buffer of the instance in the caller's memory block, largest alignment
 *         first so that a block aligned to the largest alignment has no gaps. Run once with base 0
 *         to measure the size, then again on the real block.
 *
 * \param  p     Chain parameters
 * \param  pCur  Memory cursor
 * \param  pL    [out] Buffer addresses and kernel init arguments
 *
 * \return SWASRC_OK, SWASRC_E_RATE or SWASRC_E_KERNEL (AUDIOLIB sizes do not match the chain
 *         parameters)
 */
static SwAsrc_Status SwAsrc_mapMemory(const SwAsrc_ChainParams *p, SwAsrc_MemCursor *pCur, SwAsrc_MemMap *pL)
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
        st = SwAsrc_getSsrcSizes(p, p->inRate, p->anchorIn, p->ssrcInFrames, &pL->ssrcIn);
        if (st != SWASRC_OK)
        {
            /* Rate pair not supported or an AUDIOLIB getter failed */
            return st;
        }
        if (pL->ssrcIn.outFrames != p->ssrcInOutFrames)
        {
            /* The buffer sizes in the chain parameters assume this output per call */
            return SWASRC_E_KERNEL;
        }
    }
    if (p->outStage)
    {
        st = SwAsrc_getSsrcSizes(p, p->anchorOut, p->outRate, p->ssrcOutInFrames, &pL->ssrcOut);
        if (st != SWASRC_OK)
        {
            /* Rate pair not supported or an AUDIOLIB getter failed */
            return st;
        }
        if (pL->ssrcOut.outFrames != p->ssrcOutOutFrames)
        {
            /* The buffer sizes in the chain parameters assume this output per call */
            return SWASRC_E_KERNEL;
        }
    }

    val = AUDIOLIB_asrc_getOutBufferLength(SwAsrc_findRate(p->anchorIn)->asrcRate, SwAsrc_findRate(p->anchorOut)->asrcRate,
                                           p->blockSize);
    if ((val <= 0) || ((uint32_t)val > p->maxOutFrames))
    {
        return SWASRC_E_KERNEL;
    }
    pL->asrcOutFrames = (uint32_t)val;

    pL->asrcArgs.funcStyle              = p->funcStyle;
    pL->asrcArgs.maxSampleCountPerBlock = p->blockSize;
    pL->asrcArgs.sampleDataType         = AUDIOLIB_FLOAT32;
    pL->asrcArgs.inputSampleRate        = SwAsrc_findRate(p->anchorIn)->asrcRate;
    pL->asrcArgs.outputSampleRate       = SwAsrc_findRate(p->anchorOut)->asrcRate;
    pL->asrcArgs.numChannels            = (uint8_t)p->numCh;
    pL->asrcArgs.dataFormat             = AUDIOLIB_DATA_FORMAT_INTERLEAVED;
    pL->asrcArgs.frameModuloFactor      = SWASRC_FRAME_MODULO;

    pL->convArgs.funcStyle = p->funcStyle;
    pL->convArgs.testQ31   = 1U;    /* Q31 (2^31 scale), 0 would be Q23 */

    /* ---- SSRC rings: aligned to their own size, largest first ------------ */
    outRingFirst = p->inStage && p->outStage && (pL->ssrcOut.ring.alignment > pL->ssrcIn.ring.alignment);
    if (outRingFirst)
    {
        pL->pSsrcOutRing = SwAsrc_carveMem(pCur, pL->ssrcOut.ring.bufferSize, pL->ssrcOut.ring.alignment);
    }
    if (p->inStage)
    {
        pL->pSsrcInRing = SwAsrc_carveMem(pCur, pL->ssrcIn.ring.bufferSize, pL->ssrcIn.ring.alignment);
    }
    if (p->outStage && !outRingFirst)
    {
        pL->pSsrcOutRing = SwAsrc_carveMem(pCur, pL->ssrcOut.ring.bufferSize, pL->ssrcOut.ring.alignment);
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
    pL->pAsrcNonInterleaved = SwAsrc_carveMem(pCur, SwAsrc_getMax(bytes, (uint32_t)val), SWASRC_ALIGN_ASRC_WORK);

    pL->pAsrcOut = SwAsrc_carveMem(pCur, (p->maxOutFrames + (SWASRC_ASRC_OUT_SPARE_BLOCKS * p->blockSize)) * frameBytes,
                                   SWASRC_ALIGN_ASRC_OUT);

    pL->pObj = SwAsrc_carveMem(pCur, (uint32_t)sizeof(SwAsrc_Obj), SWASRC_ALIGN_DEFAULT);

    /* ---- FIFOs ----------------------------------------------------------- */
    pL->pRxFifo = SwAsrc_carveMem(pCur, p->rxFifoBytes, SWASRC_ALIGN_DEFAULT);
    pL->pTxFifo = SwAsrc_carveMem(pCur, p->txFifoBytes, SWASRC_ALIGN_DEFAULT);

    /* ---- ASRC input, filter state and coefficients ----------------------- */
    pL->pAsrcIn = SwAsrc_carveMem(pCur, p->blockSize * frameBytes, SWASRC_ALIGN_DEFAULT);

    bytes = p->numCh * (SWASRC_FRAME_MODULO - 1U) * SWASRC_SAMPLE_BYTES * (uint32_t)sizeof(float);
    val   = AUDIOLIB_asrc_getFilterRembufSize((uint8_t)p->numCh, AUDIOLIB_FLOAT32, SWASRC_FRAME_MODULO);
    if (val < 0)
    {
        return SWASRC_E_KERNEL;
    }
    pL->pAsrcFilterRem = SwAsrc_carveMem(pCur, SwAsrc_getMax(bytes, (uint32_t)val), SWASRC_ALIGN_DEFAULT);

    val = AUDIOLIB_asrc_getFilterCoeffSize(AUDIOLIB_FLOAT32);
    if ((val <= 0) || ((uint32_t)val > gSwAsrcFilters[p->filterIdx].bytes))
    {
        return SWASRC_E_KERNEL;
    }
    pL->pAsrcCoeffs = SwAsrc_carveMem(pCur, gSwAsrcFilters[p->filterIdx].bytes, AUDIOLIB_L2DATA_ALIGNMENT);

    /* ---- SSRC coefficients and output ------------------------------------ */
    if (p->inStage)
    {
        pL->pSsrcInCoeffs = SwAsrc_carveMem(pCur, pL->ssrcIn.coeffBytes, AUDIOLIB_L2DATA_ALIGNMENT);
    }
    if (p->outStage)
    {
        pL->pSsrcOutCoeffs = SwAsrc_carveMem(pCur, pL->ssrcOut.coeffBytes, AUDIOLIB_L2DATA_ALIGNMENT);
        pL->pSsrcOutBlock  = SwAsrc_carveMem(pCur, p->ssrcOutOutFrames * frameBytes, SWASRC_ALIGN_DEFAULT);
    }

    /* ---- Work buffers ---------------------------------------------------- */
    if (!p->zeroCopy)
    {
        /* Blocks may straddle the RX FIFO / SSRC_in ring end: go through linear buffers */
        pL->pRxWorkQ31 = SwAsrc_carveMem(pCur, p->ssrcInFrames * frameBytes, SWASRC_ALIGN_DEFAULT);
        if (p->inStage)
        {
            pL->pRingWork = SwAsrc_carveMem(pCur, p->ssrcInFrames * frameBytes, SWASRC_ALIGN_DEFAULT);
        }
    }
    /* float -> Q31 before the TX FIFO when not converted in place: without
     * SSRC_out (variable ASRC output) or when blocks may straddle the FIFO end */
    txWorkFrames = (!p->outStage) ? p->txBlockFrames : ((!p->zeroCopy) ? p->ssrcOutOutFrames : 0U);
    if (txWorkFrames != 0U)
    {
        pL->pTxWorkQ31 = SwAsrc_carveMem(pCur, txWorkFrames * frameBytes, SWASRC_ALIGN_DEFAULT);
    }

    /* ---- Kernel handles -------------------------------------------------- */
    val = AUDIOLIB_asrc_getHandleSize(&pL->asrcArgs);
    if (val <= 0)
    {
        return SWASRC_E_KERNEL;
    }
    pL->pAsrcHandle = SwAsrc_carveMem(pCur, (uint32_t)val, SWASRC_ALIGN_DEFAULT);

    val = DSPLIB_matTrans_getHandleSize(NULL);
    if (val <= 0)
    {
        return SWASRC_E_KERNEL;
    }
    pL->pMatTransHandle = SwAsrc_carveMem(pCur, (uint32_t)val, SWASRC_ALIGN_DEFAULT);

    if (p->inStage)
    {
        pL->pSsrcInHandle = SwAsrc_carveMem(pCur, pL->ssrcIn.handleBytes, SWASRC_ALIGN_DEFAULT);
    }
    if (p->outStage)
    {
        pL->pSsrcOutHandle = SwAsrc_carveMem(pCur, pL->ssrcOut.handleBytes, SWASRC_ALIGN_DEFAULT);
    }

    val = AUDIOLIB_typeConversion_getHandleSize(&pL->convArgs);
    if (val <= 0)
    {
        return SWASRC_E_KERNEL;
    }
    pL->pQ2fHandle = SwAsrc_carveMem(pCur, (uint32_t)val, SWASRC_ALIGN_DEFAULT);
    pL->pF2qHandle = SwAsrc_carveMem(pCur, (uint32_t)val, SWASRC_ALIGN_DEFAULT);

    return SWASRC_OK;
}

/* ========================================================================== */
/*                         Kernel initialization                              */
/* ========================================================================== */

/**
 * \brief  Copies the ASRC filter into the instance memory and initializes the ASRC kernel at the
 *         nominal ratio.
 *
 * \param  pObj  Instance
 * \param  pL    Memory map
 *
 * \return SWASRC_OK or SWASRC_E_KERNEL
 */
static SwAsrc_Status SwAsrc_initAsrc(SwAsrc_Obj *pObj, SwAsrc_MemMap *pL)
{
    const SwAsrc_ChainParams *p      = &pObj->params;
    AUDIOLIB_bufParams2D_t    bufIn  = {AUDIOLIB_FLOAT32, p->numCh, p->blockSize, (int32_t)p->frameBytes};
    AUDIOLIB_bufParams2D_t    bufOut = {AUDIOLIB_FLOAT32, p->numCh, pL->asrcOutFrames, (int32_t)p->frameBytes};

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

/**
 * \brief  Copies the SSRC filter into the instance memory and initializes one SSRC stage.
 *
 * \param  p        Chain parameters
 * \param  pSsrc    [out] SSRC stage
 * \param  pSizes   Init arguments and sizes
 * \param  pHandle  Kernel handle memory
 * \param  pRing    Circular input buffer
 * \param  pCoeffs  Filter coefficient memory
 * \param  pOut     Output buffer
 *
 * \return SWASRC_OK or SWASRC_E_KERNEL
 */
static SwAsrc_Status SwAsrc_initSsrc(const SwAsrc_ChainParams *p, SwAsrc_SsrcStage *pSsrc, SwAsrc_SsrcSizes *pSizes,
                                     void *pHandle, float *pRing, float *pCoeffs, float *pOut)
{
    AUDIOLIB_bufParams2D_t bufIn  = {AUDIOLIB_FLOAT32, p->numCh, pSizes->args.inputSampleCount, (int32_t)p->frameBytes};
    AUDIOLIB_bufParams2D_t bufOut = {AUDIOLIB_FLOAT32, p->numCh, pSizes->outFrames, (int32_t)p->frameBytes};

    pSsrc->handle     = pHandle;
    pSsrc->pRing      = pRing;
    pSsrc->ringElems  = pSizes->ring.alignment / (uint32_t)sizeof(float);
    pSsrc->wrIdx      = 0U;
    pSsrc->chunkElems = pSizes->args.inputSampleCount * p->numCh;
    pSsrc->fillElems  = 0U;
    pSsrc->pCoeffs    = pCoeffs;
    pSsrc->pOut       = pOut;

    if ((AUDIOLIB_ssrc_copyFilterCoeffs(pSizes->args.inputSampleRate, pSizes->args.outputSampleRate,
                                        AUDIOLIB_SSRC_BUFFER_FORMAT_PING_PONG_CIRCULAR, 0U, DSPLIB_MMA_SIZE_32_BIT,
                                        AUDIOLIB_FLOAT32, gSwAsrcSsrcDn1, gSwAsrcSsrcDn2, gSwAsrcSsrcUp1,
                                        gSwAsrcSsrcUp2, (int32_t)pSizes->coeffBytes, pCoeffs) != AUDIOLIB_SUCCESS) ||
        (AUDIOLIB_ssrc_init_checkParams(pHandle, &bufIn, &bufOut, &pSizes->args) != AUDIOLIB_SUCCESS) ||
        (AUDIOLIB_ssrc_init(pHandle, &bufIn, &bufOut, &pSizes->args) != AUDIOLIB_SUCCESS) ||
        /* Mandatory after every init: clears the filter history in the ring */
        (AUDIOLIB_ssrc_set(pHandle, AUDIOLIB_SSRC_MODE_RESET, pRing, NULL) != AUDIOLIB_SUCCESS) ||
        (AUDIOLIB_ssrc_exec_checkParams(pHandle, pRing, NULL, pCoeffs, pOut) != AUDIOLIB_SUCCESS))
    {
        return SWASRC_E_KERNEL;
    }
    return SWASRC_OK;
}

/**
 * \brief  Initializes one AUDIOLIB type conversion (Q31 to float or float to Q31) for a fixed
 *         block of interleaved frames.
 *
 * \param  p        Chain parameters
 * \param  pL       Memory map
 * \param  pHandle  Kernel handle memory
 * \param  inType   AUDIOLIB input data type
 * \param  outType  AUDIOLIB output data type
 * \param  frames   Frames per call
 * \param  pIn      Input buffer
 * \param  pOut     Output buffer
 *
 * \return SWASRC_OK or SWASRC_E_KERNEL
 */
static SwAsrc_Status SwAsrc_initConversion(const SwAsrc_ChainParams *p, SwAsrc_MemMap *pL, void *pHandle,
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

/**
 * \brief  Runs one type conversion (Q31 to float or float to Q31) on a fixed size block. A kernel
 *         error is only counted.
 *
 * \param  pObj    Instance
 * \param  handle  Type conversion kernel
 * \param  pIn     Input block
 * \param  pOut    Output block
 */
static inline void SwAsrc_convertFormat(SwAsrc_Obj *pObj, AUDIOLIB_kernelHandle handle, void *pIn, void *pOut)
{
    if (AUDIOLIB_typeConversion_exec(handle, pIn, pOut) != AUDIOLIB_SUCCESS)
    {
        SwAsrc_incrementStat(&pObj->stats.asrcErrors);
    }
}

/**
 * \brief  Appends samples to the next chunk in the SSRC circular input buffer, wrapping at its
 *         end.
 *
 * \param  pSsrc  SSRC stage
 * \param  pSrc   Samples to append
 * \param  elems  Number of floats
 */
static void SwAsrc_writeRing(SwAsrc_SsrcStage *pSsrc, const float *pSrc, uint32_t elems)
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

/**
 * \brief  Runs the SSRC kernel on the chunk that is complete in the ring and moves on to the next
 *         chunk.
 *
 * \param  pSsrc  SSRC stage
 * \param  pOut   Output buffer
 *
 * \return true if the kernel succeeded
 */
static bool SwAsrc_runSsrc(SwAsrc_SsrcStage *pSsrc, float *pOut)
{
    AUDIOLIB_STATUS st = AUDIOLIB_ssrc_exec(pSsrc->handle, pSsrc->pRing, NULL, pSsrc->pCoeffs, pOut);

    pSsrc->wrIdx     = (pSsrc->wrIdx + pSsrc->chunkElems) & (pSsrc->ringElems - 1U);
    pSsrc->fillElems = 0U;
    return (st == AUDIOLIB_SUCCESS);
}

/* ========================================================================== */
/*                         Processing steps                                   */
/* ========================================================================== */

/**
 * \brief  Takes one input chunk (ssrcInFrames) from the RX FIFO, converts Q31 to float, runs
 *         SSRC_in (if used) and appends the result (ssrcInOutFrames) to the ASRC input block.
 *         The caller has checked that the RX FIFO holds the chunk and the block has room.
 *
 * \param  pObj  Instance
 */
static void SwAsrc_runInputChunk(SwAsrc_Obj *pObj)
{
    const SwAsrc_ChainParams *p       = &pObj->params;
    const uint32_t            inBytes = p->ssrcInFrames * p->frameBytes;
    float                    *pDst    = &pObj->pAsrcIn[pObj->asrcInFill * p->numCh];
    void                     *pQ31;

    /* Q31 source: in place in the RX FIFO, or copied out when the chunk may straddle its end */
    if (p->zeroCopy)
    {
        pQ31 = SwAsrcFifo_getReadPtr(&pObj->rxFifo);
    }
    else
    {
        (void)SwAsrcFifo_read(&pObj->rxFifo, (uint8_t *)pObj->pRxWorkQ31, inBytes);
        pQ31 = pObj->pRxWorkQ31;
    }

    if (p->inStage)
    {
        SwAsrc_SsrcStage *pSsrc = &pObj->ssrcIn;

        /* The new chunk goes where the SSRC kernel reads it next */
        if (p->zeroCopy)
        {
            SwAsrc_convertFormat(pObj, pObj->q2fHandle, pQ31, &pSsrc->pRing[pSsrc->wrIdx]);
            SwAsrcFifo_consume(&pObj->rxFifo, inBytes);
        }
        else
        {
            SwAsrc_convertFormat(pObj, pObj->q2fHandle, pQ31, pObj->pRingWork);
            SwAsrc_writeRing(pSsrc, pObj->pRingWork, pSsrc->chunkElems);
        }

        if (!SwAsrc_runSsrc(pSsrc, pDst))
        {
            /* Keep the timeline intact with a chunk of silence */
            SwAsrc_incrementStat(&pObj->stats.asrcErrors);
            memset(pDst, 0, p->ssrcInOutFrames * p->frameBytes);
        }
    }
    else
    {
        /* No SSRC_in: one chunk is a whole ASRC block, converted straight into pAsrcIn */
        SwAsrc_convertFormat(pObj, pObj->q2fHandle, pQ31, pDst);
        if (p->zeroCopy)
        {
            SwAsrcFifo_consume(&pObj->rxFifo, inBytes);
        }
    }

    pObj->asrcInFill += p->ssrcInOutFrames;
}

/**
 * \brief  Step 1, SSRC_in stage: fills the ASRC input block (blockSize frames) from the RX
 *         FIFO, one input chunk at a time (Q31 to float, then SSRC_in if the rate needs it):
 *         1 chunk with SSRC_in up or off, 2 or 4 with SSRC_in down. Without SSRC_in the stage
 *         only converts Q31 to float. A partly filled block is kept for the next call.
 *
 * \param  pObj  Instance
 *
 * \return true if the block is full
 */
static bool SwAsrc_runSsrcInStage(SwAsrc_Obj *pObj)
{
    const SwAsrc_ChainParams *p       = &pObj->params;
    const uint32_t            inBytes = p->ssrcInFrames * p->frameBytes;

    while (pObj->asrcInFill < p->blockSize)
    {
        if (SwAsrcFifo_getFill(&pObj->rxFifo) < inBytes)
        {
            /* Not enough input yet */
            return false;
        }
        SwAsrc_runInputChunk(pObj);
    }
    return true;
}

/**
 * \brief  Step 2: checks that the TX FIFO has room for the whole output of one ASRC block
 *         after the SSRC_out stage, so steps 3 and 4 never have to drop audio.
 *
 * \param  pObj  Instance
 *
 * \return true if there is room
 */
static bool SwAsrc_canRunSsrcOutStage(const SwAsrc_Obj *pObj)
{
    const SwAsrc_ChainParams *p = &pObj->params;
    uint32_t                  needBytes;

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
    return (SwAsrcFifo_getFree(&pObj->txFifo) >= needBytes);
}

/**
 * \brief  Step 3: runs the ASRC on the full input block at the latest ratio from
 *         SwAsrc_control() and empties the input block. The output length varies with the
 *         ratio.
 *
 * \param  pObj  Instance
 *
 * \return Number of frames in pAsrcOut
 */
static uint32_t SwAsrc_runAsrc(SwAsrc_Obj *pObj)
{
    const SwAsrc_ChainParams *p = &pObj->params;
    AUDIOLIB_STATUS           st;
    uint32_t                  outFrames;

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
        SwAsrc_incrementStat(&pObj->stats.asrcErrors);
        /* Keep the timeline intact with one block of silence */
        outFrames = p->nominalOutFrames;
        memset(pObj->pAsrcOut, 0, outFrames * p->frameBytes);
    }
    pObj->asrcInFill = 0U;

    return outFrames;
}

/**
 * \brief  Feeds the ASRC output to SSRC_out. For every complete chunk it runs SSRC_out and float
 *         to Q31 into the TX FIFO; the rest (less than one chunk) stays in the ring for the next
 *         ASRC block. The caller has checked that the TX FIFO has room for all complete chunks.
 *
 * \param  pObj    Instance
 * \param  pSrc    ASRC output
 * \param  frames  Number of frames
 */
static void SwAsrc_pushSsrcOut(SwAsrc_Obj *pObj, const float *pSrc, uint32_t frames)
{
    const SwAsrc_ChainParams *p        = &pObj->params;
    const uint32_t            outBytes = p->ssrcOutOutFrames * p->frameBytes;
    SwAsrc_SsrcStage         *pSsrc    = &pObj->ssrcOut;
    uint32_t                  elems    = frames * p->numCh;
    uint32_t                  take;

    while (elems != 0U)
    {
        take = pSsrc->chunkElems - pSsrc->fillElems;
        if (take > elems)
        {
            take = elems;
        }
        SwAsrc_writeRing(pSsrc, pSrc, take);
        pSrc  += take;
        elems -= take;

        if (pSsrc->fillElems == pSsrc->chunkElems)
        {
            if (!SwAsrc_runSsrc(pSsrc, pSsrc->pOut))
            {
                SwAsrc_incrementStat(&pObj->stats.asrcErrors);
                memset(pSsrc->pOut, 0, outBytes);
            }

            /* float -> Q31 straight into the TX FIFO when the block cannot straddle its end */
            if (p->zeroCopy)
            {
                SwAsrc_convertFormat(pObj, pObj->f2qHandle, pSsrc->pOut, SwAsrcFifo_getWritePtr(&pObj->txFifo));
                SwAsrcFifo_commit(&pObj->txFifo, outBytes);
            }
            else
            {
                SwAsrc_convertFormat(pObj, pObj->f2qHandle, pSsrc->pOut, pObj->pTxWorkQ31);
                (void)SwAsrcFifo_write(&pObj->txFifo, (const uint8_t *)pObj->pTxWorkQ31, outBytes);
            }
        }
    }
}

/**
 * \brief  Step 4, SSRC_out stage: writes the ASRC output to the TX FIFO, through SSRC_out if
 *         the rate needs it, then float to Q31. Without SSRC_out the stage only converts float
 *         to Q31.
 *
 * \param  pObj    Instance
 * \param  frames  Number of frames in pAsrcOut
 */
static void SwAsrc_runSsrcOutStage(SwAsrc_Obj *pObj, uint32_t frames)
{
    const SwAsrc_ChainParams *p = &pObj->params;

    if (p->outStage)
    {
        SwAsrc_pushSsrcOut(pObj, pObj->pAsrcOut, frames);
    }
    else
    {
        /* Fixed size kernel: converts the worst case length, only 'frames' are queued */
        SwAsrc_convertFormat(pObj, pObj->f2qHandle, pObj->pAsrcOut, pObj->pTxWorkQ31);
        if (!SwAsrcFifo_write(&pObj->txFifo, (const uint8_t *)pObj->pTxWorkQ31, frames * p->frameBytes))
        {
            SwAsrc_incrementStat(&pObj->stats.txOverflows);
        }
    }
}

/**
 * \brief  Step 5: samples the buffered audio for the level correction in SwAsrc_control() and
 *         updates the block statistics.
 *
 * \param  pObj  Instance
 */
static void SwAsrc_sampleLevel(SwAsrc_Obj *pObj)
{
    const SwAsrc_ChainParams *p = &pObj->params;
    uint32_t                  txFill, rxFill;
    float                     level;
    uintptr_t                 key;

    /* Buffered audio of the whole chain in anchor_out frames, sampled at the same
     * point of every block cycle so the block sawtooth largely cancels:
     * TX FIFO + SSRC_out leftover (anchor_out) + RX FIFO + ASRC input (anchor_in, x ratio).
     * The ASRC input block was just emptied by step 3, so its term is 0 at this point. */
    txFill = SwAsrcFifo_getFill(&pObj->txFifo);
    rxFill = SwAsrcFifo_getFill(&pObj->rxFifo);
    level  = ((float)txFill / (float)p->frameBytes) * (float)p->txToAnchor;
    if (p->outStage)
    {
        level += (float)(pObj->ssrcOut.fillElems / p->numCh);
    }
    level += ((((float)rxFill / (float)p->frameBytes) * (float)p->rxToAnchor) + (float)pObj->asrcInFill) * (float)pObj->ratio;

    key = HwiP_disable();
    if (txFill > pObj->stats.txFillMaxBytes)
    {
        pObj->stats.txFillMaxBytes = txFill;
    }
    pObj->stats.blocksProcessed++;
    pObj->levelSum += level;
    pObj->levelCount++;
    HwiP_restore(key);
}

/* ========================================================================== */
/*                         API: setup                                         */
/* ========================================================================== */

/**
 * \brief  Sets a configuration to the default values.
 *         Public API, documented in swasrc.h.
 */
void SwAsrc_defaultConfig(SwAsrc_Config *pCfg)
{
    if (pCfg != NULL)
    {
        memset(pCfg, 0, sizeof(*pCfg));
        pCfg->ctrlPeriodSec = SWASRC_CTRL_PERIOD_DEFAULT_SEC;
        pCfg->blockSize     = SWASRC_BLOCK_SIZE_DEFAULT;
        pCfg->maxTrimPpm    = SWASRC_DEFAULT_TRIM_PPM;
    }
}

/**
 * \brief  Returns the memory size and alignment an instance needs for a configuration.
 *         Public API, documented in swasrc.h.
 */
SwAsrc_Status SwAsrc_getMemSize(const SwAsrc_Config *pCfg, uint32_t *pBytes, uint32_t *pAlign)
{
    SwAsrc_Config      eff;
    SwAsrc_ChainParams params;
    SwAsrc_MemMap      memMap;
    SwAsrc_MemCursor   cursor = {0U, 0U, 1U};
    SwAsrc_Status      st;

    if ((pBytes == NULL) || (pAlign == NULL))
    {
        return SWASRC_E_PARAM;
    }
    st = SwAsrc_computeChainParams(pCfg, &eff, &params);
    if (st == SWASRC_OK)
    {
        st = SwAsrc_mapMemory(&params, &cursor, &memMap);
    }
    *pBytes = (st == SWASRC_OK) ? cursor.offset : 0U;
    *pAlign = (st == SWASRC_OK) ? cursor.maxAlign : 0U;
    return st;
}

/**
 * \brief  Creates an instance in the caller's memory block.
 *         Public API, documented in swasrc.h.
 */
SwAsrc_Status SwAsrc_create(SwAsrc_Handle *pHandle, const SwAsrc_Config *pCfg, void *pMem, uint32_t memBytes)
{
    SwAsrc_Config      eff;
    SwAsrc_ChainParams params;
    SwAsrc_MemMap      memMap;
    SwAsrc_MemCursor   cursor = {0U, 0U, 1U};
    SwAsrc_Obj        *pObj;
    SwAsrc_Status      st;

    if ((pHandle == NULL) || (pMem == NULL))
    {
        return SWASRC_E_PARAM;
    }
    *pHandle = NULL;

    /* Compute the chain parameters, then measure: the same memory map run on a block aligned to the largest
     * alignment gives the same offsets, so the measured size is exact */
    st = SwAsrc_computeChainParams(pCfg, &eff, &params);
    if (st == SWASRC_OK)
    {
        st = SwAsrc_mapMemory(&params, &cursor, &memMap);
    }
    if (st != SWASRC_OK)
    {
        return st;
    }
    if ((memBytes < cursor.offset) || (((uintptr_t)pMem % cursor.maxAlign) != 0U))
    {
        return SWASRC_E_MEM;
    }

    memset(pMem, 0, cursor.offset);
    cursor.base   = (uintptr_t)pMem;
    cursor.offset = 0U;
    (void)SwAsrc_mapMemory(&params, &cursor, &memMap);

    pObj           = memMap.pObj;
    pObj->cfg      = eff;
    pObj->params   = params;
    pObj->memBytes = cursor.offset;
    pObj->ratio    = params.nominalRatio;

    SwAsrcFifo_init(&pObj->rxFifo, memMap.pRxFifo, params.rxFifoBytes);
    SwAsrcFifo_init(&pObj->txFifo, memMap.pTxFifo, params.txFifoBytes);

    pObj->pRxWorkQ31 = memMap.pRxWorkQ31;
    pObj->pRingWork  = memMap.pRingWork;
    pObj->pTxWorkQ31 = memMap.pTxWorkQ31;

    /* ASRC */
    st = SwAsrc_initAsrc(pObj, &memMap);

    /* SSRC stages. SSRC_in writes into the ASRC input block, SSRC_out into its own block. */
    if ((st == SWASRC_OK) && params.inStage)
    {
        st = SwAsrc_initSsrc(&params, &pObj->ssrcIn, &memMap.ssrcIn, memMap.pSsrcInHandle,
                             memMap.pSsrcInRing, memMap.pSsrcInCoeffs, pObj->pAsrcIn);
    }
    if ((st == SWASRC_OK) && params.outStage)
    {
        st = SwAsrc_initSsrc(&params, &pObj->ssrcOut, &memMap.ssrcOut, memMap.pSsrcOutHandle,
                             memMap.pSsrcOutRing, memMap.pSsrcOutCoeffs, memMap.pSsrcOutBlock);
    }

    /* Q31 -> float: one input chunk. float -> Q31: one SSRC_out output
     * block, or without SSRC_out the worst case ASRC output. */
    pObj->q2fHandle = memMap.pQ2fHandle;
    pObj->f2qHandle = memMap.pF2qHandle;
    if (st == SWASRC_OK)
    {
        st = SwAsrc_initConversion(&params, &memMap, pObj->q2fHandle, AUDIOLIB_INT32, AUDIOLIB_FLOAT32,
                                   params.ssrcInFrames, memMap.pRxFifo,
                                   params.inStage ? (void *)memMap.pSsrcInRing : (void *)pObj->pAsrcIn);
    }
    if (st == SWASRC_OK)
    {
        st = SwAsrc_initConversion(&params, &memMap, pObj->f2qHandle, AUDIOLIB_FLOAT32, AUDIOLIB_INT32,
                                   params.outStage ? params.ssrcOutOutFrames : params.maxOutFrames,
                                   params.outStage ? (void *)memMap.pSsrcOutBlock : (void *)pObj->pAsrcOut,
                                   (params.zeroCopy && params.outStage) ? (void *)memMap.pTxFifo :
                                                                          (void *)pObj->pTxWorkQ31);
    }

    /* Ratio control */
    if ((st == SWASRC_OK) && (SwAsrc_initControl(pObj) != SystemP_SUCCESS))
    {
        st = SWASRC_E_KERNEL;
    }

    if (st == SWASRC_OK)
    {
        pObj->stats.txFillMinBytes = params.txFifoBytes;
        *pHandle = pObj;
    }
    return st;
}

/**
 * \brief  Stops an instance. No memory is freed: the block belongs to the caller.
 *         Public API, documented in swasrc.h.
 */
void SwAsrc_delete(SwAsrc_Handle handle)
{
    if (handle != NULL)
    {
        handle->running  = false;
        handle->txPrimed = false;
    }
}

/**
 * \brief  Empties the FIFOs and resets the kernels, keeping the learned ratio.
 *         Public API, documented in swasrc.h.
 */
void SwAsrc_reset(SwAsrc_Handle handle)
{
    SwAsrc_Obj *pObj = handle;

    if (pObj == NULL)
    {
        return;
    }

    pObj->txPrimed   = false;
    pObj->asrcInFill = 0U;
    SwAsrcFifo_init(&pObj->rxFifo, pObj->rxFifo.pBuf, pObj->rxFifo.sizeBytes);
    SwAsrcFifo_init(&pObj->txFifo, pObj->txFifo.pBuf, pObj->txFifo.sizeBytes);

    (void)AUDIOLIB_asrc_set(pObj->asrcHandle, AUDIOLIB_ASRC_MODE_RESET,
                            (double)pObj->params.anchorOut / (double)pObj->params.anchorIn,
                            pObj->pAsrcNonInterleaved, pObj->pAsrcIn);
    if (pObj->params.inStage)
    {
        pObj->ssrcIn.wrIdx     = 0U;
        pObj->ssrcIn.fillElems = 0U;
        (void)AUDIOLIB_ssrc_set(pObj->ssrcIn.handle, AUDIOLIB_SSRC_MODE_RESET, pObj->ssrcIn.pRing, NULL);
    }
    if (pObj->params.outStage)
    {
        pObj->ssrcOut.wrIdx     = 0U;
        pObj->ssrcOut.fillElems = 0U;
        (void)AUDIOLIB_ssrc_set(pObj->ssrcOut.handle, AUDIOLIB_SSRC_MODE_RESET, pObj->ssrcOut.pRing, NULL);
    }
}

/* ========================================================================== */
/*                         API: audio I/O and processing                      */
/* ========================================================================== */

/**
 * \brief  Queues one input DMA buffer (RX callback).
 *         Public API, documented in swasrc.h.
 */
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
        if (SwAsrcFifo_write(&pObj->rxFifo, (const uint8_t *)pIn, frames * pObj->params.frameBytes))
        {
            queued = frames;
        }
        else
        {
            SwAsrc_incrementStat(&pObj->stats.rxOverflows);
        }

        fill = SwAsrcFifo_getFill(&pObj->rxFifo);
        key  = HwiP_disable();
        if (fill > pObj->stats.rxFillMaxBytes)
        {
            pObj->stats.rxFillMaxBytes = fill;
        }
        HwiP_restore(key);
    }
    return queued;
}

/**
 * \brief  Fills one output DMA buffer (TX callback).
 *         Public API, documented in swasrc.h.
 */
void SwAsrc_readOutput(SwAsrc_Handle handle, int32_t *pOut, uint32_t frames)
{
    SwAsrc_Obj    *pObj   = handle;
    const uint32_t bytes  = frames * pObj->params.frameBytes;
    bool           played = false;
    uint32_t       fill;
    uintptr_t      key;

    pObj->outFrames += frames;

    if (pObj->running)
    {
        fill = SwAsrcFifo_getFill(&pObj->txFifo);

        if (!pObj->txPrimed && (fill >= (pObj->params.txPrimeFrames * pObj->params.frameBytes)))
        {
            pObj->txPrimed = true;
            SwAsrc_incrementStat(&pObj->stats.txPrimes);
        }

        if (pObj->txPrimed)
        {
            played = SwAsrcFifo_read(&pObj->txFifo, (uint8_t *)pOut, bytes);
            if (played)
            {
                fill = SwAsrcFifo_getFill(&pObj->txFifo);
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
                SwAsrc_incrementStat(&pObj->stats.txUnderruns);
            }
        }
    }

    if (!played)
    {
        memset(pOut, 0, bytes);
    }
}

/**
 * \brief  Runs the conversion on all audio available (processing task).
 *         Public API, documented in swasrc.h.
 */
uint32_t SwAsrc_process(SwAsrc_Handle handle)
{
    SwAsrc_Obj *pObj   = handle;
    uint32_t    blocks = 0U;
    uint32_t    outFrames;

    if (!pObj->running)
    {
        return 0U;
    }

    /* One ASRC block per pass, until the input runs out or the TX FIFO is full.
     * Whatever is left is picked up on the next call. */
    while (true)
    {
        /* 1. SSRC_in stage: RX FIFO -> Q31 to float -> SSRC_in (if used) -> ASRC input block */
        if (!SwAsrc_runSsrcInStage(pObj))
        {
            break;  /* not enough input yet */
        }

        /* 2. The TX FIFO must take the whole output of this block (after the SSRC_out stage) */
        if (!SwAsrc_canRunSsrcOutStage(pObj))
        {
            break;  /* retried on the next call */
        }

        /* 3. ASRC at the latest ratio from SwAsrc_control() */
        outFrames = SwAsrc_runAsrc(pObj);

        /* 4. SSRC_out stage: SSRC_out (if used) -> float to Q31 -> TX FIFO */
        SwAsrc_runSsrcOutStage(pObj, outFrames);

        /* 5. Buffer level sample for the level correction */
        SwAsrc_sampleLevel(pObj);

        blocks++;
    }

    return blocks;
}

/* ========================================================================== */
/*                         API: status                                        */
/* ========================================================================== */

/**
 * \brief  Copies the statistics.
 *         Public API, documented in swasrc.h.
 */
void SwAsrc_getStats(SwAsrc_Handle handle, SwAsrc_Stats *pStats, bool clearPeriod)
{
    SwAsrc_Obj *pObj = handle;
    uintptr_t   key;

    key     = HwiP_disable();
    *pStats = pObj->stats;
    if (clearPeriod)
    {
        pObj->stats.txFillMinBytes = pObj->params.txFifoBytes;
        pObj->stats.txFillMaxBytes = 0U;
        pObj->stats.rxFillMaxBytes = 0U;
    }
    pStats->running  = pObj->running;
    pStats->primed   = pObj->txPrimed;
    pStats->ratioPpm = (int32_t)(((pObj->ratio / pObj->params.nominalRatio) - 1.0) * SWASRC_PPM_SCALE);
    HwiP_restore(key);

    /* No playback during the period: report 0 instead of the "not seen" marker */
    if (pStats->txFillMinBytes == pObj->params.txFifoBytes)
    {
        pStats->txFillMinBytes = 0U;
    }
}

/**
 * \brief  Copies the chain parameters chosen for the configuration.
 *         Public API, documented in swasrc.h.
 */
void SwAsrc_getInfo(SwAsrc_Handle handle, SwAsrc_Info *pInfo)
{
    const SwAsrc_ChainParams *p = &handle->params;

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
