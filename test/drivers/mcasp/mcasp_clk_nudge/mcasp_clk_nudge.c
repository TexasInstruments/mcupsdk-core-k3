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

/* This test validates the McASP clock nudge (one-shot clock adjust) feature,
 * MCASP_clkAdjEnable(), MCASP_clkAdjSet() and MCASP_clkAdjDisable().
 *
 * The McASP transmitter (McASP4 on the AM275x EVM, the fifth instance) runs as
 * clock master, so no external clock and no wiring is needed. The CPU polls the
 * McASP transmit start of frame flag (XSTAT.XSTAFRM) with interrupts disabled
 * and reads the CPU time stamp counter. The time stamp lags the edge by a few
 * CPU cycles, so the limits are wider than in the ECAP version of this test,
 * mcasp_clk_nudge_ecap. One tick is one CPU clock.
 *
 * A nudge shifts the frame sync by one clock period, so a run of K nudges, one
 * per frame, makes the frames in that run end up K clock periods early (minus
 * one) or late (plus one). The test compares the length of such a run against
 * the length of the same number of un-nudged frames, and checks that:
 *  1. invalid arguments are rejected,
 *  2. the frame period is stable and is not changed by nudging,
 *  3. ACLK minus one / plus one shifts by one HCLK period per nudge,
 *  4. HCLK minus one / plus one shifts by one AUXCLK period per nudge.
 *
 * The expected size of one nudge is derived from the McASP divider registers
 * and the measured frame period, so the test does not depend on the clock
 * frequency set in SysConfig. Time is measured in CPU clock ticks.
 */
#include <stdint.h>
#include <kernel/dpl/SystemP.h>
#include <kernel/dpl/DebugP.h>
#include <kernel/dpl/HwiP.h>
#include <kernel/dpl/CacheP.h>
#include <kernel/dpl/AddrTranslateP.h>
#include <kernel/dpl/CycleCounterP.h>
#include "ti_drivers_config.h"
#include "ti_drivers_open_close.h"
#include "ti_board_open_close.h"
#include "drivers/mcasp.h"

/* Number of frames used to measure the frame period */
#define APP_NUM_PERIOD_FRAMES       (1024U)
/* Number of nudges, one per frame, for a bit clock (ACLK) nudge run */
#define APP_NUM_ACLK_NUDGES         (64U)
/* Number of nudges, one per frame, for a high-rate clock (HCLK) nudge run.
 * One HCLK nudge is only one AUXCLK period, so more are needed to see them */
#define APP_NUM_HCLK_NUDGES         (400U)
/* Frames after the last nudge, to let the last nudge take effect */
#define APP_NUM_TRAIL_FRAMES        (2U)

/* Allowed difference between the measured and the expected nudge, in percent */
#define APP_NUDGE_TOLERANCE_PCT     (30U)
/* Allowed change of frame period after nudging, in parts per thousand */
#define APP_PERIOD_TOLERANCE_PPT    (2U)
/* Allowed spread of single frame periods, in percent. The CPU polls the flag,
 * so it has some jitter. */
#define APP_PERIOD_SPREAD_PCT       (5U)

/* Bound for the wait for one frame, in register reads */
#define APP_FRAME_WAIT_MAX          (10000000U)

#define APP_LOOPJOB_LEN             (1280U)



extern uint8_t gTxLoopjobBuf0[];
extern uint8_t gRxLoopjobBuf0[];

static int32_t gTestFailCnt = 0;

#define APP_CHECK(cond, ...)                \
    do {                                    \
        if (!(cond)) {                      \
            gTestFailCnt++;                 \
            DebugP_log("FAIL: " __VA_ARGS__); \
        }                                   \
    } while (0)

/* Register layout of the McASP instance under test */
static const CSL_McaspRegs *gMcaspRegs;

/* Wait for the next transmit start of frame and return its CPU time stamp.
 * The time stamp is 32 bits wide, so use differences of time stamps only. */
static int32_t App_waitFrame(uint32_t *tsc)
{
    uint32_t i = 0U;

    /* Write 1 to clear, other status bits are left alone */
    CSL_REG32_WR(&gMcaspRegs->XSTAT, CSL_MCASP_XSTAT_XSTAFRM_MASK);
    while (0U == (CSL_REG32_RD(&gMcaspRegs->XSTAT) & CSL_MCASP_XSTAT_XSTAFRM_MASK))
    {
        if (++i > APP_FRAME_WAIT_MAX)
        {
            return SystemP_FAILURE;
        }
    }
    *tsc = CycleCounterP_getCount32();

    return SystemP_SUCCESS;
}

/* Time numFrames frames without nudging. Returns the frame period in ticks * 1000 */
static int32_t App_measurePeriod(uint32_t numFrames, uint64_t *periodX1000)
{
    int32_t status;
    uint32_t i;
    uint32_t t0, t1;
    uintptr_t key = HwiP_disable();

    status = App_waitFrame(&t0);
    for (i = 0U; (SystemP_SUCCESS == status) && (i < numFrames); i++)
    {
        status = App_waitFrame(&t1);
    }
    HwiP_restore(key);

    if (SystemP_SUCCESS == status)
    {
        *periodX1000 = (((uint64_t)(uint32_t)(t1 - t0)) * 1000U) / numFrames;
    }

    return status;
}

/* Apply numNudges nudges, one per frame, and return by how many ticks * 1000 the
 * run is shorter than the same number of frames without nudging.
 * A positive value means the frame sync moved earlier. */
static int32_t App_measureNudge(MCASP_Handle handle, uint32_t sel, uint32_t adj,
                                uint32_t numNudges, uint64_t periodX1000,
                                int64_t *shortenedX1000)
{
    int32_t status = SystemP_SUCCESS;
    uint32_t t0, tPrev, t;
    uint64_t numFrames = 0U;
    uint32_t i;
    uintptr_t key = HwiP_disable();

    status = App_waitFrame(&t0);
    tPrev = t0;
    for (i = 0U; (SystemP_SUCCESS == status) && (i < (numNudges + APP_NUM_TRAIL_FRAMES)); i++)
    {
        if (i < numNudges)
        {
            status = MCASP_clkAdjSet(handle, MCASP_CLK_ADJ_DIR_TX, sel, adj);
        }
        if (SystemP_SUCCESS == status)
        {
            status = App_waitFrame(&t);
        }
        if (SystemP_SUCCESS == status)
        {
            /* If applying the nudge took longer than a frame, frames were skipped.
             * Count them from elapsed time so that the run is still compared with
             * the same number of un-nudged frames. */
            uint64_t d = ((uint64_t)(uint32_t)(t - tPrev)) * 1000U;
            numFrames += (d + (periodX1000 / 2U)) / periodX1000;
            tPrev = t;
        }
    }
    HwiP_restore(key);

    if (SystemP_SUCCESS == status)
    {
        *shortenedX1000 = (int64_t)(numFrames * periodX1000) - (int64_t)(((uint64_t)(uint32_t)(t - t0)) * 1000U);
    }

    return status;
}

/* Check the size of one nudge. expectedX1000 is the expected size in ticks * 1000,
 * negative for plus one */
static void App_checkNudge(const char *name, int64_t shortenedX1000,
                           uint32_t numNudges, int64_t expectedX1000)
{
    int64_t perNudge = shortenedX1000 / (int64_t)numNudges;
    int64_t tol = (expectedX1000 < 0 ? -expectedX1000 : expectedX1000) *
                  APP_NUDGE_TOLERANCE_PCT / 100;
    int64_t diff = perNudge - expectedX1000;

    DebugP_log("[MCASP] %s: %d nudges, per nudge %d.%03d ticks, expected %d.%03d ticks\r\n",
               name, (int)numNudges,
               (int)(perNudge / 1000), (int)((perNudge < 0 ? -perNudge : perNudge) % 1000),
               (int)(expectedX1000 / 1000), (int)((expectedX1000 < 0 ? -expectedX1000 : expectedX1000) % 1000));

    APP_CHECK(((diff < 0 ? -diff : diff) <= tol), "%s: nudge size out of range\r\n", name);
}

void mcasp_clk_nudge_main(void *args)
{
    MCASP_Handle handle = MCASP_getHandle(CONFIG_MCASP0);
    uint64_t periodX1000 = 0U, periodAfterX1000 = 0U;
    uint64_t minPeriodX1000 = 0U, maxPeriodX1000 = 0U;
    int64_t shortenedX1000 = 0;
    int32_t status;
    uint32_t i, numBits, clkxDiv, hclkxDiv, slotSize;
    uint64_t hclkPeriodX1000, auxPeriodX1000;

    DebugP_log("[MCASP] Clock nudge test started ...\r\n");


    for (i = 0U; i < APP_LOOPJOB_LEN; i++)
    {
        gTxLoopjobBuf0[i] = 0xa5;
        gRxLoopjobBuf0[i] = 0;
    }
    CacheP_wb(gTxLoopjobBuf0, APP_LOOPJOB_LEN, CacheP_TYPE_ALL);
    CacheP_wb(gRxLoopjobBuf0, APP_LOOPJOB_LEN, CacheP_TYPE_ALL);

    DebugP_assert(NULL != handle);
    gMcaspRegs = (const CSL_McaspRegs *)((MCASP_Config *)handle)->attrs->baseAddr;
    CycleCounterP_reset();
    DebugP_log("[MCASP] Measuring with the CPU time stamp counter\r\n");

    /* 1. Argument checks, these do not need the clock to run */
    APP_CHECK(MCASP_clkAdjEnable(NULL) != SystemP_SUCCESS, "enable accepted NULL handle\r\n");
    APP_CHECK(MCASP_clkAdjDisable(NULL) != SystemP_SUCCESS, "disable accepted NULL handle\r\n");
    APP_CHECK(MCASP_clkAdjSet(NULL, MCASP_CLK_ADJ_DIR_TX, MCASP_CLK_ADJ_SEL_ACLK,
                              MCASP_CLK_ADJ_MINUS_ONE) != SystemP_SUCCESS, "set accepted NULL handle\r\n");
    APP_CHECK(MCASP_clkAdjSet(handle, 2U, MCASP_CLK_ADJ_SEL_ACLK,
                              MCASP_CLK_ADJ_MINUS_ONE) != SystemP_SUCCESS, "set accepted bad direction\r\n");
    APP_CHECK(MCASP_clkAdjSet(handle, MCASP_CLK_ADJ_DIR_TX, 2U,
                              MCASP_CLK_ADJ_MINUS_ONE) != SystemP_SUCCESS, "set accepted bad clock select\r\n");
    APP_CHECK(MCASP_clkAdjSet(handle, MCASP_CLK_ADJ_DIR_TX, MCASP_CLK_ADJ_SEL_ACLK,
                              3U) != SystemP_SUCCESS, "set accepted bad adjust value\r\n");

    /* Enable and disable are visible in CLKADJEN */
    APP_CHECK(MCASP_clkAdjEnable(handle) == SystemP_SUCCESS, "enable failed\r\n");
    APP_CHECK(0U != (CSL_REG32_RD(&gMcaspRegs->CLKADJEN) & CSL_MCASP_CLKADJEN_ENABLE_MASK),
              "CLKADJEN.ENABLE not set after enable\r\n");
    APP_CHECK(MCASP_clkAdjDisable(handle) == SystemP_SUCCESS, "disable failed\r\n");
    APP_CHECK(0U == (CSL_REG32_RD(&gMcaspRegs->CLKADJEN) & CSL_MCASP_CLKADJEN_ENABLE_MASK),
              "CLKADJEN.ENABLE set after disable\r\n");
    APP_CHECK(MCASP_clkAdjEnable(handle) == SystemP_SUCCESS, "enable failed\r\n");

    /* Start the transmit clocks. Frame sync is generated with no data buffers queued */
    status = MCASP_startTransferTx(handle);
    DebugP_assert(SystemP_SUCCESS == status);

    /* 2. Frame period, and stability over single frames */
    status = App_measurePeriod(APP_NUM_PERIOD_FRAMES, &periodX1000);
    APP_CHECK(SystemP_SUCCESS == status, "no frame sync, is the transmit clock running?\r\n");

    if (SystemP_SUCCESS == status)
    {
        uint32_t t0, t1;
        uintptr_t key = HwiP_disable();

        minPeriodX1000 = ~0ULL;
        status = App_waitFrame(&t0);
        for (i = 0U; (SystemP_SUCCESS == status) && (i < 32U); i++)
        {
            status = App_waitFrame(&t1);
            if (SystemP_SUCCESS == status)
            {
                uint64_t d = ((uint64_t)(uint32_t)(t1 - t0)) * 1000U;
                minPeriodX1000 = (d < minPeriodX1000) ? d : minPeriodX1000;
                maxPeriodX1000 = (d > maxPeriodX1000) ? d : maxPeriodX1000;
                t0 = t1;
            }
        }
        HwiP_restore(key);

        DebugP_log("[MCASP] Frame period %d.%03d ticks (min %d, max %d over single frames)\r\n",
                   (int)(periodX1000 / 1000), (int)(periodX1000 % 1000),
                   (int)(minPeriodX1000 / 1000), (int)(maxPeriodX1000 / 1000));
        /* Spread limit depends on the measurement method, see APP_PERIOD_SPREAD_PCT */
        APP_CHECK(SystemP_SUCCESS == status, "frame wait failed\r\n");
        APP_CHECK((maxPeriodX1000 - minPeriodX1000) * 100U < periodX1000 * APP_PERIOD_SPREAD_PCT,
                  "frame period not stable, spread is more than %d percent\r\n", (int)APP_PERIOD_SPREAD_PCT);
    }

    if (SystemP_SUCCESS == status)
    {
        /* Size of one clock period of each clock, from the divider registers */
        slotSize = (2U * ((CSL_REG32_RD(&gMcaspRegs->XFMT) & CSL_MCASP_XFMT_XSSZ_MASK) >>
                          CSL_MCASP_XFMT_XSSZ_SHIFT)) + 2U;
        numBits  = ((CSL_REG32_RD(&gMcaspRegs->AFSXCTL) & CSL_MCASP_AFSXCTL_XMOD_MASK) >>
                    CSL_MCASP_AFSXCTL_XMOD_SHIFT) * slotSize;
        clkxDiv  = (CSL_REG32_RD(&gMcaspRegs->ACLKXCTL) & CSL_MCASP_ACLKXCTL_CLKXDIV_MASK) + 1U;
        hclkxDiv = (CSL_REG32_RD(&gMcaspRegs->AHCLKXCTL) & CSL_MCASP_AHCLKXCTL_HCLKXDIV_MASK) + 1U;
        DebugP_assert((numBits > 0U) && (clkxDiv > 0U));

        /* frame = numBits ACLKX, ACLKX = clkxDiv HCLKX, HCLKX = hclkxDiv AUXCLK */
        hclkPeriodX1000 = periodX1000 / (numBits * clkxDiv);
        auxPeriodX1000  = hclkPeriodX1000 / hclkxDiv;
        DebugP_log("[MCASP] %d bits/frame, ACLKX div %d, HCLKX div %d: HCLK %d, AUXCLK %d ticks\r\n",
                   (int)numBits, (int)clkxDiv, (int)hclkxDiv,
                   (int)(hclkPeriodX1000 / 1000), (int)(auxPeriodX1000 / 1000));

        /* 3. Bit clock (ACLK) nudge, one HCLK period each.
         * ACLK minus one removes one HCLK period from an ACLK period, so the
         * ACLK divider must be 2 or more, with a divider of 1 there is nothing
         * to remove and the hardware does not shorten the clock. */
        APP_CHECK(clkxDiv >= 2U, "ACLKX divider must be 2 or more for the ACLK minus one check\r\n");
        status = App_measureNudge(handle, MCASP_CLK_ADJ_SEL_ACLK, MCASP_CLK_ADJ_MINUS_ONE,
                                  APP_NUM_ACLK_NUDGES, periodX1000, &shortenedX1000);
        APP_CHECK(SystemP_SUCCESS == status, "ACLK minus one: nudge failed\r\n");
        if (SystemP_SUCCESS == status)
        {
            App_checkNudge("ACLK minus one", shortenedX1000, APP_NUM_ACLK_NUDGES,
                           (int64_t)hclkPeriodX1000);
        }
        status = App_measureNudge(handle, MCASP_CLK_ADJ_SEL_ACLK, MCASP_CLK_ADJ_PLUS_ONE,
                                  APP_NUM_ACLK_NUDGES, periodX1000, &shortenedX1000);
        APP_CHECK(SystemP_SUCCESS == status, "ACLK plus one: nudge failed\r\n");
        if (SystemP_SUCCESS == status)
        {
            App_checkNudge("ACLK plus one", shortenedX1000, APP_NUM_ACLK_NUDGES,
                           -(int64_t)hclkPeriodX1000);
        }

        /* 4. High-rate clock (HCLK) nudge, one AUXCLK period each */
        status = App_measureNudge(handle, MCASP_CLK_ADJ_SEL_HCLK, MCASP_CLK_ADJ_MINUS_ONE,
                                  APP_NUM_HCLK_NUDGES, periodX1000, &shortenedX1000);
        APP_CHECK(SystemP_SUCCESS == status, "HCLK minus one: nudge failed\r\n");
        if (SystemP_SUCCESS == status)
        {
            App_checkNudge("HCLK minus one", shortenedX1000, APP_NUM_HCLK_NUDGES,
                           (int64_t)auxPeriodX1000);
        }
        status = App_measureNudge(handle, MCASP_CLK_ADJ_SEL_HCLK, MCASP_CLK_ADJ_PLUS_ONE,
                                  APP_NUM_HCLK_NUDGES, periodX1000, &shortenedX1000);
        APP_CHECK(SystemP_SUCCESS == status, "HCLK plus one: nudge failed\r\n");
        if (SystemP_SUCCESS == status)
        {
            App_checkNudge("HCLK plus one", shortenedX1000, APP_NUM_HCLK_NUDGES,
                           -(int64_t)auxPeriodX1000);
        }

        /* A nudge is one-shot, the frame period must be the same as before */
        status = App_measurePeriod(APP_NUM_PERIOD_FRAMES, &periodAfterX1000);
        APP_CHECK(SystemP_SUCCESS == status, "no frame sync after nudging\r\n");
        if (SystemP_SUCCESS == status)
        {
            uint64_t diff = (periodAfterX1000 > periodX1000) ? (periodAfterX1000 - periodX1000) :
                                                                 (periodX1000 - periodAfterX1000);
            DebugP_log("[MCASP] Frame period after nudging %d.%03d ticks\r\n",
                       (int)(periodAfterX1000 / 1000), (int)(periodAfterX1000 % 1000));
            APP_CHECK(diff * 1000U <= periodX1000 * APP_PERIOD_TOLERANCE_PPT,
                      "frame period changed by nudging\r\n");
        }
    }

    MCASP_stopTransferTx(handle);
    (void)MCASP_clkAdjDisable(handle);

    if (0 == gTestFailCnt)
    {
        DebugP_log("All tests have passed!!\r\n");
    }
    else
    {
        DebugP_log("Some tests have failed!! (%d checks failed)\r\n", (int)gTestFailCnt);
    }

    return;
}

/* The test does not queue buffers, these are only needed by the SysConfig set up */
void mcasp_clk_nudge_txcb(MCASP_Handle handle, MCASP_Transaction *transaction)
{
}

void mcasp_clk_nudge_rxcb(MCASP_Handle handle, MCASP_Transaction *transaction)
{
}
