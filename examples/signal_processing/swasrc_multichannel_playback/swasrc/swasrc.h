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
 * \file swasrc.h
 *
 * \brief SWASRC: multichannel software asynchronous sample rate converter for C7x.
 *
 * Converts interleaved Q31 audio between any two of the 15 standard rates
 * (8 kHz .. 192 kHz) while tracking the drift between two independent audio
 * clocks. This is the only header an application includes.
 *
 * Processing chain (stages that are not needed are skipped):
 *
 *   fin --[SSRC_in x2/x4]--> anchor_in --[ASRC]--> anchor_out --[SSRC_out x2/x4]--> fout
 *
 *   anchor = 32 / 44.1 / 48 kHz, the base rate of the family a rate belongs to.
 *   SSRC   = fixed integer ratio (AUDIOLIB_ssrc), ASRC = variable ratio (AUDIOLIB_asrc).
 *
 * Integration, five calls:
 *
 *   setup        : SwAsrc_defaultConfig(), SwAsrc_getMemSize(), SwAsrc_create()
 *   input  cb    : SwAsrc_writeInput()    (for example McASP RX DMA callback)
 *   output cb    : SwAsrc_readOutput()    (for example McASP TX DMA callback)
 *   one task     : SwAsrc_process()       (wake it after every SwAsrc_writeInput())
 *   periodic     : SwAsrc_latch() from a timer ISR, then SwAsrc_control() from a low priority task
 *
 * Calling rules (single producer / single consumer, no locks needed by the caller):
 *
 *   | Function             | Context     | Rule                                          |
 *   |----------------------|-------------|-----------------------------------------------|
 *   | SwAsrc_writeInput    | ISR or task | one caller only                               |
 *   | SwAsrc_readOutput    | ISR or task | one caller only                               |
 *   | SwAsrc_process       | task        | one task only, higher priority than control   |
 *   | SwAsrc_latch         | timer ISR   | fixed period = SwAsrc_Config::ctrlPeriodSec   |
 *   | SwAsrc_control       | task        | after each latch, may run late                |
 *   | SwAsrc_getStats/Info | any         | consistent snapshot                           |
 *   | create/delete/reset  | task        | only while the calls above are stopped        |
 *
 * The module does not use any OS service, driver or heap. It needs AUDIOLIB
 * (asrc, ssrc, typeConversion), DSPLIB (matTrans), CalcRatio and HwiP (short
 * critical sections only).
 */

#ifndef SWASRC_H_
#define SWASRC_H_

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ========================================================================== */
/*                                Constants                                   */
/* ========================================================================== */

/** \brief Maximum interleaved channels per instance */
#define SWASRC_MAX_CHANNELS         (8U)

/** \brief Worst case alignment of the instance memory block. SwAsrc_getMemSize()
 *         returns the alignment the given configuration actually needs. */
#define SWASRC_MEM_ALIGN_MAX        (32768U)

/** \brief Status codes */
typedef enum
{
    SWASRC_OK = 0,          /**< Success                                         */
    SWASRC_E_PARAM,         /**< Invalid configuration value or NULL pointer     */
    SWASRC_E_RATE,          /**< Rate not supported (see SwAsrc_Config::inRate)  */
    SWASRC_E_MEM,           /**< Memory block too small or wrongly aligned       */
    SWASRC_E_KERNEL         /**< AUDIOLIB / DSPLIB / CalcRatio initialization failed */
} SwAsrc_Status;

/** \brief AUDIOLIB kernel implementation, SwAsrc_Config::kernelImpl */
typedef enum
{
    SWASRC_KERNEL_OPTIMIZED = 0,    /**< Optimized C7x kernels (default). Use this for real-time audio. */
    SWASRC_KERNEL_NATC              /**< Natural C reference kernels: debugging and result checking
                                         only, far too slow for real-time audio                      */
} SwAsrc_KernelImpl;

/** \brief Opaque instance handle. The instance lives inside the caller's memory block. */
typedef struct SwAsrc_Obj_s *SwAsrc_Handle;

/* ========================================================================== */
/*                              Configuration                                 */
/* ========================================================================== */

/**
 * \brief Instance configuration. Start from SwAsrc_defaultConfig(), then set
 *        the required fields.
 */
typedef struct
{
    /* ---- Required ------------------------------------------------------- */

    /** Nominal input / output rate in Hz. Allowed: 8000 11025 12000 16000 22050
     *  24000 32000 44100 48000 64000 88200 96000 128000 176400 192000 */
    uint32_t inRate;
    uint32_t outRate;

    /** Interleaved channels, 1 .. SWASRC_MAX_CHANNELS, same for input and output */
    uint32_t numChannels;

    /** Largest frame count passed to one SwAsrc_writeInput() / SwAsrc_readOutput()
     *  call, for example one DMA buffer. Used to size the FIFOs. */
    uint32_t inChunkFrames;
    uint32_t outChunkFrames;

    /** Period of SwAsrc_latch() in seconds, for example 0.1 */
    float    ctrlPeriodSec;

    /* ---- Optional, 0 selects the default -------------------------------- */

    /** Real frame-sync rate of the input / output clock in Hz when it is not
     *  exactly the nominal rate (for example 16276 Hz from a 25 MHz clock). The ratio
     *  estimate starts here. Default: the nominal rate. */
    float    hwInRate;
    float    hwOutRate;

    /** ASRC block in frames at the anchor input rate: 128 or 256 (default 256).
     *  128 halves the block latency and doubles the kernel call rate. */
    uint32_t blockSize;

    /** Output frames buffered before playback starts (latency / safety margin).
     *  Default: two block periods plus one SSRC_out chunk. */
    uint32_t txPrimeFrames;

    /** Clamp of the level correction on top of CalcRatio, in ppm (default 500).
     *  It only limits how far the buffer level can pull the ratio; the clock
     *  drift itself is tracked by CalcRatio. */
    float    maxTrimPpm;

    /** AUDIOLIB kernel implementation for ASRC, SSRC and type conversion
     *  (default SWASRC_KERNEL_OPTIMIZED) */
    SwAsrc_KernelImpl kernelImpl;
} SwAsrc_Config;

/* ========================================================================== */
/*                          Status and information                            */
/* ========================================================================== */

/** \brief Runtime statistics. Counters run from create; the period fields are
 *         cleared by SwAsrc_getStats(..., true). "rx" = input side, "tx" = output side. */
typedef struct
{
    uint32_t blocksProcessed;   /**< ASRC blocks executed                                  */
    uint32_t rxOverflows;       /**< Input chunks dropped, input FIFO full                 */
    uint32_t txOverflows;       /**< Output blocks dropped, output FIFO full               */
    uint32_t txUnderruns;       /**< Output FIFO ran dry while playing (muted, re-prime)   */
    uint32_t txPrimes;          /**< Times output playback (re)started, 1 in normal operation */
    uint32_t asrcErrors;        /**< AUDIOLIB exec failures (ASRC, SSRC, type conversion)  */
    uint32_t ratioRejects;      /**< Ratio measurements rejected (> 5 % off nominal)       */

    uint32_t txFillMinBytes;    /**< Period: lowest output FIFO level while playing        */
    uint32_t txFillMaxBytes;    /**< Period: highest output FIFO level                     */
    uint32_t rxFillMaxBytes;    /**< Period: highest input FIFO level                      */

    int32_t  ratioPpm;          /**< Applied ASRC ratio vs nominal, ppm                    */
    int32_t  calcRatioPpm;      /**< CalcRatio estimate vs nominal, ppm (= clock drift)    */
    int32_t  levelFrames;       /**< Buffered audio of the chain, anchor_out frames        */
    int32_t  levelSetpoint;     /**< Level correction setpoint, anchor_out frames (0 = not locked) */
    int32_t  levelCorrPpm;      /**< Level correction currently applied, ppm               */

    bool     inClockOk;         /**< Input frames arrived during the last control period   */
    bool     outClockOk;        /**< Output frames were read during the last control period */
    bool     running;           /**< Both clocks seen, audio flows through the chain       */
    bool     primed;            /**< Output is playing (not muted)                         */
} SwAsrc_Stats;

/** \brief Chain parameters and memory chosen for the configuration */
typedef struct
{
    uint32_t    anchorIn;           /**< ASRC input rate, Hz                              */
    uint32_t    anchorOut;          /**< ASRC output rate, Hz                             */
    uint32_t    ssrcInFactor;       /**< 1 = stage off, 2 / 4                             */
    bool        ssrcInUp;           /**< true = upsampling                                */
    uint32_t    ssrcOutFactor;      /**< 1 = stage off, 2 / 4                             */
    bool        ssrcOutUp;          /**< true = upsampling                                */
    uint32_t    inBlockFrames;      /**< Input frames per processing block                */
    uint32_t    asrcInFrames;       /**< ASRC input frames per block (anchor_in)          */
    uint32_t    asrcOutFrames;      /**< Nominal ASRC output frames per block (anchor_out) */
    uint32_t    outBlockFrames;     /**< Output frames per SSRC_out call                  */
    uint32_t    rxFifoBytes;        /**< Input FIFO size                                  */
    uint32_t    txFifoBytes;        /**< Output FIFO size                                 */
    uint32_t    txPrimeBytes;       /**< Output prime level                               */
    uint32_t    memBytes;           /**< Total instance memory                            */
    double      nominalRatio;       /**< ASRC ratio expected from the hardware rates      */
    bool        zeroCopy;           /**< Q31 conversion reads / writes the FIFOs in place */
    const char *asrcFilterName;     /**< ASRC prototype filter in use                     */
    SwAsrc_KernelImpl kernelImpl;   /**< AUDIOLIB kernel implementation in use            */
} SwAsrc_Info;

/* ========================================================================== */
/*                                   API                                      */
/* ========================================================================== */

/** \brief Fills *pCfg with defaults. The required fields are set to 0. */
void SwAsrc_defaultConfig(SwAsrc_Config *pCfg);

/**
 * \brief Memory the configuration needs, as one block.
 *
 * Place the block in fast memory (C7x L2 SRAM). The block holds the instance,
 * all FIFOs, kernel buffers, filter coefficients and kernel handles.
 *
 * \param pCfg    configuration
 * \param pBytes  [out] block size in bytes
 * \param pAlign  [out] required alignment of the block (<= SWASRC_MEM_ALIGN_MAX)
 */
SwAsrc_Status SwAsrc_getMemSize(const SwAsrc_Config *pCfg, uint32_t *pBytes, uint32_t *pAlign);

/**
 * \brief Creates an instance inside the caller's memory block.
 *
 * Validates the configuration, plans the conversion chain and initializes all
 * kernels. The audio starts flowing once SwAsrc_control() has seen both clocks.
 * To change rate: SwAsrc_delete(), then SwAsrc_create() with the new config
 * (size the block once for the largest configuration).
 *
 * \param pHandle   [out] instance handle
 * \param pCfg      configuration
 * \param pMem      memory block, aligned as returned by SwAsrc_getMemSize()
 * \param memBytes  size of the block
 */
SwAsrc_Status SwAsrc_create(SwAsrc_Handle *pHandle, const SwAsrc_Config *pCfg, void *pMem, uint32_t memBytes);

/** \brief Stops the instance: SwAsrc_writeInput() / SwAsrc_readOutput() then only
 *         count frames and play silence. Nothing is freed (the module has no heap).
 *         Stop the audio callbacks first; after that the memory block belongs to
 *         the caller again. */
void SwAsrc_delete(SwAsrc_Handle handle);

/**
 * \brief Input side: queues 'frames' interleaved Q31 frames.
 *
 * Never blocks. The frames are counted for the rate measurement even when they
 * are dropped (input FIFO full) or the chain is not running yet.
 *
 * \return frames queued: 'frames', or 0 if dropped / not running yet
 */
uint32_t SwAsrc_writeInput(SwAsrc_Handle handle, const int32_t *pIn, uint32_t frames);

/**
 * \brief Output side: fills 'frames' interleaved Q31 frames.
 *
 * Never blocks. Writes silence until the output is primed and after an
 * underrun (mute, then re-prime).
 */
void SwAsrc_readOutput(SwAsrc_Handle handle, int32_t *pOut, uint32_t frames);

/**
 * \brief Runs the conversion chain on all queued input, as far as output room allows.
 *
 * Call from one task, every time after SwAsrc_writeInput() (for example post a
 * semaphore from the input callback).
 *
 * \return ASRC blocks processed
 */
uint32_t SwAsrc_process(SwAsrc_Handle handle);

/** \brief Latches the input / output frame counters at the same instant.
 *         Call from a periodic timer ISR every SwAsrc_Config::ctrlPeriodSec. */
void SwAsrc_latch(SwAsrc_Handle handle);

/** \brief Ratio control: CalcRatio, proportional level correction and clock supervision
 *         on the last latched counters. Call from a low priority task after each latch. */
void SwAsrc_control(SwAsrc_Handle handle);

/** \brief Copies the statistics. clearPeriod = true restarts the period fields. */
void SwAsrc_getStats(SwAsrc_Handle handle, SwAsrc_Stats *pStats, bool clearPeriod);

/** \brief Copies the chain parameters of the instance. */
void SwAsrc_getInfo(SwAsrc_Handle handle, SwAsrc_Info *pInfo);

/** \brief Flushes all audio and filter history, mutes and re-primes. The ratio
 *         estimate is kept. Call only while the audio calls are stopped. */
void SwAsrc_reset(SwAsrc_Handle handle);

#ifdef __cplusplus
}
#endif

#endif /* SWASRC_H_ */
