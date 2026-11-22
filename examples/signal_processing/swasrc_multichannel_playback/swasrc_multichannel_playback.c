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
 * SWASRC example: 8 channel ADC -> SWASRC -> DAC on one McASP (McASP1 on
 * AM275x, McASP2 on AM62Dx; SysConfig instance CONFIG_MCASP0),
 * 16 kHz in -> 96 kHz out by default (swasrc_config.h).
 *
 * This file is the platform glue around the reusable SWASRC module (swasrc/).
 * To use SWASRC on another platform, keep swasrc/ and replace this file.
 *
 *   ADC --TDM8@fsin--> McASP RX  --DMA--> mcasp_rxcb() --> SwAsrc_writeInput()
 *                                                           |
 *                                          procTask: SwAsrc_process()
 *                                                           |
 *   DAC <--TDM8@fsout-- McASP TX  <--DMA-- mcasp_txcb() <-- SwAsrc_readOutput()
 *
 *   timercallback() (100 ms): SwAsrc_latch()  ->  ctrlTask: SwAsrc_control(), stats log
 *
 * RX and TX run on independent clocks (clkSyncMode ASYNC), SWASRC tracks the drift.
 */

#include <stdbool.h>
#include <string.h>
#include <kernel/dpl/DebugP.h>
#include <kernel/dpl/ClockP.h>
#include <kernel/dpl/HwiP.h>
#include <kernel/dpl/CacheP.h>
#include <kernel/dpl/TimerP.h>
#include <kernel/dpl/SystemP.h>
#include <kernel/dpl/SemaphoreP.h>
#include <drivers/i2c.h>
#include <drivers/mcasp.h>
#include <drivers/pinmux.h>
#include "ti_drivers_config.h"
#include "ti_drivers_open_close.h"
#include "ti_board_open_close.h"
#include "ti_dpl_config.h"
#include "swasrc.h"
#include "swasrc_config.h"

/* McASP instance behind CONFIG_MCASP0, for the log */
#if defined (SOC_AM62DX)
#define APP_MCASP_NAME  "McASP2"
#else
#define APP_MCASP_NAME  "McASP1"
#endif

/* Build time checks of the McASP DMA geometry */
#define APP_STATIC_ASSERT(cond, name) typedef char app_static_assert_##name[(cond) ? 1 : -1]
APP_STATIC_ASSERT((SWASRC_RX_DMA_FRAMES != 0U) && (SWASRC_TX_DMA_FRAMES != 0U), dma_frames_nonzero);
APP_STATIC_ASSERT((SWASRC_RX_DMA_BYTES % 64U) == 0U, rx_dma_whole_cache_lines);
APP_STATIC_ASSERT((SWASRC_TX_DMA_BYTES % 64U) == 0U, tx_dma_whole_cache_lines);
APP_STATIC_ASSERT((SWASRC_RX_DMA_BYTES % (SWASRC_MCASP_FIFO_WATER_WORDS * 4U)) == 0U, rx_dma_water_level);
APP_STATIC_ASSERT((SWASRC_TX_DMA_BYTES % (SWASRC_MCASP_FIFO_WATER_WORDS * 4U)) == 0U, tx_dma_water_level);
APP_STATIC_ASSERT(SWASRC_NUM_CHANNELS <= SWASRC_MAX_CHANNELS, channels);

/* ========================================================================== */
/*                         Globals                                            */
/* ========================================================================== */

/* SWASRC instance and its memory (fast C7x L2 SRAM) */
__attribute__((section(".sw_asrc"), aligned(SWASRC_MEM_ALIGN_MAX)))
static uint8_t gSwAsrcMem[SWASRC_MEM_BYTES];
static SwAsrc_Handle gSwAsrc = NULL;

/* McASP DMA ping-pong buffers */
__attribute__((aligned(256)))
static uint8_t gMcaspBufTx[SWASRC_DMA_BUF_COUNT][SWASRC_TX_DMA_BYTES];
__attribute__((aligned(256)))
static uint8_t gMcaspBufRx[SWASRC_DMA_BUF_COUNT][SWASRC_RX_DMA_BYTES];
static MCASP_Transaction gMcaspTxnTx[SWASRC_DMA_BUF_COUNT];
static MCASP_Transaction gMcaspTxnRx[SWASRC_DMA_BUF_COUNT];

/*
 * McASP loopjob buffers (silence the DMA plays / receives into when no user
 * buffer is queued). The driver requires every transaction to be exactly the
 * loopjob length, and the DMA buffer size depends on the selected rates, so
 * the loopjob buffers are owned here (SysConfig "extern loopjob") and sized
 * to one DMA buffer. The length is set with MCASP_setTx/RxTxnCount() before
 * the first submit; the SysConfig loopjob length is not used.
 */
__attribute__((aligned(256)))
uint8_t gMcaspLoopjobBufTx[SWASRC_TX_DMA_BYTES] = {0};
__attribute__((aligned(256)))
uint8_t gMcaspLoopjobBufRx[SWASRC_RX_DMA_BYTES] = {0};

/* CONFIG_MCASP0 (McASP1 on AM275x, McASP2 on AM62Dx): RX = ADC, TX = DAC. Set before the first DMA submit, used by the callbacks. */
static MCASP_Handle gAppMcaspHandle = NULL;

static SemaphoreP_Object gProcSem;      /* mcasp_rxcb    -> procTask */
static SemaphoreP_Object gCtrlSem;      /* timercallback -> ctrlTask */

static volatile uint32_t gDmaSubmitErrors = 0U;

/* Board bring-up, board.c */
int32_t Board_codecConfig(void);
int32_t Board_clockgenConfig(I2C_Handle handle, uint8_t devAddr);

/* SysConfig callbacks and tasks started from main.c */
void mcasp_rxcb(MCASP_Handle handle, MCASP_Transaction *transaction);
void mcasp_txcb(MCASP_Handle handle, MCASP_Transaction *transaction);
void timercallback(void *arg);
void swasrc_init(void *args);
void swasrc_ctrlTask(void *args);
void swasrc_procTask(void *args);

/* ========================================================================== */
/*                         Helpers                                            */
/* ========================================================================== */

/* Unrecoverable setup error in the example: log and stop here */
static void app_fatal(const char *pMsg, int32_t code)
{
    DebugP_logError("[SWASRC] FATAL: %s (code %d)\r\n", pMsg, code);
    DebugP_assert(false);
    for (;;)
    {
        ClockP_sleep(1U);
    }
}

static void app_logInfo(void)
{
    SwAsrc_Info info;

    SwAsrc_getInfo(gSwAsrc, &info);
    DebugP_log("[SWASRC] %u Hz -> %u Hz, %u ch, ADC -> " APP_MCASP_NAME " RX, " APP_MCASP_NAME " TX -> DAC\r\n",
               SWASRC_IN_RATE, SWASRC_OUT_RATE, SWASRC_NUM_CHANNELS);
    DebugP_log("[SWASRC] plan: SSRC_in %s x%u, ASRC %u -> %u Hz, SSRC_out %s x%u\r\n",
               (info.ssrcInFactor > 1U) ? (info.ssrcInUp ? "up" : "down") : "off", info.ssrcInFactor,
               info.anchorIn, info.anchorOut,
               (info.ssrcOutFactor > 1U) ? (info.ssrcOutUp ? "up" : "down") : "off", info.ssrcOutFactor);
    DebugP_log("[SWASRC] blocks: in %u frames, ASRC %u -> ~%u, out %u; DMA rx %u / tx %u frames\r\n",
               info.inBlockFrames, info.asrcInFrames, info.asrcOutFrames, info.outBlockFrames,
               SWASRC_RX_DMA_FRAMES, SWASRC_TX_DMA_FRAMES);
    DebugP_log("[SWASRC] filter %s, memory %u of %u B, TX prime %u B, zero-copy %s\r\n",
               info.asrcFilterName, info.memBytes, SWASRC_MEM_BYTES, info.txPrimeBytes,
               info.zeroCopy ? "yes" : "no");
    DebugP_log("[SWASRC] AUDIOLIB kernels: %s\r\n",
               (info.kernelImpl == SWASRC_KERNEL_NATC) ? "natural C (debug only, not real time)" : "optimized");
}

static void app_logStats(void)
{
    SwAsrc_Stats s;

    SwAsrc_getStats(gSwAsrc, &s, true);
    DebugP_log("[SWASRC] blk=%u ratio=%dppm (calc %d) rxOvf=%u txOvf=%u txUnd=%u prime=%u asrcErr=%u rej=%u dmaErr=%u\r\n",
               s.blocksProcessed, s.ratioPpm, s.calcRatioPpm, s.rxOverflows, s.txOverflows, s.txUnderruns,
               s.txPrimes, s.asrcErrors, s.ratioRejects, gDmaSubmitErrors);
    DebugP_log("[SWASRC] fifo: tx min/max=%u/%u B, rx max=%u B\r\n",
               s.txFillMinBytes, s.txFillMaxBytes, s.rxFillMaxBytes);
    DebugP_log("[SWASRC] level: %d frames, setpoint %d, trim %dppm\r\n",
               s.levelFrames, s.levelSetpoint, s.levelCorrPpm);
}

/* ========================================================================== */
/*                         Initialization                                     */
/* ========================================================================== */

/* Creates the SWASRC instance. Called from main.c before the tasks run. */
void swasrc_init(void *args)
{
    SwAsrc_Config cfg;
    SwAsrc_Status st;
    uint32_t      needBytes, needAlign;
    int32_t       status;

    (void)args;

    SwAsrc_defaultConfig(&cfg);
    cfg.inRate         = SWASRC_IN_RATE;
    cfg.outRate        = SWASRC_OUT_RATE;
    cfg.numChannels    = SWASRC_NUM_CHANNELS;
    cfg.inChunkFrames  = SWASRC_RX_DMA_FRAMES;
    cfg.outChunkFrames = SWASRC_TX_DMA_FRAMES;
    cfg.ctrlPeriodSec  = SWASRC_CTRL_PERIOD_SEC;
    cfg.hwInRate       = SWASRC_HW_IN_RATE;
    cfg.hwOutRate      = SWASRC_HW_OUT_RATE;
    cfg.kernelImpl     = (SWASRC_AUDIOLIB_FUNCTION == 0U) ? SWASRC_KERNEL_NATC : SWASRC_KERNEL_OPTIMIZED;

    st = SwAsrc_getMemSize(&cfg, &needBytes, &needAlign);
    if (st != SWASRC_OK)
    {
        app_fatal("SwAsrc_getMemSize", (int32_t)st);
    }
    if ((needBytes > sizeof(gSwAsrcMem)) || (needAlign > SWASRC_MEM_ALIGN_MAX))
    {
        DebugP_logError("[SWASRC] needs %u B aligned to %u B, SWASRC_MEM_BYTES is %u B\r\n",
                        needBytes, needAlign, (uint32_t)sizeof(gSwAsrcMem));
    }

    st = SwAsrc_create(&gSwAsrc, &cfg, gSwAsrcMem, sizeof(gSwAsrcMem));
    if (st != SWASRC_OK)
    {
        app_fatal("SwAsrc_create", (int32_t)st);
    }

    status  = SemaphoreP_constructBinary(&gProcSem, 0);
    status += SemaphoreP_constructBinary(&gCtrlSem, 0);
    if (status != SystemP_SUCCESS)
    {
        app_fatal("semaphore construct", status);
    }
}

/* ========================================================================== */
/*                         Control task (low priority)                        */
/* ========================================================================== */

/* Board bring-up, McASP start, then the SWASRC control loop. Never returns. */
void swasrc_ctrlTask(void *args)
{
    SwAsrc_Stats s;
    I2C_Handle   i2cHandle = gI2cHandle[CONFIG_I2C0];
    bool         inClk = false, outClk = false, running = false;
    uint32_t     logTicks = 0U;
    uint32_t     i;
    int32_t      status;

    (void)args;

#if defined (SOC_AM275X)
    {
        Pinmux_PerCfg_t i2cPinmuxConfig[] =
        {
            { PIN_GPIO1_72, ( PIN_MODE(1) | PIN_INPUT_ENABLE | PIN_PULL_DIRECTION ) },
            { PINMUX_END, 0U }
        };
        Pinmux_config(i2cPinmuxConfig, PINMUX_DOMAIN_ID_MAIN);
    }
#endif

    /* Clock generator: external McASP TX HCLK (RX HCLK is a SoC internal clock) */
    status = Board_clockgenConfig(i2cHandle, 0x68);
    if (status != SystemP_SUCCESS)
    {
        app_fatal("Board_clockgenConfig", status);
    }
    ClockP_usleep(100);

    /* McASP is opened here, after HCLK runs (skipDriverOpen in SysConfig) */
    gMcaspHandle[0] = MCASP_open(CONFIG_MCASP0, &gMcaspOpenParams[CONFIG_MCASP0]);
    if (gMcaspHandle[0] == NULL)
    {
        app_fatal("MCASP_open", 0);
    }
    ClockP_usleep(100);

    /* ADC (PCM6240) and DAC (TAD5212) */
    status = Board_codecConfig();
    if (status != SystemP_SUCCESS)
    {
        app_fatal("Board_codecConfig", status);
    }

    gAppMcaspHandle = MCASP_getHandle(CONFIG_MCASP0);
    if (gAppMcaspHandle == NULL)
    {
        app_fatal("MCASP_getHandle", 0);
    }
    app_logInfo();

    /* Transaction (= loopjob) length follows the selected rates */
    if ((MCASP_setTxTxnCount(gAppMcaspHandle, SWASRC_TX_DMA_BYTES / SWASRC_SLOT_BYTES) != SystemP_SUCCESS) ||
        (MCASP_setRxTxnCount(gAppMcaspHandle, SWASRC_RX_DMA_BYTES / SWASRC_SLOT_BYTES) != SystemP_SUCCESS))
    {
        app_fatal("MCASP_setTx/RxTxnCount", 0);
    }

    /* Queue all DMA buffers, TX starts with silence */
    for (i = 0U; i < SWASRC_DMA_BUF_COUNT; i++)
    {
        memset(gMcaspBufTx[i], 0, SWASRC_TX_DMA_BYTES);
        CacheP_wb(gMcaspBufTx[i], SWASRC_TX_DMA_BYTES, CacheP_TYPE_ALL);
        gMcaspTxnTx[i].buf     = gMcaspBufTx[i];
        gMcaspTxnTx[i].count   = SWASRC_TX_DMA_BYTES / SWASRC_SLOT_BYTES;
        gMcaspTxnTx[i].timeout = 0xFFFFFF;
        gMcaspTxnRx[i].buf     = gMcaspBufRx[i];
        gMcaspTxnRx[i].count   = SWASRC_RX_DMA_BYTES / SWASRC_SLOT_BYTES;
        gMcaspTxnRx[i].timeout = 0xFFFFFF;
        if ((MCASP_submitTx(gAppMcaspHandle, &gMcaspTxnTx[i]) != SystemP_SUCCESS) ||
            (MCASP_submitRx(gAppMcaspHandle, &gMcaspTxnRx[i]) != SystemP_SUCCESS))
        {
            app_fatal("MCASP_submit", 0);
        }
    }

    if ((MCASP_startTransferRx(gAppMcaspHandle) != SystemP_SUCCESS) || (MCASP_startTransferTx(gAppMcaspHandle) != SystemP_SUCCESS))
    {
        app_fatal("MCASP_startTransfer", 0);
    }

    /* Control timer starts after McASP so the first period is a real one */
    TimerP_start(gTimerBaseAddr[CONFIG_TIMER0]);

    for (;;)
    {
        SemaphoreP_pend(&gCtrlSem, SystemP_WAIT_FOREVER);

        SwAsrc_control(gSwAsrc);

        /* Report clock and pipeline state changes */
        SwAsrc_getStats(gSwAsrc, &s, false);
        if (s.inClockOk != inClk)
        {
            inClk = s.inClockOk;
            DebugP_log("[SWASRC] RX clock (" APP_MCASP_NAME " RX) %s\r\n", inClk ? "present" : "LOST");
        }
        if (s.outClockOk != outClk)
        {
            outClk = s.outClockOk;
            DebugP_log("[SWASRC] TX clock (" APP_MCASP_NAME " TX) %s\r\n", outClk ? "present" : "LOST");
        }
        if (s.running && !running)
        {
            running = true;
            DebugP_log("[SWASRC] pipeline started\r\n");
        }

        if ((SWASRC_STATS_LOG_TICKS != 0U) && (++logTicks >= SWASRC_STATS_LOG_TICKS))
        {
            logTicks = 0U;
            app_logStats();
        }
    }
}

/* ========================================================================== */
/*                         Processing task                                    */
/* ========================================================================== */

/* Runs the conversion chain whenever the RX callback has queued input. Never returns. */
void swasrc_procTask(void *args)
{
    (void)args;

    /* swasrc_init() runs first (higher priority), this only guards against a reorder */
    while (gSwAsrc == NULL)
    {
        ClockP_usleep(1000U);
    }

    for (;;)
    {
        SemaphoreP_pend(&gProcSem, SystemP_WAIT_FOREVER);
        (void)SwAsrc_process(gSwAsrc);
    }
}

/* ========================================================================== */
/*                         McASP DMA and timer callbacks (ISR)                */
/* ========================================================================== */

void mcasp_rxcb(MCASP_Handle handle, MCASP_Transaction *transaction)
{
    (void)handle;

    /* DMA wrote the buffer behind the cache */
    CacheP_inv(transaction->buf, SWASRC_RX_DMA_BYTES, CacheP_TYPE_ALL);
    (void)SwAsrc_writeInput(gSwAsrc, (const int32_t *)transaction->buf, SWASRC_RX_DMA_FRAMES);

    /* Wake the processing task on every buffer (~1 kHz): it also retries a
     * stage that was held up by a full FIFO */
    SemaphoreP_post(&gProcSem);

    if (MCASP_submitRx(gAppMcaspHandle, transaction) != SystemP_SUCCESS)
    {
        gDmaSubmitErrors++;
    }
}

void mcasp_txcb(MCASP_Handle handle, MCASP_Transaction *transaction)
{
    (void)handle;

    /* Refill the completed buffer, it is queued again behind the ones still pending */
    SwAsrc_readOutput(gSwAsrc, (int32_t *)transaction->buf, SWASRC_TX_DMA_FRAMES);
    CacheP_wb(transaction->buf, SWASRC_TX_DMA_BYTES, CacheP_TYPE_ALL);

    if (MCASP_submitTx(gAppMcaspHandle, transaction) != SystemP_SUCCESS)
    {
        gDmaSubmitErrors++;
    }
}

void timercallback(void *arg)
{
    (void)arg;

    /* Both frame counters at the same instant, the ratio math runs in the control task */
    SwAsrc_latch(gSwAsrc);
    SemaphoreP_post(&gCtrlSem);
}
