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

/**
 *  \file epwm_periodic_intr_smp.c
 *
 *  \brief Tests periodic EPWM event-trigger flag polling from four
 *         FreeRTOS SMP tasks sharing instance CONFIG_EPWM0.
 *
 *  Each task configures the shared EPWM instance, polls its event-trigger
 *  status flag for three events, and repeats this cycle eight times. A
 *  mutex serializes each task's configure/poll/clear sequence.
 *
 *  \note  Event-trigger status is observed by directly polling the
 *         EPWM_ETFLG status register rather than via a bound hardware
 *         interrupt (HwiP). This SDK's a53 GIC HwiP implementation only
 *         re-routes a shared peripheral interrupt (SPI) to the calling
 *         core in AMP builds; in SMP builds a migrating interrupt
 *         binding handed off between different cores (as this test
 *         would otherwise require) is not reliably delivered to the
 *         currently-bound core. Polling the status flag sidesteps that
 *         limitation while still fully validating safe, serialized,
 *         concurrent configuration of the shared instance from all 4
 *         cores.
 */

/* ========================================================================== */
/*                             Include Files                                  */
/* ========================================================================== */
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <inttypes.h>
#include <drivers/epwm.h>
#include <drivers/soc.h>
#include <drivers/hw_include/cslr_soc.h>
#include <kernel/dpl/DebugP.h>
#include <kernel/dpl/ClockP.h>
#include <kernel/dpl/TaskP.h>
#include <kernel/dpl/SemaphoreP.h>
#include <kernel/dpl/AddrTranslateP.h>
#include "ti_drivers_config.h"
#include "ti_drivers_open_close.h"
#include "ti_board_open_close.h"
#include "FreeRTOS.h"
#include "task.h"

/* Core ID query function for A53 SMP */
extern uint64_t Armv8_getCoreId(void);

/* ========================================================================== */
/*                           Macros & Typedefs                                */
/* ========================================================================== */
#define EPWM_TASK_STACK_SIZE            (8U * 1024U)
#define EPWM_TASK_PRIORITY              (3U)
#define EPWM_NUM_TASKS                  (4U)
#define EPWM_JOIN_TIMEOUT_MS            (30000U)
#define EPWM_ET_POLL_LIMIT              (1000000U)
#define EPWM_CORE0_MASK                 (1U << 0)
#define EPWM_CORE1_MASK                 (1U << 1)
#define EPWM_CORE2_MASK                 (1U << 2)
#define EPWM_CORE3_MASK                 (1U << 3)

/* Shared time-base configuration applied by every worker task */
#define EPWM_TB_FREQ_DIVISOR            (4U)
#define EPWM_OUTPUT_FREQ                (5000U)
#define EPWM_DUTY_CYCLE                 (25U)

/* Periodic event-trigger status, same instance, all 4 cores */
#define EPWM_PERIODIC_ITERATIONS         (8U)
#define EPWM_PERIODIC_EVT_WAIT_COUNT     (3U)
#define EPWM_PERIODIC_DELAY_US           (500U)
#define EPWM_COUNTER_POLL_LIMIT         (100000U)

/* ========================================================================== */
/*                         Structures and Enums                               */
/* ========================================================================== */

/**
 * \brief Parameters passed to each SMP worker task exercising the shared
 *        EPWM instance.
 */
typedef struct {
    uint32_t          baseAddr;     /**< Shared EPWM register base address */
    uint32_t          funcClk;      /**< EPWM module input clock, in Hz */
    uint32_t          taskId;       /**< Unique task ID (1 - 4) */
    uint32_t          iterations;   /**< Number of operations to execute */
    uint32_t          evtWaitCount; /**< Event-trigger occurrences to wait
                                      *  for per iteration (periodic/stress
                                      *  tests) */
    uint32_t          delayUs;      /**< Delay between operations, in us */
    volatile int32_t  result;       /**< Execution result status */
} Epwm_TaskParams;

/* ========================================================================== */
/*                 External Functions Declaration                             */
/* ========================================================================== */

/* None */

/* ========================================================================== */
/*                            Global Variables                                */
/* ========================================================================== */

/**
 * \brief Synchronization objects:
 * - Epwm_InstanceMutex: Mutex serializing full configure/poll/clear
 *   cycles on the shared EPWM instance so no two cores ever drive the
 *   hardware at the same time.
 * - Epwm_DoneSem: Counting semaphore to join worker task completion.
 */
static SemaphoreP_Object Epwm_InstanceMutex;
static SemaphoreP_Object Epwm_DoneSem;

/* Task Stacks */
static uint8_t Epwm_Task1Stack[EPWM_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t Epwm_Task2Stack[EPWM_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t Epwm_Task3Stack[EPWM_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t Epwm_Task4Stack[EPWM_TASK_STACK_SIZE] __attribute__((aligned(128)));

/* Task Objects */
static TaskP_Object Epwm_Task1Obj __attribute__((aligned(128)));
static TaskP_Object Epwm_Task2Obj __attribute__((aligned(128)));
static TaskP_Object Epwm_Task3Obj __attribute__((aligned(128)));
static TaskP_Object Epwm_Task4Obj __attribute__((aligned(128)));

/* Task Parameters */
static Epwm_TaskParams Epwm_Task1Params __attribute__((aligned(128)));
static Epwm_TaskParams Epwm_Task2Params __attribute__((aligned(128)));
static Epwm_TaskParams Epwm_Task3Params __attribute__((aligned(128)));
static Epwm_TaskParams Epwm_Task4Params __attribute__((aligned(128)));

/* ========================================================================== */
/*                          Function Declarations                             */
/* ========================================================================== */
static void Epwm_configureTimebase(uint32_t baseAddr, uint32_t funcClk);
static void Epwm_periodicWorkerTask(void *args);

/* ========================================================================== */
/*                            function Definitions                            */
/* ========================================================================== */

/**
 * \brief Applies a complete time-base/comparator/action-qualifier
 *        configuration to the shared EPWM instance, equivalent to the
 *        single-threaded DPL EPWM test's reference configuration.
 *        Leaves the deadband, chopper, and trip-zone submodules bypassed
 *        or disabled so only the time-base and event-trigger behavior
 *        is exercised by this SMP test.
 *
 * \param baseAddr Local EPWM register base address.
 * \param funcClk EPWM module input clock frequency in hertz.
 */
static void Epwm_configureTimebase(uint32_t baseAddr, uint32_t funcClk)
{
    EPWM_AqActionCfg aqConfig;
    uint32_t tbFreq = funcClk / EPWM_TB_FREQ_DIVISOR;
    uint32_t prdVal = (tbFreq / EPWM_OUTPUT_FREQ) / 2U;
    uint32_t compAVal = prdVal - ((EPWM_DUTY_CYCLE * prdVal) / 100U);

    EPWM_tbTimebaseClkCfg(baseAddr, tbFreq, funcClk);
    EPWM_tbPwmFreqCfg(baseAddr, tbFreq, EPWM_OUTPUT_FREQ,
                      EPWM_TB_COUNTER_DIR_UP_DOWN,
                      EPWM_SHADOW_REG_CTRL_ENABLE);
    EPWM_tbSyncDisable(baseAddr);
    EPWM_tbSetSyncOutMode(baseAddr, PWMSS_EPWM_TBCTL_SYNCOSEL_EPWMXSYNC);
    EPWM_tbSetEmulationMode(baseAddr, EPWM_TB_EMU_MODE_FREE_RUN);

    EPWM_counterComparatorCfg(baseAddr, EPWM_CC_CMP_A, compAVal,
                              EPWM_SHADOW_REG_CTRL_ENABLE,
                              EPWM_CC_CMP_LOAD_MODE_CNT_EQ_ZERO,
                              (uint32_t)TRUE);
    EPWM_counterComparatorCfg(baseAddr, EPWM_CC_CMP_B, compAVal,
                              EPWM_SHADOW_REG_CTRL_ENABLE,
                              EPWM_CC_CMP_LOAD_MODE_CNT_EQ_ZERO,
                              (uint32_t)TRUE);

    aqConfig.zeroAction     = EPWM_AQ_ACTION_DONOTHING;
    aqConfig.prdAction      = EPWM_AQ_ACTION_DONOTHING;
    aqConfig.cmpAUpAction   = EPWM_AQ_ACTION_HIGH;
    aqConfig.cmpADownAction = EPWM_AQ_ACTION_LOW;
    aqConfig.cmpBUpAction   = EPWM_AQ_ACTION_HIGH;
    aqConfig.cmpBDownAction = EPWM_AQ_ACTION_LOW;
    EPWM_aqActionOnOutputCfg(baseAddr, EPWM_OUTPUT_CH_A, &aqConfig);

    EPWM_deadbandBypass(baseAddr);
    EPWM_chopperEnable(baseAddr, (uint32_t)FALSE);
    EPWM_tzTripEventDisable(baseAddr, EPWM_TZ_EVENT_ONE_SHOT, 0U);
    EPWM_tzTripEventDisable(baseAddr, EPWM_TZ_EVENT_CYCLE_BY_CYCLE, 0U);
}

/**
 * \brief Worker task that repeatedly applies a full time-base/event-
 *        trigger configuration to the shared EPWM instance and then
 *        polls the ETFLG status register directly for the configured
 *        number of event-trigger occurrences, clearing the flag after
 *        each one. The full configure/poll/clear cycle is serialized
 *        under Epwm_InstanceMutex so no two cores ever drive the
 *        shared hardware at the same time.
 *
 * \param args Pointer to this worker's Epwm_TaskParams.
 */
static void Epwm_periodicWorkerTask(void *args)
{
    Epwm_TaskParams *p = (Epwm_TaskParams *)args;
    int32_t retVal = SystemP_SUCCESS;
    uint16_t etStatus;
    bool eventSeen;
    uint32_t waitCnt;
    uint32_t poll;
    uint32_t iter;

    if ((p == NULL) || (p->baseAddr == 0U))
    {
        DebugP_logError("[EPWM SMP] Invalid task parameters passed\r\n");
        if (p != NULL)
        {
            p->result = SystemP_FAILURE;
        }
        SemaphoreP_post(&Epwm_DoneSem);
        while (1)
        {
            ClockP_usleep(100000U);
        }
    }

    DebugP_log("[EPWM SMP] Task %u starting periodic worker on Core "
               "%u\r\n", p->taskId, (uint32_t)Armv8_getCoreId());

    for (iter = 0U; iter < p->iterations; iter++)
    {
        retVal = SemaphoreP_pend(&Epwm_InstanceMutex,
                                 SystemP_WAIT_FOREVER);
        if (retVal != SystemP_SUCCESS)
        {
            DebugP_logError("[EPWM SMP] Task %u: Failed to acquire "
                            "mutex on Core %u\r\n",
                            p->taskId, (uint32_t)Armv8_getCoreId());
            retVal = SystemP_FAILURE;
            break;
        }

        Epwm_configureTimebase(p->baseAddr, p->funcClk);

        EPWM_etIntrCfg(p->baseAddr, EPWM_ET_INTR_EVT_CNT_EQ_ZRO,
                       EPWM_ET_INTR_PERIOD_FIRST_EVT);
        EPWM_etIntrClear(p->baseAddr);
        EPWM_etIntrEnable(p->baseAddr);

        /* Poll the status flag directly for the configured number of
         * event-trigger occurrences, clearing it after each one */
        eventSeen = true;
        waitCnt = p->evtWaitCount;
        while ((waitCnt > 0U) && eventSeen)
        {
            eventSeen = false;
            for (poll = 0U; poll < EPWM_ET_POLL_LIMIT; poll++)
            {
                etStatus = EPWM_etIntrStatus(p->baseAddr);
                if ((etStatus & EPWM_ETFLG_INT_MASK) != 0U)
                {
                    EPWM_etIntrClear(p->baseAddr);
                    eventSeen = true;
                    break;
                }
            }
            waitCnt--;
        }

        EPWM_etIntrDisable(p->baseAddr);
        EPWM_etIntrClear(p->baseAddr);

        SemaphoreP_post(&Epwm_InstanceMutex);

        if (!eventSeen)
        {
            DebugP_logError("[EPWM SMP] Task %u (Core %u): Event-"
                            "trigger flag did not set enough times on "
                            "iter %u\r\n", p->taskId,
                            (uint32_t)Armv8_getCoreId(), iter);
            retVal = SystemP_FAILURE;
            break;
        }

        if (p->delayUs > 0U)
        {
            ClockP_usleep(p->delayUs);
        }
    }

    if (retVal == SystemP_SUCCESS)
    {
        DebugP_log("[EPWM SMP] Task %u completed %u periodic "
                   "iterations successfully on Core %u\r\n", p->taskId,
                   p->iterations, (uint32_t)Armv8_getCoreId());
    }

    p->result = retVal;
    SemaphoreP_post(&Epwm_DoneSem);
    while (1)
    {
        ClockP_usleep(100000U);
    }
}

/**
 * \brief Case 1: Tests periodic event-trigger status polling from four
 *        SMP cores.
 *
 * Each task configures the shared EPWM instance and polls its event flag
 * for three events per iteration. It repeats this eight times, with a
 * 500-us delay between iterations. A mutex serializes access to the
 * shared instance.
 *
 * \param args Unused.
 */
void epwm_periodic_intr_smp_main(void *args)
{
    int32_t status, i;
    TaskP_Params taskParams1, taskParams2, taskParams3, taskParams4;
    uint32_t baseAddr;
    uint32_t res1, res2, res3, res4;

    (void)args;

    baseAddr = (uint32_t)AddrTranslateP_getLocalAddr(
                   CONFIG_EPWM0_BASE_ADDR);
    DebugP_assert(baseAddr == 0U);

    status = SemaphoreP_constructMutex(&Epwm_InstanceMutex);
    DebugP_assert(SystemP_SUCCESS == status);

    status = SemaphoreP_constructCounting(&Epwm_DoneSem, 0U,
                                           EPWM_NUM_TASKS);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Configure Task parameters */
    Epwm_Task1Params.baseAddr     = baseAddr;
    Epwm_Task1Params.funcClk      = CONFIG_EPWM0_FCLK;
    Epwm_Task1Params.taskId       = 1U;
    Epwm_Task1Params.iterations   = EPWM_PERIODIC_ITERATIONS;
    Epwm_Task1Params.evtWaitCount = EPWM_PERIODIC_EVT_WAIT_COUNT;
    Epwm_Task1Params.delayUs      = EPWM_PERIODIC_DELAY_US;
    Epwm_Task1Params.result       = SystemP_FAILURE;

    Epwm_Task2Params.baseAddr     = baseAddr;
    Epwm_Task2Params.funcClk      = CONFIG_EPWM0_FCLK;
    Epwm_Task2Params.taskId       = 2U;
    Epwm_Task2Params.iterations   = EPWM_PERIODIC_ITERATIONS;
    Epwm_Task2Params.evtWaitCount = EPWM_PERIODIC_EVT_WAIT_COUNT;
    Epwm_Task2Params.delayUs      = EPWM_PERIODIC_DELAY_US;
    Epwm_Task2Params.result       = SystemP_FAILURE;

    Epwm_Task3Params.baseAddr     = baseAddr;
    Epwm_Task3Params.funcClk      = CONFIG_EPWM0_FCLK;
    Epwm_Task3Params.taskId       = 3U;
    Epwm_Task3Params.iterations   = EPWM_PERIODIC_ITERATIONS;
    Epwm_Task3Params.evtWaitCount = EPWM_PERIODIC_EVT_WAIT_COUNT;
    Epwm_Task3Params.delayUs      = EPWM_PERIODIC_DELAY_US;
    Epwm_Task3Params.result       = SystemP_FAILURE;

    Epwm_Task4Params.baseAddr     = baseAddr;
    Epwm_Task4Params.funcClk      = CONFIG_EPWM0_FCLK;
    Epwm_Task4Params.taskId       = 4U;
    Epwm_Task4Params.iterations   = EPWM_PERIODIC_ITERATIONS;
    Epwm_Task4Params.evtWaitCount = EPWM_PERIODIC_EVT_WAIT_COUNT;
    Epwm_Task4Params.delayUs      = EPWM_PERIODIC_DELAY_US;
    Epwm_Task4Params.result       = SystemP_FAILURE;

    /* Create Task 1 pinned to Core 0 */
    TaskP_Params_init(&taskParams1);
    taskParams1.name         = "EPWM_PER_T1";
    taskParams1.priority     = EPWM_TASK_PRIORITY;
    taskParams1.stack        = Epwm_Task1Stack;
    taskParams1.stackSize    = sizeof(Epwm_Task1Stack);
    taskParams1.taskMain     = Epwm_periodicWorkerTask;
    taskParams1.args         = &Epwm_Task1Params;
    taskParams1.coreAffinity = EPWM_CORE0_MASK;
    status = TaskP_construct(&Epwm_Task1Obj, &taskParams1);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 2 pinned to Core 1 */
    TaskP_Params_init(&taskParams2);
    taskParams2.name         = "EPWM_PER_T2";
    taskParams2.priority     = EPWM_TASK_PRIORITY;
    taskParams2.stack        = Epwm_Task2Stack;
    taskParams2.stackSize    = sizeof(Epwm_Task2Stack);
    taskParams2.taskMain     = Epwm_periodicWorkerTask;
    taskParams2.args         = &Epwm_Task2Params;
    taskParams2.coreAffinity = EPWM_CORE1_MASK;
    status = TaskP_construct(&Epwm_Task2Obj, &taskParams2);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 3 pinned to Core 2 */
    TaskP_Params_init(&taskParams3);
    taskParams3.name         = "EPWM_PER_T3";
    taskParams3.priority     = EPWM_TASK_PRIORITY;
    taskParams3.stack        = Epwm_Task3Stack;
    taskParams3.stackSize    = sizeof(Epwm_Task3Stack);
    taskParams3.taskMain     = Epwm_periodicWorkerTask;
    taskParams3.args         = &Epwm_Task3Params;
    taskParams3.coreAffinity = EPWM_CORE2_MASK;
    status = TaskP_construct(&Epwm_Task3Obj, &taskParams3);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 4 pinned to Core 3 */
    TaskP_Params_init(&taskParams4);
    taskParams4.name         = "EPWM_PER_T4";
    taskParams4.priority     = EPWM_TASK_PRIORITY;
    taskParams4.stack        = Epwm_Task4Stack;
    taskParams4.stackSize    = sizeof(Epwm_Task4Stack);
    taskParams4.taskMain     = Epwm_periodicWorkerTask;
    taskParams4.args         = &Epwm_Task4Params;
    taskParams4.coreAffinity = EPWM_CORE3_MASK;
    status = TaskP_construct(&Epwm_Task4Obj, &taskParams4);
    DebugP_assert(status == SystemP_SUCCESS);

    /* Wait for all tasks to complete */
    for (i = 0; i < (int32_t)EPWM_NUM_TASKS; i++)
    {
        status = SemaphoreP_pend(&Epwm_DoneSem,
                                  EPWM_JOIN_TIMEOUT_MS);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    /* Allow worker tasks to complete context switch and exit cleanly */
    ClockP_usleep(2000U);

    res1 = Epwm_Task1Params.result;
    res2 = Epwm_Task2Params.result;
    res3 = Epwm_Task3Params.result;
    res4 = Epwm_Task4Params.result;

    /* Teardown first so failed assertions do not leak tasks or objects */
    TaskP_destruct(&Epwm_Task1Obj);
    TaskP_destruct(&Epwm_Task2Obj);
    TaskP_destruct(&Epwm_Task3Obj);
    TaskP_destruct(&Epwm_Task4Obj);
    EPWM_etIntrDisable(baseAddr);
    EPWM_etIntrClear(baseAddr);
    SemaphoreP_destruct(&Epwm_InstanceMutex);
    SemaphoreP_destruct(&Epwm_DoneSem);

    /* Validate results for all 4 tasks */
    DebugP_assert(SystemP_SUCCESS == res1);
    DebugP_assert(SystemP_SUCCESS == res2);
    DebugP_assert(SystemP_SUCCESS == res3);
    DebugP_assert(SystemP_SUCCESS == res4);

    DebugP_log("All tests have passed!!\r\n");
}
