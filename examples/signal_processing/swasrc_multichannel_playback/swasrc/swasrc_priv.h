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
 * \file   swasrc_priv.h
 *
 * \brief  SWASRC internals shared by swasrc.c (conversion chain) and
 *         swasrc_ctrl.c (ratio control). Not for applications: include
 *         swasrc.h instead.
 */

#ifndef SWASRC_PRIV_H_
#define SWASRC_PRIV_H_

/* ========================================================================== */
/*                               Include Files                                */
/* ========================================================================== */

#include <string.h>
#include <kernel/dpl/HwiP.h>
#include <kernel/dpl/SystemP.h>
#include <signal_processing/calcratio/calcratio.h>
/* C7X selects the C7x members of the AUDIOLIB init structures (matTransHandle) */
#ifndef C7X
#define C7X
#endif
#include "AUDIOLIB_asrc.h"
#include "AUDIOLIB_ssrc.h"
#include "AUDIOLIB_typeConversion.h"
#include <dsplib.h>
#include "swasrc.h"
#include "swasrc_fifo.h"

/* ========================================================================== */
/*                             Macros & Typedefs                              */
/* ========================================================================== */

/* Fixed design parameters */

#define SWASRC_SAMPLE_BYTES             (4U)        /* Q31 on the wire, float32 inside           */
#define SWASRC_FRAME_MODULO             (4U)        /* ASRC frame modulo factor                  */
#define SWASRC_ASRC_MAX_MODULO          (32U)       /* AUDIOLIB_ASRC_MAX_MODULO_FACTOR (private) */
#define SWASRC_ASRC_DOUBLE_BUF          (2U)        /* ASRC non-interleaved buffer factor        */
#define SWASRC_SSRC_OUT_UP_FRAMES       (128U)      /* SSRC_out input frames per call, up        */
#define SWASRC_SSRC_OUT_DOWN_FRAMES     (64U)       /* SSRC_out input frames per call, down      */

/* Block size and control period defaults (SwAsrc_defaultConfig()) */
#define SWASRC_BLOCK_SIZE_DEFAULT       (256U)      /* ASRC input frames per block at anchor_in  */
#define SWASRC_BLOCK_SIZE_SMALL         (128U)      /* half the block latency, twice the call rate */
#define SWASRC_CTRL_PERIOD_DEFAULT_SEC  (0.1f)      /* SwAsrc_latch() / SwAsrc_control() period  */

/* Sample rate converter stages */
#define SWASRC_ANCHOR_32K               (32000U)    /* anchor rate of the 8 / 16 / 32 kHz family */
#define SWASRC_ANCHOR_44K1              (44100U)    /* anchor rate of the 44.1 kHz family        */
#define SWASRC_SSRC_MAX_FACTOR          (4U)        /* SSRC factor is 1, 2 or 4                  */

/* FIFO and prime level sizing */
#define SWASRC_TX_PRIME_BLOCKS          (2U)        /* default prime level in block periods      */
#define SWASRC_TX_FIFO_BLOCKS           (2U)        /* TX FIFO room above the prime level: level
                                                       jitter plus the block being written       */
#define SWASRC_RX_FIFO_STAGE_CALLS      (4U)        /* RX FIFO holds at least 4 stage A inputs   */
#define SWASRC_RX_FIFO_MIN_DIVISOR      (80U)       /* RX FIFO holds at least 1/80 s (12.5 ms)   */
#define SWASRC_FIFO_MIN_CHUNKS          (2U)        /* RX FIFO holds at least 2 DMA chunks       */

/* Buffer alignment in the instance memory block */
#define SWASRC_ALIGN_DEFAULT            (128U)      /* C7x L2 cache line                         */
#define SWASRC_ALIGN_ASRC_OUT           (512U)      /* ASRC output, as in the AUDIOLIB example   */
#define SWASRC_ALIGN_ASRC_WORK          (4096U)     /* ASRC non-interleaved work buffer, as in
                                                       the AUDIOLIB example                      */
#define SWASRC_ASRC_OUT_SPARE_BLOCKS    (2U)        /* ASRC output buffer spare, in blocks       */

/* Ratio control */
#define SWASRC_RATIO_TOLERANCE          (0.05)      /* reject measurements > 5 % off nominal     */
#define SWASRC_WARMUP_SEC               (2.0f)      /* ignore ratio measurements after clock start */
#define SWASRC_SETTLE_SEC               (1.0f)      /* level correction: wait after prime        */
#define SWASRC_SETPOINT_SEC             (1.0f)      /* level correction: setpoint averaging time */
#define SWASRC_LEVEL_KP                 (1.0f)      /* level correction gain, ppm per frame (time constant 1 / (anchor_out * 1e-6 * Kp), 21 s at 48 kHz) */
#define SWASRC_DEFAULT_TRIM_PPM         (500.0f)    /* level correction clamp                    */
#define SWASRC_PPM_SCALE                (1.0e6)     /* parts per million in one                  */

/**
 * \brief Chain parameters: everything derived from SwAsrc_Config, computed
 *        once by SwAsrc_computeChainParams()
 */
typedef struct
{
    uint32_t inRate, outRate, numCh, frameBytes;
    uint32_t anchorIn, anchorOut;

    uint32_t inFactor;  bool inUp;  bool inStage;       /* SSRC_in  */
    uint32_t outFactor; bool outUp; bool outStage;      /* SSRC_out */

    uint32_t blockSize;             /* ASRC input frames per block (anchor_in)        */
    uint32_t ssrcInFrames;          /* input frames per stage A call                  */
    uint32_t ssrcInOutFrames;       /* anchor_in frames per stage A call              */
    uint32_t ssrcOutInFrames;       /* anchor_out frames per SSRC_out call            */
    uint32_t ssrcOutOutFrames;      /* output frames per SSRC_out call                */
    uint32_t nominalOutFrames;      /* ASRC output per block, nominal (rounded up)    */
    uint32_t maxOutFrames;          /* ASRC output per block, worst case              */
    uint32_t txPeriodFrames;        /* output frames per block period                 */
    uint32_t txBlockFrames;         /* largest TX FIFO write of one stage B call      */
    uint32_t txPrimeFrames;         /* output prime level in frames                   */

    uint32_t rxFifoBytes, txFifoBytes;     /* FIFO sizes, powers of two          */

    bool     zeroCopy;              /* power of two channels: blocks never straddle a FIFO / ring end */

    double   rxToAnchor, txToAnchor;        /* side frames -> anchor frames (double: they scale the CalcRatio counts) */
    float    hwAnchorIn, hwAnchorOut;       /* hardware rates in the anchor domain    */
    double   nominalRatio;          /* ASRC ratio from the hardware rates             */

    uint32_t filterIdx;             /* ASRC prototype filter table                    */
    int8_t   funcStyle;             /* AUDIOLIB_FUNCTION_OPTIMIZED / _NATC            */

    float    tickSec;               /* control period in seconds                      */
    uint32_t warmupTicks, settleTicks, setpointTicks;  /* control timing in periods */
    float    maxTrimPpm;            /* level correction clamp                         */
} SwAsrc_ChainParams;

/**
 * \brief One SSRC stage. The kernel reads one chunk of chunkElems floats at wrIdx in
 * its circular input buffer per call. Input is written there first; fillElems
 * counts what is already in place for the next call. SSRC_out uses this to hold
 * the ASRC output left over between blocks (less than one chunk) in the ring
 * itself, so no extra buffer or copy is needed.
 */
typedef struct
{
    AUDIOLIB_kernelHandle handle;
    float                *pRing;        /* circular input buffer                         */
    uint32_t              ringElems;    /* floats in one ring, power of two              */
    uint32_t              wrIdx;        /* start of the next chunk in the ring, floats   */
    uint32_t              chunkElems;   /* floats per kernel call                        */
    uint32_t              fillElems;    /* floats of the next chunk already in the ring  */
    float                *pOut;         /* output block (SSRC_out; SSRC_in writes into pAsrcIn) */
    float                *pCoeffs;      /* filter coefficients                           */
} SwAsrc_SsrcStage;

/** \brief State of the level correction */
typedef enum
{
    SWASRC_LEVEL_IDLE = 0,  /* muted / not primed: hold the learned trim */
    SWASRC_LEVEL_SETTLE,    /* just primed: let the FIFOs settle         */
    SWASRC_LEVEL_CAPTURE,   /* averaging the level into the setpoint     */
    SWASRC_LEVEL_LOCKED     /* correction active                         */
} SwAsrc_LevelState;

/** \brief SWASRC instance, placed in the caller's memory block by SwAsrc_create() */
typedef struct SwAsrc_Obj_s
{
    SwAsrc_Config             cfg;            /* configuration with defaults filled in */
    SwAsrc_ChainParams        params;         /* derived chain parameters             */
    uint32_t                  memBytes;       /* memory used in the caller's block    */

    /* FIFOs between the audio ISRs and the processing task: RX Q31 @ fin, TX Q31 @ fout */
    SwAsrcFifo_Obj            rxFifo, txFifo;

    /* ASRC */
    AUDIOLIB_kernelHandle     asrcHandle;
    DSPLIB_kernelHandle       matTransHandle;
    AUDIOLIB_asrc_ExecInArgs  asrcInArgs;
    AUDIOLIB_asrc_ExecOutArgs asrcOutArgs;
    float                    *pAsrcIn, *pAsrcOut, *pAsrcNonInterleaved, *pAsrcFilterRem, *pAsrcCoeffs;
    uint32_t                  asrcInFill;     /* frames in pAsrcIn, stage A fills it to blockSize */

    /* SSRC stages */
    SwAsrc_SsrcStage          ssrcIn, ssrcOut;

    /* Q31 <-> float */
    AUDIOLIB_kernelHandle     q2fHandle, f2qHandle;

    /* Work buffers (only allocated where a block cannot be processed in place) */
    int32_t                  *pRxWorkQ31;     /* stage A input, channel count not a power of two */
    float                    *pRingWork;      /* stage A float block before the ring, idem       */
    int32_t                  *pTxWorkQ31;     /* float -> Q31 output when not converted in place */

    /* Chain state */
    volatile bool             running;        /* both clocks seen, set by SwAsrc_control()    */
    volatile bool             txPrimed;       /* output playing, owned by SwAsrc_readOutput() */
    volatile double           ratio;          /* ASRC ratio, control -> process (64-bit store is atomic on C7x) */

    /* Rate measurement: free running frame counters and their latched copies */
    volatile uint32_t         inFrames, outFrames;
    volatile uint32_t         inLatched, outLatched;
    uint32_t                  inPrev, outPrev;

    /* Ratio control */
    CalcRatio_t               calcRatio;
    double                    baseRatio;      /* CalcRatio feed-forward estimate              */
    uint32_t                  clkOkTicks;     /* control periods with both clocks running     */

    /* Level correction: samples summed by SwAsrc_process(), consumed by SwAsrc_control() */
    float                     levelSum;
    uint32_t                  levelCount;
    SwAsrc_LevelState         levelState;
    uint32_t                  levelTicks, levelLastPrimes, captureCount;
    float                     setpoint, captureSum, corrPpm;

    SwAsrc_Stats              stats;
} SwAsrc_Obj;

/* ========================================================================== */
/*                           Function Declarations                            */
/* ========================================================================== */

/**
 * \brief  Initializes the ratio control (swasrc_ctrl.c). Called by SwAsrc_create().
 *
 * \param  pObj  Instance
 *
 * \return SystemP_SUCCESS, or the CalcRatio error
 */
int32_t SwAsrc_initControl(SwAsrc_Obj *pObj);

/* ========================================================================== */
/*                        Static Function Definitions                         */
/* ========================================================================== */

/**
 * \brief  Increments a statistics counter with interrupts disabled, because the
 *         McASP callbacks update the same counters.
 *
 * \param  pCounter  Counter in SwAsrc_Stats
 */
static inline void SwAsrc_incrementStat(volatile uint32_t *pCounter)
{
    uintptr_t key = HwiP_disable();

    (*pCounter)++;
    HwiP_restore(key);
}

#endif /* SWASRC_PRIV_H_ */
