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
 * SWASRC ratio control.
 *
 * The ASRC ratio is set in two layers:
 *
 *   1. Feed-forward, CalcRatio: SwAsrc_writeInput() / SwAsrc_readOutput()
 *      count frames. SwAsrc_latch() (timer ISR) takes both counters at the
 *      same instant, SwAsrc_control() converts the deltas to frames at the
 *      anchor rates and feeds CalcRatio (averaged over ~100 s). The SSRC
 *      factors are exact integers and cancel out.
 *
 *   2. Feedback, proportional level correction: the total buffered audio of
 *      the chain is held near the level captured right after the output is
 *      primed, by a small ppm trim on top of CalcRatio:
 *
 *        ratio = calcRatio * (1 + Kp * err * 1e-6)
 *        err   = setpoint - level   [anchor_out frames]  (low level -> produce more)
 *
 *      CalcRatio is the only part that learns the clock drift. The correction
 *      has no integrator, so it cannot store drift that CalcRatio learns later
 *      (no overshoot): while CalcRatio converges it covers the gap with a small
 *      level offset, and fades out as CalcRatio settles. A constant residual
 *      CalcRatio error e gives a constant level offset e / Kp frames, so the
 *      buffers can never drift into overflow or underrun.
 */

#include "swasrc_priv.h"

int32_t swasrc_ctrlInit(SwAsrc_Obj *pObj)
{
    const SwAsrc_Plan *p = &pObj->plan;
    int32_t            status;
    uint32_t           idx;

    /* CalcRatio works on the ASRC ratio only: it starts from the hardware rates
     * converted to the anchor domain (e.g. 16 kHz -> 96 kHz: input x2, output / 2) */
    status = calcRatio_init(&pObj->calcRatio, (float)p->hwAnchorIn, (float)p->hwAnchorOut);
    if (status != SystemP_SUCCESS)
    {
        return status;
    }

    /*
     * calcRatio_init() seeds the 1024 entry first-stage history with the floor
     * of the accumulated ratio, i.e. 1,2,1,2,... for a ratio of 1.5. The mean is
     * right, but as real ~1.5 samples overwrite the seed one entry per tick the
     * running sum alternates between +0 and +0.5, which biases the estimate by
     * +163 ppm for the first 102 s (seen on the bench). Seed every entry with the
     * exact target ratio instead.
     */
    for (idx = 0U; idx < CALCRATIO_MA1_LENGTH; idx++)
    {
        pObj->calcRatio.capture_history[idx] = pObj->calcRatio.target_ratio;
    }
    pObj->calcRatio.movingAvg1Sum = pObj->calcRatio.target_ratio * (double)CALCRATIO_MA1_LENGTH;

    pObj->baseRatio  = p->nominalRatio;
    pObj->ratio      = p->nominalRatio;
    pObj->levelState = SWASRC_LEVEL_IDLE;
    return SystemP_SUCCESS;
}

void SwAsrc_latch(SwAsrc_Handle handle)
{
    SwAsrc_Obj *pObj = handle;
    uintptr_t   key  = HwiP_disable();

    pObj->inLatched  = pObj->inFrames;
    pObj->outLatched = pObj->outFrames;
    HwiP_restore(key);
}

/* Proportional level correction, once per control period. Returns the trim in ppm. */
static double swasrc_levelControl(SwAsrc_Obj *pObj)
{
    const SwAsrc_Plan *p      = &pObj->plan;
    const double       maxPpm = p->maxTrimPpm;
    double             sum;
    uint32_t           count, primes;
    bool               primed;
    uintptr_t          key;

    key    = HwiP_disable();
    sum    = pObj->levelSum;
    count  = pObj->levelCount;
    pObj->levelSum   = 0.0;
    pObj->levelCount = 0U;
    primes = pObj->stats.txPrimes;
    primed = pObj->txPrimed;
    HwiP_restore(key);

    if (!primed)
    {
        /* Muted: FIFO levels are meaningless, CalcRatio alone sets the ratio */
        pObj->levelState = SWASRC_LEVEL_IDLE;
        pObj->corrPpm    = 0.0;
    }
    else
    {
        if ((primes != pObj->levelLastPrimes) || (pObj->levelState == SWASRC_LEVEL_IDLE))
        {
            /* (Re)primed: the old setpoint no longer applies */
            pObj->levelLastPrimes     = primes;
            pObj->levelState          = SWASRC_LEVEL_SETTLE;
            pObj->levelTicks          = 0U;
            pObj->stats.levelSetpoint = 0;
            pObj->corrPpm             = 0.0;    /* no correction until the setpoint is known */
        }

        /* No level sample this period (no block processed): keep the last correction */
        if (count != 0U)
        {
            double level = sum / (double)count;
            pObj->stats.levelFrames = (int32_t)level;

            switch (pObj->levelState)
            {
                case SWASRC_LEVEL_SETTLE:
                    if (++pObj->levelTicks >= p->settleTicks)
                    {
                        pObj->levelState   = SWASRC_LEVEL_CAPTURE;
                        pObj->captureSum   = 0.0;
                        pObj->captureCount = 0U;
                    }
                    break;

                case SWASRC_LEVEL_CAPTURE:
                    pObj->captureSum += level;
                    if (++pObj->captureCount >= p->setpointTicks)
                    {
                        pObj->setpoint            = pObj->captureSum / (double)pObj->captureCount;
                        pObj->levelState          = SWASRC_LEVEL_LOCKED;
                        pObj->stats.levelSetpoint = (int32_t)pObj->setpoint;
                    }
                    break;

                case SWASRC_LEVEL_LOCKED:
                    pObj->corrPpm = SWASRC_LEVEL_KP * (pObj->setpoint - level);
                    break;

                default:
                    break;
            }
        }
    }

    if (pObj->corrPpm > maxPpm)
    {
        pObj->corrPpm = maxPpm;
    }
    if (pObj->corrPpm < -maxPpm)
    {
        pObj->corrPpm = -maxPpm;
    }
    pObj->stats.levelCorrPpm = (int32_t)pObj->corrPpm;

    return pObj->corrPpm;
}

void SwAsrc_control(SwAsrc_Handle handle)
{
    SwAsrc_Obj        *pObj = handle;
    const SwAsrc_Plan *p    = &pObj->plan;
    uint32_t           curIn, curOut, dIn, dOut;
    uintptr_t          key;

    /* Snapshot latched by SwAsrc_latch(); unsigned deltas handle wrap and missed ticks */
    key    = HwiP_disable();
    curIn  = pObj->inLatched;
    curOut = pObj->outLatched;
    HwiP_restore(key);

    dIn  = curIn  - pObj->inPrev;
    dOut = curOut - pObj->outPrev;
    pObj->inPrev  = curIn;
    pObj->outPrev = curOut;

    /* Clock supervision: no frames in a whole period means that side has stopped */
    pObj->stats.inClockOk  = (dIn != 0U);
    pObj->stats.outClockOk = (dOut != 0U);

    if (!(pObj->stats.inClockOk && pObj->stats.outClockOk))
    {
        /* Warm up again once the clocks come back */
        pObj->clkOkTicks = 0U;
        return;
    }

    {
        /* Frames at the anchor rate of each side: tx / rx is the ASRC ratio
         * (anchor_out / anchor_in times the clock drift) */
        double tx       = (double)dOut * p->txToAnchor;
        double rx       = (double)dIn  * p->rxToAnchor;
        double measured = tx / rx;
        double trimPpm;

        if (pObj->clkOkTicks < p->warmupTicks)
        {
            /* Buffers still filling: counts are not yet representative */
            pObj->clkOkTicks++;
        }
        else if ((measured < (p->nominalRatio * (1.0 - SWASRC_RATIO_TOLERANCE))) ||
                 (measured > (p->nominalRatio * (1.0 + SWASRC_RATIO_TOLERANCE))))
        {
            /* Clock glitch or wrong rate: keep the last good ratio */
            swasrc_statInc(&pObj->stats.ratioRejects);
        }
        else if (calcRatio_exec(&pObj->calcRatio, &tx, &rx) == SystemP_SUCCESS)
        {
            pObj->baseRatio          = calcRatio_getActualratio(&pObj->calcRatio);
            pObj->stats.calcRatioPpm = (int32_t)(((pObj->baseRatio / p->nominalRatio) - 1.0) * 1.0e6);
        }
        else
        {
            /* CalcRatio refused the measurement: keep the last good ratio */
        }

        trimPpm     = swasrc_levelControl(pObj);
        pObj->ratio = pObj->baseRatio * (1.0 + (trimPpm * 1.0e-6));

        /* Both clocks running: open the FIFO path. The output stays muted until primed. */
        pObj->running = true;
    }
}
