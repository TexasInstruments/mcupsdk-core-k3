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
 * Settings of the SWASRC example (ADC -> SWASRC -> DAC on one McASP).
 *
 * To change the sample rate conversion, edit only the USER CONFIGURATION
 * section below and follow its steps. Everything after it is fixed by the
 * board setup or derived automatically.
 *
 * The SWASRC module itself is configured at runtime through SwAsrc_Config
 * (swasrc/swasrc.h); swasrc_multichannel_playback.c fills it from this file.
 */

#ifndef SWASRC_CONFIG_H_
#define SWASRC_CONFIG_H_

/* ========================================================================== */
/*                                                                            */
/*                   USER CONFIGURATION: modify this section                  */
/*                                                                            */
/* ========================================================================== */

/*
 * STEP 1  Input (ADC) and output (DAC) sample rates in Hz. Any of:
 *           8000 11025 12000 16000 22050 24000 32000 44100
 *           48000 64000 88200 96000 128000 176400 192000
 *         (limited by what the McASP clocks can produce, see STEP 2)
 */
#define SWASRC_IN_RATE                  (16000U)
#define SWASRC_OUT_RATE                 (96000U)

/*
 * STEP 2  Set the McASP bit clock dividers in the board's example.syscfg
 *         (CONFIG_MCASP0: rxClkDiv for the input rate, txClkDiv for the output
 *         rate). The McASP is the clock master on both sides.
 *
 *           divider = HCLK / (slots x 32 x rate), a whole number 1..32
 *
 *            Rate   AM275x RX / TX   AM62Dx TX     AM62Dx RX
 *                   24.576 MHz       24.576 MHz    25 MHz (internal)
 *                   8 slots          2 slots       8 slots
 *            8000      12              -           12  (real  8138 Hz)
 *           12000       8             32            8  (real 12207 Hz)
 *           16000       6             24            6  (real 16276 Hz)
 *           24000       4             16            4  (real 24414 Hz)
 *           32000       3             12            3  (real 32552 Hz)
 *           48000       2              8            2  (real 48828 Hz)
 *           64000       -              6            -
 *           96000       1              4            1  (real 97656 Hz)
 *          128000       -              3            -
 *          192000       -              2            -
 *
 *         "-" = not possible with this HCLK and slot count.
 *
 *         HCLK sources: RX runs from an internal SoC clock (AM275x 24.576 MHz,
 *         AM62Dx 25 MHz), TX from the external clock generator (24.576 MHz,
 *         Board_clockgenConfig() in board.c). The 44.1 kHz family (11025 22050
 *         44100 88200 176400) needs an HCLK that is a multiple of
 *         44.1 kHz x slots x 32 (for example 22.5792 MHz) on the side that uses it:
 *         for TX program the clock generator, for RX select such an HCLK
 *         source in example.syscfg.
 *
 *         Default 16 kHz -> 96 kHz:  AM275x rxClkDiv = 6, txClkDiv = 1
 *                                    AM62Dx rxClkDiv = 6, txClkDiv = 4
 */

/*
 * STEP 3  AM62Dx only: the same rxClkDiv as in example.syscfg. AM62Dx RX runs
 *         from an internal 25 MHz clock, so its real rate is a little off the
 *         nominal rate (table above). SWASRC starts its drift estimate from
 *         the real rate. Not used on AM275x.
 */
#define SWASRC_AM62DX_RX_CLK_DIV        (6U)

/*
 * STEP 4  Rebuild and run. The start-up log prints the stage plan and
 *         "memory <used> of <size> B". If the memory block is too small, the
 *         log prints the size needed: raise this value (worst case about
 *         620 KB for 8 channels, 176.4 kHz -> 192 kHz).
 */
#define SWASRC_MEM_BYTES                (448U * 1024U)

/* Optional: print the statistics every N control periods (100 = 10 s), 0 = off */
#define SWASRC_STATS_LOG_TICKS          (100U)

/*
 * Optional: AUDIOLIB kernel implementation (ASRC, SSRC, type conversion)
 *   1 = AUDIOLIB_FUNCTION_OPTIMIZED : optimized C7x kernels, real time (default)
 *   0 = AUDIOLIB_FUNCTION_NATC      : natural C reference kernels, for debugging
 *                                     and result checking only. Far too slow for
 *                                     real-time audio: expect underruns (txUnd).
 */
#define SWASRC_AUDIOLIB_FUNCTION        (1U)

/* ========================================================================== */
/*                                                                            */
/*          END OF USER CONFIGURATION: do not modify below this line          */
/*                                                                            */
/* ========================================================================== */

/* ---- Fixed by the board setup (change only together with example.syscfg) - */

/* Interleaved channels per McASP frame (also set up in the codecs, board.c):
 *   AM275x  RX and TX: 8 TDM slots on one serializer
 *   AM62Dx  RX: 8 TDM slots on one serializer, TX: 4 serializers x 2 I2S slots */
#define SWASRC_NUM_CHANNELS             (8U)

/* Control period, must match CONFIG_TIMER0 usecPerTick (100000) in example.syscfg */
#define SWASRC_CTRL_PERIOD_SEC          (0.1f)

#define SWASRC_SLOT_BYTES               (4U)    /* 32-bit TDM slots, Q31            */
#define SWASRC_DMA_BUF_COUNT            (4U)    /* McASP buffers queued per direction */
#define SWASRC_MCASP_FIFO_WATER_WORDS   (32U)   /* McASP AFIFO water level (SysConfig) */

/* ---- Derived from the settings above -------------------------------------- */

#if (SWASRC_AM62DX_RX_CLK_DIV < 1U) || (SWASRC_AM62DX_RX_CLK_DIV > 32U)
#error "SWASRC_AM62DX_RX_CLK_DIV must be 1..32"
#endif
#if (SWASRC_AUDIOLIB_FUNCTION > 1U)
#error "SWASRC_AUDIOLIB_FUNCTION must be 1 (optimized) or 0 (natural C)"
#endif

/* Frame-sync rates the McASP really produces (Hz), SWASRC's starting point */
#if defined (SOC_AM62DX)
#define SWASRC_HW_IN_RATE               (25000000.0f / (float)SWASRC_AM62DX_RX_CLK_DIV / \
                                         (float)(SWASRC_NUM_CHANNELS * 32U))
#else
#define SWASRC_HW_IN_RATE               ((float)SWASRC_IN_RATE)
#endif
#define SWASRC_HW_OUT_RATE              ((float)SWASRC_OUT_RATE)

/*
 * McASP DMA buffers. Length in frames: about 1 ms, rounded to the nearest
 * multiple of SWASRC_DMA_FRAME_ALIGN frames, the smallest frame count whose
 * word count is a multiple of the AFIFO water level, which the driver requires
 * every transaction to be a multiple of. 8 channels: 4 frames.
 * 16 kHz in -> 16 frames (512 B), 96 kHz out -> 96 frames (3072 B).
 */
#define SWASRC_FRAME_BYTES          (SWASRC_NUM_CHANNELS * SWASRC_SLOT_BYTES)
#define SWASRC_DMA_FRAME_ALIGN      (SWASRC_MCASP_FIFO_WATER_WORDS / (SWASRC_NUM_CHANNELS & (0U - SWASRC_NUM_CHANNELS)))
#define SWASRC_DMA_FRAMES(fs)       ((uint32_t)((((((fs) + 500U) / 1000U) + (SWASRC_DMA_FRAME_ALIGN / 2U)) / \
                                                 SWASRC_DMA_FRAME_ALIGN) * SWASRC_DMA_FRAME_ALIGN))
#define SWASRC_RX_DMA_FRAMES        SWASRC_DMA_FRAMES(SWASRC_IN_RATE)
#define SWASRC_TX_DMA_FRAMES        SWASRC_DMA_FRAMES(SWASRC_OUT_RATE)
#define SWASRC_RX_DMA_BYTES         (SWASRC_RX_DMA_FRAMES * SWASRC_FRAME_BYTES)
#define SWASRC_TX_DMA_BYTES         (SWASRC_TX_DMA_FRAMES * SWASRC_FRAME_BYTES)

#endif /* SWASRC_CONFIG_H_ */
