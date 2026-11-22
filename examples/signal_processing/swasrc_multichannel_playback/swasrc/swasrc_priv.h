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
 * SWASRC internals shared by swasrc.c (chain) and swasrc_ctrl.c (ratio control).
 * Not for applications, include swasrc.h instead.
 */

#ifndef SWASRC_PRIV_H_
#define SWASRC_PRIV_H_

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

/* ========================================================================== */
/*                         Fixed design parameters                            */
/* ========================================================================== */

#define SWASRC_SAMPLE_BYTES             (4U)        /* Q31 on the wire, float32 inside           */
#define SWASRC_FRAME_MODULO             (4U)        /* ASRC frame modulo factor                  */
#define SWASRC_ASRC_MAX_MODULO          (32U)       /* AUDIOLIB_ASRC_MAX_MODULO_FACTOR (private) */
#define SWASRC_ASRC_DOUBLE_BUF          (2U)        /* ASRC non-interleaved buffer factor        */
#define SWASRC_SSRC_OUT_UP_FRAMES       (128U)      /* SSRC_out input frames per call, up        */
#define SWASRC_SSRC_OUT_DOWN_FRAMES     (64U)       /* SSRC_out input frames per call, down      */

/* Ratio control */
#define SWASRC_RATIO_TOLERANCE          (0.05)      /* reject measurements > 5 % off nominal     */
#define SWASRC_WARMUP_SEC               (2.0)       /* ignore ratio measurements after clock start */
#define SWASRC_SETTLE_SEC               (1.0)       /* level correction: wait after prime        */
#define SWASRC_SETPOINT_SEC             (1.0)       /* level correction: setpoint averaging time */
#define SWASRC_LEVEL_KP                 (1.0)       /* level correction gain, ppm per frame (time constant 1 / (anchor_out * 1e-6 * Kp), 21 s at 48 kHz) */
#define SWASRC_DEFAULT_TRIM_PPM         (500.0f)    /* level correction clamp                    */

/* ========================================================================== */
/*                         SPSC byte FIFO                                     */
/* ========================================================================== */

/*
 * Single-producer / single-consumer FIFO. The producer only advances wrBytes,
 * the consumer only advances rdBytes (free running, wrap at 2^32). Payload
 * copies run with interrupts enabled, only the index publish is a critical
 * section, which is also a compiler barrier between copy and publish.
 */
typedef struct
{
    uint8_t          *pBuf;
    uint32_t          sizeBytes;    /* power of two */
    volatile uint32_t wrBytes;
    volatile uint32_t rdBytes;
} SwAsrc_Fifo;

static inline uint32_t swasrc_fifoFill(const SwAsrc_Fifo *pFifo)
{
    return pFifo->wrBytes - pFifo->rdBytes;
}

static inline uint32_t swasrc_fifoFree(const SwAsrc_Fifo *pFifo)
{
    return pFifo->sizeBytes - swasrc_fifoFill(pFifo);
}

static inline void swasrc_publish(volatile uint32_t *pIndex, uint32_t value)
{
    uintptr_t key = HwiP_disable();
    *pIndex = value;
    HwiP_restore(key);
}

static inline void swasrc_statInc(volatile uint32_t *pCounter)
{
    uintptr_t key = HwiP_disable();
    (*pCounter)++;
    HwiP_restore(key);
}

/* ========================================================================== */
/*                         Conversion plan                                    */
/* ========================================================================== */

/* Everything derived from SwAsrc_Config, computed once by swasrc_plan() */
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
    uint32_t txPrimeFrames;

    uint32_t rxFifoBytes, txFifoBytes;

    bool     zeroCopy;              /* power of two channels: blocks never straddle a FIFO / ring end */

    double   rxToAnchor, txToAnchor;        /* side frames -> anchor frames           */
    double   hwAnchorIn, hwAnchorOut;       /* hardware rates in the anchor domain    */
    double   nominalRatio;

    uint32_t filterIdx;             /* ASRC prototype filter table                    */
    int8_t   funcStyle;             /* AUDIOLIB_FUNCTION_OPTIMIZED / _NATC            */

    double   tickSec;
    uint32_t warmupTicks, settleTicks, setpointTicks;
    double   maxTrimPpm;
} SwAsrc_Plan;

/* ========================================================================== */
/*                         Instance                                           */
/* ========================================================================== */

/*
 * One SSRC stage. The kernel reads one chunk of chunkElems floats at wrIdx in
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
} SwAsrc_Ssrc;

typedef enum
{
    SWASRC_LEVEL_IDLE = 0,  /* muted / not primed: hold the learned trim */
    SWASRC_LEVEL_SETTLE,    /* just primed: let the FIFOs settle         */
    SWASRC_LEVEL_CAPTURE,   /* averaging the level into the setpoint     */
    SWASRC_LEVEL_LOCKED     /* correction active                         */
} SwAsrc_LevelState;

typedef struct SwAsrc_Obj_s
{
    SwAsrc_Config   cfg;
    SwAsrc_Plan     plan;
    uint32_t        memBytes;

    /* FIFOs between the audio ISRs and the processing task: RX Q31 @ fin, TX Q31 @ fout */
    SwAsrc_Fifo     rxFifo, txFifo;

    /* ASRC */
    AUDIOLIB_kernelHandle     asrcHandle;
    DSPLIB_kernelHandle       matTransHandle;
    AUDIOLIB_asrc_ExecInArgs  asrcInArgs;
    AUDIOLIB_asrc_ExecOutArgs asrcOutArgs;
    float                    *pAsrcIn, *pAsrcOut, *pAsrcNonInterleaved, *pAsrcFilterRem, *pAsrcCoeffs;
    uint32_t                  asrcInFill;   /* frames in pAsrcIn, stage A fills it to blockSize */

    /* SSRC stages */
    SwAsrc_Ssrc     ssrcIn, ssrcOut;

    /* Q31 <-> float */
    AUDIOLIB_kernelHandle q2fHandle, f2qHandle;

    /* Work buffers (only allocated where a block cannot be processed in place) */
    int32_t        *pRxWorkQ31;     /* stage A input, channel count not a power of two  */
    float          *pRingWork;      /* stage A float block before the ring, idem   */
    int32_t        *pTxWorkQ31;     /* float -> Q31 output when not converted in place */

    /* Chain state */
    volatile bool   running;        /* both clocks seen, set by SwAsrc_control()   */
    volatile bool   txPrimed;       /* output playing, owned by SwAsrc_readOutput() */
    volatile double ratio;          /* ASRC ratio, control -> process (64-bit store is atomic on C7x) */

    /* Rate measurement: free running frame counters and their latched copies */
    volatile uint32_t inFrames, outFrames;
    volatile uint32_t inLatched, outLatched;
    uint32_t          inPrev, outPrev;

    /* Ratio control */
    CalcRatio_t     calcRatio;
    double          baseRatio;      /* CalcRatio feed-forward estimate             */
    uint32_t        clkOkTicks;

    /* Level correction: samples summed by process(), consumed by control() */
    double          levelSum;
    uint32_t        levelCount;
    SwAsrc_LevelState levelState;
    uint32_t        levelTicks, levelLastPrimes, captureCount;
    double          setpoint, captureSum, corrPpm;

    SwAsrc_Stats    stats;
} SwAsrc_Obj;

/* ========================================================================== */
/*                         Internal functions                                 */
/* ========================================================================== */

/* swasrc_ctrl.c */
int32_t swasrc_ctrlInit(SwAsrc_Obj *pObj);

#endif /* SWASRC_PRIV_H_ */
