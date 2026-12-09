/*
 * Copyright (C) 2026 Texas Instruments Incorporated
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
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

/*  \file test_mcasp_sync_start.c
*
*   \brief Test file for the MCASP synchronized start APIs.
*
*   These are manual tests. The McASP instances run in async mode (TX and RX
*   clocks are separate) without loopback. Each test starts the instances with
*   MCASP_syncStart() / MCASP_syncStartStaggered(), checks the API return code
*   and that syncDeferTrigger is cleared, then keeps the clocks running for
*   TEST_MCASP_CAPTURE_MS so the FS/BCLK edges of the instances can be
*   measured with a logic analyzer. No buffers are submitted: the loopjob keeps
*   the DMA, and with it the clocks, running. Instance 0 is CONFIG_MCASP0 and
*   instance 1 is CONFIG_MCASP1; the instances use different clock pins.
*
*   Pins to probe. Probe FS and BCLK of both instances on the same logic
*   analyzer capture; add the RX pins for the TX+RX tests. The pins are the
*   same on every core of an SoC.
*
*   AM62DX EVM (PROC180E2_SCH, audio expansion connector #1 = J12; pin numbers
*   are the connector pins, GND on any GND pin of the connector)
*                         CONFIG_MCASP0 (MCASP0)    CONFIG_MCASP1 (MCASP1)
*     TX BCLK  (ACLKX)    J12 pin 77                J12 pin 52
*     TX FS    (AFSX)     J12 pin 79                J12 pin 51
*     RX FS    (AFSR)     J12 pin 80                J12 pin 18
*     RX BCLK  (ACLKR)    J12 pin 78                J12 pin 20
*   The MCASP1 clock pins are muxed on GPMC0 pads (BE0n_CLE, WAIT0, CSn2,
*   CSn3); pins 18/20 are the EXP1_I2C2_SCL/SDA nets (4.7K pull-ups).
*
*   AM275X EVM (AM275X_EVM_SCH, audio expansion connectors; pin numbers are
*   the connector pins, GND on any of the GND pins of the same connector)
*                         CONFIG_MCASP0 (MCASP0)    CONFIG_MCASP1 (MCASP2)
*                         audio exp. conn. #1 (J12) audio exp. conn. #2 (J13)
*     TX BCLK  (ACLKX)    J12 pin 37                J13 pin 37  
*     TX FS    (AFSX)     J12 pin 39                J13 pin 39  
*     RX FS    (AFSR)     J12 pin 41                J13 pin 41  
*     RX BCLK  (ACLKR)    J12 pin 43                J13 pin 43  
*   The RX pins are muxed on other pads (MCASP0_AXR12/13, MCASP4_AXR1/2).
*
*   Expected result of each test
*   (the unity result only covers the API checks; the signal checks below are
*   done on the logic analyzer):
*
*   13735 TestMcasp_syncStart_singleInstance_TxRx
*         MCASP_syncStart() with one instance, TX and RX enabled.
*         The call returns SystemP_SUCCESS. TX BCLK/FS and RX BCLK/FS start and
*         run at the configured rate. TX and RX are separate clock domains in
*         async mode, so their first FS edges are released in the same
*         back-to-back GBLCTL write and are expected to be aligned.
*
*   13736 TestMcasp_syncStart_twoInstances_TxOnly
*         MCASP_syncStart() with two instances, TX only. RX is not started and
*         stays idle.
*         The call returns SystemP_SUCCESS. The TX BCLK and FS of instance 0
*         and instance 1 start together: the first FS edges of the two
*         instances are aligned, with only the register write skew between the
*         instances (no stagger). The BCLK edges stay aligned afterwards.
*
*   13737 TestMcasp_syncStart_twoInstances_TxRx
*         MCASP_syncStart() with two instances, TX and RX on both.
*         The call returns SystemP_SUCCESS. The first FS edges of all four
*         streams (TX0, RX0, TX1, RX1) are aligned: the clock dividers of all
*         instances are released first, then the state machines and frame sync
*         of all instances in one back-to-back burst.
*
*   13738 TestMcasp_syncStartStaggered_twoInstances_TxRx
*         MCASP_syncStartStaggered() with a lead time of
*         TEST_MCASP_STAGGER_LEAD_NS (1000 ns), TX and RX on both instances.
*         Instance 0 is the lead and instance 1 is the lag.
*         The call returns SystemP_SUCCESS. The first FS edge of instance 1
*         comes TEST_MCASP_STAGGER_LEAD_NS (1 us) after the first FS edge of
*         instance 0, for TX and for RX. Within an instance the TX and RX FS
*         edges are aligned. After the start both instances run at the same
*         rate, so the offset between them stays constant.
*
*   13739 TestMcasp_syncStartStaggered_twoInstances_TxOnlyZeroLead
*         MCASP_syncStartStaggered() with a lead time of 0 ns, TX only
*         (boundary case).
*         The call returns SystemP_SUCCESS. There is no stagger, so the first
*         FS edges of instance 0 and instance 1 are aligned, as in 13736. The
*         lag trigger is issued immediately after the lead trigger.
*
*   On a failure the unity message gives the reason: "MCASP_open failed",
*   "sync start API failed" or "syncDeferTrigger not cleared".
*/

/* ========================================================================== */
/*                             Include Files                                  */
/* ========================================================================== */

#include <stdio.h>
#include <unity.h>
#include <kernel/dpl/DebugP.h>
#include <kernel/dpl/ClockP.h>
#include <drivers/mcasp/v1/mcasp.h>
#include <drivers/pinmux.h>
#include "ti_drivers_config.h"
#include "ti_drivers_open_close.h"
#include "ti_board_open_close.h"

/* ========================================================================== */
/*                           Macro Defines                                    */
/* ========================================================================== */

#define TEST_MCASP_NUM_INSTANCES         (2U)
#define TEST_MCASP_STAGGER_LEAD_NS       (1000U)
/* Time the clocks keep running after the start, for the logic analyzer capture */
#define TEST_MCASP_CAPTURE_MS            (2000U)

/* ========================================================================== */
/*                         Function Declarations                              */
/* ========================================================================== */

int32_t Board_clockgenConfig(I2C_Handle handle, uint8_t devAddr);

static void TestMcasp_syncStart_singleInstance_TxRx(void *args);
static void TestMcasp_syncStart_twoInstances_TxOnly(void *args);
static void TestMcasp_syncStart_twoInstances_TxRx(void *args);
static void TestMcasp_syncStartStaggered_twoInstances_TxRx(void *args);
static void TestMcasp_syncStartStaggered_twoInstances_TxOnlyZeroLead(void *args);

/* ========================================================================== */
/*                            Global Variables                                */
/* ========================================================================== */

/* ========================================================================== */
/*                          Function Definitions                              */
/* ========================================================================== */

void test_main(void *args)
{
    int32_t status;

    UNITY_BEGIN();

#if defined (SOC_AM275X)
    /* Pad used by the I2C path to the CDCE6214 on the AM275X EVM */
    Pinmux_PerCfg_t i2cPinmuxConfig[] =
    {
        {
            PIN_GPIO1_72,
            ( PIN_MODE(1) | PIN_INPUT_ENABLE | PIN_PULL_DIRECTION )
        },
        {PINMUX_END, 0U}
    };

    Pinmux_config(i2cPinmuxConfig, PINMUX_DOMAIN_ID_MAIN);
#endif

    /* External HCLK for the instances comes from the CDCE6214; configure it
     * before the tests open the McASP instances */
    status = Board_clockgenConfig(gI2cHandle[CONFIG_I2C0], 0x68);
    DebugP_assert(SystemP_SUCCESS == status);
    ClockP_usleep(1000);

    RUN_TEST(TestMcasp_syncStart_singleInstance_TxRx,               13735, NULL);
    RUN_TEST(TestMcasp_syncStart_twoInstances_TxOnly,               13736, NULL);
    RUN_TEST(TestMcasp_syncStart_twoInstances_TxRx,                 13737, NULL);
    RUN_TEST(TestMcasp_syncStartStaggered_twoInstances_TxRx,        13738, NULL);
    RUN_TEST(TestMcasp_syncStartStaggered_twoInstances_TxOnlyZeroLead, 13739, NULL);

    UNITY_END();
    return;
}

void setUp(void)
{
    /* nothing to do */
}

void tearDown(void)
{
    /* nothing to do */
}

/**
 * \brief  Transmit callback referenced by the SysConfig open params.
 *         No transactions are submitted, so it is not called.
 */
void mcasp_txcb(MCASP_Handle handle, MCASP_Transaction *transaction)
{
    /* nothing to do */
}

/**
 * \brief  Receive callback referenced by the SysConfig open params.
 *         No transactions are submitted, so it is not called.
 */
void mcasp_rxcb(MCASP_Handle handle, MCASP_Transaction *transaction)
{
    /* nothing to do */
}

/**
 * \brief  Common body of the synchronized start tests.
 *
 * Opens \a numInst instances, starts them (TX, and RX when \a startRx is set)
 * with MCASP_syncStart() or, when \a staggered is set,
 * MCASP_syncStartStaggered() (instance 0 leads, instance 1 lags), checks that
 * syncDeferTrigger is cleared and keeps the clocks running for
 * TEST_MCASP_CAPTURE_MS.
 *
 * \return SystemP_SUCCESS when every check passed, SystemP_FAILURE otherwise
 */
static int32_t TestMcasp_runSyncStart(uint32_t numInst, uint32_t startRx,
                                      uint32_t staggered, uint32_t leadTimeNs,
                                      const char **failReason)
{
    int32_t  status = SystemP_SUCCESS;
    uint32_t inst;
    uint32_t opened = 0U;
    MCASP_Handle handle[TEST_MCASP_NUM_INSTANCES] = { NULL };
    MCASP_SyncStartEntry_t entries[TEST_MCASP_NUM_INSTANCES];
    MCASP_OpenParams prms[TEST_MCASP_NUM_INSTANCES];

    *failReason = "none";

    for (inst = 0U; (inst < numInst) && (SystemP_SUCCESS == status); inst++)
    {
        prms[inst]   = gMcaspOpenParams[inst];
        handle[inst] = MCASP_open(inst, &prms[inst]);
        if (NULL == handle[inst])
        {
            *failReason = "MCASP_open failed";
            status = SystemP_FAILURE;
        }
        else
        {
            opened++;
        }
    }

    for (inst = 0U; (inst < numInst) && (SystemP_SUCCESS == status); inst++)
    {
        entries[inst].handle  = handle[inst];
        entries[inst].startTx = 1U;
        entries[inst].startRx = startRx;
    }

    if (SystemP_SUCCESS == status)
    {
        if (1U == staggered)
        {
            status = MCASP_syncStartStaggered(&entries[0], &entries[1], leadTimeNs);
        }
        else
        {
            status = MCASP_syncStart(entries, numInst);
        }
        if (SystemP_SUCCESS != status)
        {
            *failReason = "sync start API failed";
        }
    }

    for (inst = 0U; (inst < numInst) && (SystemP_SUCCESS == status); inst++)
    {
        if (0U != ((MCASP_Config *)handle[inst])->object->syncDeferTrigger)
        {
            *failReason = "syncDeferTrigger not cleared";
            status = SystemP_FAILURE;
        }
    }

    if (SystemP_SUCCESS == status)
    {
        /* Clocks are running: capture FS/BCLK of both instances now */
        ClockP_usleep(TEST_MCASP_CAPTURE_MS * 1000U);
    }

    for (inst = 0U; inst < opened; inst++)
    {
        if (1U == startRx)
        {
            MCASP_stopTransferRx(handle[inst]);
        }
        MCASP_stopTransferTx(handle[inst]);
        MCASP_close(handle[inst]);
    }

    return status;
}

/**
 * \brief Test 13735: MCASP_syncStart() on a single instance, TX and RX.
 * Test case category: functionality (FS/BCLK alignment checked on a logic analyzer)
 */
static void TestMcasp_syncStart_singleInstance_TxRx(void *args)
{
    const char *reason;
    char msg[64];
    int32_t status = TestMcasp_runSyncStart(1U, 1U, 0U, 0U, &reason);

    snprintf(msg, sizeof(msg), "syncStart single instance TX+RX: %s", reason);
    TEST_ASSERT_EQUAL_INT32_MESSAGE(SystemP_SUCCESS, status, msg);
}

/**
 * \brief Test 13736: MCASP_syncStart() TX-only on two instances.
 * Test case category: functionality (FS/BCLK alignment checked on a logic analyzer)
 */
static void TestMcasp_syncStart_twoInstances_TxOnly(void *args)
{
    const char *reason;
    char msg[64];
    int32_t status = TestMcasp_runSyncStart(TEST_MCASP_NUM_INSTANCES, 0U, 0U, 0U, &reason);

    snprintf(msg, sizeof(msg), "syncStart two instances TX-only: %s", reason);
    TEST_ASSERT_EQUAL_INT32_MESSAGE(SystemP_SUCCESS, status, msg);
}

/**
 * \brief Test 13737: MCASP_syncStart() TX+RX on two instances.
 * Test case category: functionality (FS/BCLK alignment checked on a logic analyzer)
 */
static void TestMcasp_syncStart_twoInstances_TxRx(void *args)
{
    const char *reason;
    char msg[64];
    int32_t status = TestMcasp_runSyncStart(TEST_MCASP_NUM_INSTANCES, 1U, 0U, 0U, &reason);

    snprintf(msg, sizeof(msg), "syncStart two instances TX+RX: %s", reason);
    TEST_ASSERT_EQUAL_INT32_MESSAGE(SystemP_SUCCESS, status, msg);
}

/**
 * \brief Test 13738: MCASP_syncStartStaggered() TX+RX on two instances.
 * Test case category: functionality (FS/BCLK alignment checked on a logic analyzer)
 */
static void TestMcasp_syncStartStaggered_twoInstances_TxRx(void *args)
{
    const char *reason;
    char msg[64];
    int32_t status = TestMcasp_runSyncStart(TEST_MCASP_NUM_INSTANCES, 1U, 1U,
                                            TEST_MCASP_STAGGER_LEAD_NS, &reason);

    snprintf(msg, sizeof(msg), "syncStartStaggered TX+RX: %s", reason);
    TEST_ASSERT_EQUAL_INT32_MESSAGE(SystemP_SUCCESS, status, msg);
}

/**
 * \brief Test 13739: MCASP_syncStartStaggered() TX-only with a zero lead time.
 * Test case category: boundary
 */
static void TestMcasp_syncStartStaggered_twoInstances_TxOnlyZeroLead(void *args)
{
    const char *reason;
    char msg[64];
    int32_t status = TestMcasp_runSyncStart(TEST_MCASP_NUM_INSTANCES, 0U, 1U, 0U, &reason);

    snprintf(msg, sizeof(msg), "syncStartStaggered TX-only zero lead: %s", reason);
    TEST_ASSERT_EQUAL_INT32_MESSAGE(SystemP_SUCCESS, status, msg);
}
