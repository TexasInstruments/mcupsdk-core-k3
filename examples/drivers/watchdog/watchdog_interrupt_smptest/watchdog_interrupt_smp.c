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
 *  \file watchdog_interrupt_smp.c
 *
 *  \brief FreeRTOS SMP example for Watchdog (WDT/RTI) driver demonstrating
 *         Watchdog interrupt and NMI handling across 4 A53 SMP cores on
 *         the SAME Watchdog instance with mutex and semaphore synchronization.
 */

/* ========================================================================== */
/*                             Include Files                                  */
/* ========================================================================== */
#include <stdio.h>
#include <inttypes.h>
#include <string.h>
#include <drivers/watchdog.h>
#include "ti_drivers_config.h"
#include "ti_drivers_open_close.h"
#include "ti_board_open_close.h"
#include <kernel/dpl/DebugP.h>
#include <kernel/dpl/ClockP.h>
#include <kernel/dpl/TaskP.h>
#include <kernel/dpl/SemaphoreP.h>
#include <kernel/dpl/HwiP.h>
#include "FreeRTOS.h"
#include "task.h"
#include "watchdog_config.h"

/* Core ID query function for A53 SMP */
extern uint64_t Armv8_getCoreId(void);

/* ========================================================================== */
/*                           Macros & Defines                                 */
/* ========================================================================== */
#define WATCHDOG_TASK_STACK_SIZE          (8U * 1024U)
#define WATCHDOG_TASK_PRIORITY            (3U)
#define WATCHDOG_JOIN_TIMEOUT_MS          (30000U)
#define WATCHDOG_CORE0_MASK               (1U << 0)
#define WATCHDOG_CORE1_MASK               (1U << 1)
#define WATCHDOG_CORE2_MASK               (1U << 2)
#define WATCHDOG_CORE3_MASK               (1U << 3)

/* ========================================================================== */
/*                              Structures                                    */
/* ========================================================================== */

/**
 * \brief Parameters passed to each SMP worker task.
 */
typedef struct {
    Watchdog_Handle   handle;       /**< Shared Watchdog driver handle */
    uint32_t          taskId;       /**< Unique task ID (1 - 4) */
    uint32_t          iterations;   /**< Number of operations to execute */
    uint32_t          delayUs;      /**< Delay between operations in microseconds */
    volatile int32_t  result;       /**< Execution result status */
} Watchdog_TaskParams;

/* ========================================================================== */
/*                            Global Variables                                */
/* ========================================================================== */

/**
 * \brief Synchronization objects:
 * - Watchdog_InstanceMutex: Mutex to serialize access to the shared Watchdog instance.
 * - Watchdog_DoneSem: Counting semaphore to synchronize worker task completion.
 */
static SemaphoreP_Object Watchdog_InstanceMutex;
static SemaphoreP_Object Watchdog_DoneSem;

/* Task Stacks */
static uint8_t Watchdog_Task1Stack[WATCHDOG_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t Watchdog_Task2Stack[WATCHDOG_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t Watchdog_Task3Stack[WATCHDOG_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t Watchdog_Task4Stack[WATCHDOG_TASK_STACK_SIZE] __attribute__((aligned(128)));

/* Task Objects */
static TaskP_Object Watchdog_Task1Obj __attribute__((aligned(128)));
static TaskP_Object Watchdog_Task2Obj __attribute__((aligned(128)));
static TaskP_Object Watchdog_Task3Obj __attribute__((aligned(128)));
static TaskP_Object Watchdog_Task4Obj __attribute__((aligned(128)));

/* Task Parameters */
static Watchdog_TaskParams Watchdog_Task1Params __attribute__((aligned(128)));
static Watchdog_TaskParams Watchdog_Task2Params __attribute__((aligned(128)));
static Watchdog_TaskParams Watchdog_Task3Params __attribute__((aligned(128)));
static Watchdog_TaskParams Watchdog_Task4Params __attribute__((aligned(128)));

/* Globals for Watchdog interrupt/ISR testing */
static volatile uint32_t Watchdog_IsrIncFlag = 0U;
static volatile uint64_t Watchdog_IsrLastCore = 0U;
static Watchdog_Handle   Watchdog_DriverHandle = NULL;
static HwiP_Object       Watchdog_HwiObject;

/* ========================================================================== */
/*                          Function Declarations                             */
/* ========================================================================== */
static void Watchdog_isrCallback(void *arg);
static void Watchdog_interruptWorkerTask(void *args);
void watchdog_interrupt_smp_main(void *args);

/* ========================================================================== */
/*                          Function Definitions                              */
/* ========================================================================== */

/**
 * \brief Watchdog interrupt callback for SMP interrupt mode test.
 *        Increments the global counter `Watchdog_IsrIncFlag` and records the core ID.
 *        For the first two invocations, the ISR clears the watchdog so it can trigger repeatedly.
 */
static void Watchdog_isrCallback(void *arg)
{
    (void)arg;
    Watchdog_IsrIncFlag++;
    Watchdog_IsrLastCore = Armv8_getCoreId();

    /* Clear the watchdog for the expirations to allow observing repeated NMIs/interrupts */
    if (Watchdog_IsrIncFlag <= 3U)
    {
        if (Watchdog_DriverHandle == NULL)
        {
            Watchdog_DriverHandle = gWatchdogHandle[CONFIG_WDT0];
        }
        if (Watchdog_DriverHandle != NULL)
        {
            Watchdog_clear(Watchdog_DriverHandle);
        }
    }
}

/**
 * \brief Worker task function for interrupt mode test running on an SMP core.
 *        - Task 1 (Core 0): Clears watchdog once to establish a clean starting baseline.
 *        - All tasks: Run concurrently across Cores 0, 1, 2, and 3, monitoring that
 *          the watchdog timer expires and the ISR is serviced (observing Watchdog_IsrIncFlag >= 3U).
 */
static void Watchdog_interruptWorkerTask(void *args)
{
    Watchdog_TaskParams *p = (Watchdog_TaskParams *)args;
    uint64_t t0, dt;
    uint64_t timeoutUs;
    uint64_t expectedTimeUs;
    uint32_t expTimeMs;

    if ((p == NULL) || (p->handle == NULL))
    {
        DebugP_logError("[WATCHDOG SMP] Invalid task parameters passed\r\n");
        if (p != NULL)
        {
            p->result = SystemP_FAILURE;
        }
        SemaphoreP_post(&Watchdog_DoneSem);
        while (1)
        {
            ClockP_usleep(100000U);
        }
    }

    DebugP_log("[WATCHDOG SMP] Task %u starting interrupt worker on Core %u using shared instance\r\n",
               p->taskId, (uint32_t)Armv8_getCoreId());

    /* Task 1 (Core 0) resets the watchdog to start timing from a known baseline */
    if (p->taskId == 1U)
    {
        SemaphoreP_pend(&Watchdog_InstanceMutex, SystemP_WAIT_FOREVER);
        Watchdog_clear(p->handle);
        SemaphoreP_post(&Watchdog_InstanceMutex);
    }

    expTimeMs = gWatchdogParams[CONFIG_WDT0].expirationTime;
    if (expTimeMs == 0U)
    {
        expTimeMs = 1000U;
    }
    expectedTimeUs = (uint64_t)expTimeMs * 3ULL * 1000ULL;
    /* Upper timeout for wait loop: expirations with 120% allowable upper margin + margin */
    timeoutUs = (expectedTimeUs * 13ULL) / 10ULL;

    t0 = ClockP_getTimeUsec();
    while ((Watchdog_IsrIncFlag < 3U) &&
           ((ClockP_getTimeUsec() - t0) < timeoutUs))
    {
        ClockP_usleep(2000U);
    }
    dt = ClockP_getTimeUsec() - t0;

    if (Watchdog_IsrIncFlag >= 3U)
    {
        /* Check lower margin: expirations must not happen too early (< 70% of expected time) */
        if (dt < ((expectedTimeUs * 7ULL) / 10ULL))
        {
            DebugP_logError("[WATCHDOG SMP] Task %u on Core %u: Timeout fired too early (dt = %llu us < 70%% of %llu us)\r\n",
                            p->taskId, (uint32_t)Armv8_getCoreId(), dt, expectedTimeUs);
            p->result = SystemP_FAILURE;
        }
        /* Check upper margin: expirations must not happen too late (> 120% of expected time) */
        else if (dt > ((expectedTimeUs * 12ULL) / 10ULL))
        {
            DebugP_logError("[WATCHDOG SMP] Task %u on Core %u: Timeout fired too late (dt = %llu us > 120%% of %llu us)\r\n",
                            p->taskId, (uint32_t)Armv8_getCoreId(), dt, expectedTimeUs);
            p->result = SystemP_FAILURE;
        }
        else
        {
            DebugP_log("[WATCHDOG SMP] Task %u on Core %u confirmed %u Watchdog ISR occurrences in %llu us\r\n",
                       p->taskId, (uint32_t)Armv8_getCoreId(), Watchdog_IsrIncFlag, dt);
            p->result = SystemP_SUCCESS;
        }
    }
    else
    {
        DebugP_logError("[WATCHDOG SMP] Task %u on Core %u timed out waiting for Watchdog ISR (observed: %u)\r\n",
                        p->taskId, (uint32_t)Armv8_getCoreId(), Watchdog_IsrIncFlag);
        p->result = SystemP_FAILURE;
    }

    SemaphoreP_post(&Watchdog_DoneSem);
    while (1)
    {
        ClockP_usleep(100000U);
    }
}

/**
 * \brief Functional Watchdog Interrupt / NMI Verification across 4 SMP Cores.
 *        Installs an ISR on CONFIG_WDT0_INTR, allows the watchdog to expire,
 *        verifies ISR execution and re-clearing while 4 tasks run concurrently
 *        pinned to Cores 0, 1, 2, and 3.
 */
void watchdog_interrupt_smp_main(void *args)
{
    int32_t status, i;
    Watchdog_Handle handle;
    HwiP_Params hwiPrms;
    TaskP_Params taskParams1, taskParams2, taskParams3, taskParams4;
    uint32_t res1, res2, res3, res4;
    uint32_t isrCount, expTimeMs;
    uint64_t tStart, totalElapsedUs, expectedTimeUs;

    DebugP_log("[WATCHDOG SMP] Interrupt Mode Example Started ...\r\n");

    /* Obtain shared Watchdog instance */
    handle = gWatchdogHandle[CONFIG_WDT0];
    DebugP_assert(handle != NULL);
    Watchdog_DriverHandle = handle;

    /* Construct mutex and counting semaphore */
    status = SemaphoreP_constructMutex(&Watchdog_InstanceMutex);
    DebugP_assert(SystemP_SUCCESS == status);

    status = SemaphoreP_constructCounting(&Watchdog_DoneSem, 0U, 4U);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Register Watchdog interrupt */
    HwiP_Params_init(&hwiPrms);
    hwiPrms.intNum   = CONFIG_WDT0_INTR;
    hwiPrms.eventId  = CONFIG_WDT0_EVENT_ID;
    hwiPrms.callback = &Watchdog_isrCallback;
    hwiPrms.isPulse  = 1U;

    Watchdog_IsrIncFlag = 0U;
    Watchdog_IsrLastCore = 0U;
    status = HwiP_construct(&Watchdog_HwiObject, &hwiPrms);
    DebugP_assert(SystemP_SUCCESS == status);

    DebugP_log("[WATCHDOG SMP] Interrupt Mode Test: Waiting for Watchdog expirations across SMP cores\r\n");

    /* Record start time to validate upper and lower time margins across expirations */
    tStart = ClockP_getTimeUsec();

    /* Configure Task 1 parameters */
    Watchdog_Task1Params.handle     = handle;
    Watchdog_Task1Params.taskId     = 1U;
    Watchdog_Task1Params.iterations = 3U;
    Watchdog_Task1Params.delayUs    = 0U;
    Watchdog_Task1Params.result     = SystemP_FAILURE;

    /* Configure Task 2 parameters */
    Watchdog_Task2Params.handle     = handle;
    Watchdog_Task2Params.taskId     = 2U;
    Watchdog_Task2Params.iterations = 3U;
    Watchdog_Task2Params.delayUs    = 0U;
    Watchdog_Task2Params.result     = SystemP_FAILURE;

    /* Configure Task 3 parameters */
    Watchdog_Task3Params.handle     = handle;
    Watchdog_Task3Params.taskId     = 3U;
    Watchdog_Task3Params.iterations = 3U;
    Watchdog_Task3Params.delayUs    = 0U;
    Watchdog_Task3Params.result     = SystemP_FAILURE;

    /* Configure Task 4 parameters */
    Watchdog_Task4Params.handle     = handle;
    Watchdog_Task4Params.taskId     = 4U;
    Watchdog_Task4Params.iterations = 3U;
    Watchdog_Task4Params.delayUs    = 0U;
    Watchdog_Task4Params.result     = SystemP_FAILURE;

    /* Create Task 1 pinned to Core 0 */
    TaskP_Params_init(&taskParams1);
    taskParams1.name         = "WDT_ISR_T1";
    taskParams1.priority     = WATCHDOG_TASK_PRIORITY;
    taskParams1.stack        = Watchdog_Task1Stack;
    taskParams1.stackSize    = sizeof(Watchdog_Task1Stack);
    taskParams1.taskMain     = Watchdog_interruptWorkerTask;
    taskParams1.args         = &Watchdog_Task1Params;
    taskParams1.coreAffinity = WATCHDOG_CORE0_MASK;
    status = TaskP_construct(&Watchdog_Task1Obj, &taskParams1);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 2 pinned to Core 1 */
    TaskP_Params_init(&taskParams2);
    taskParams2.name         = "WDT_ISR_T2";
    taskParams2.priority     = WATCHDOG_TASK_PRIORITY;
    taskParams2.stack        = Watchdog_Task2Stack;
    taskParams2.stackSize    = sizeof(Watchdog_Task2Stack);
    taskParams2.taskMain     = Watchdog_interruptWorkerTask;
    taskParams2.args         = &Watchdog_Task2Params;
    taskParams2.coreAffinity = WATCHDOG_CORE1_MASK;
    status = TaskP_construct(&Watchdog_Task2Obj, &taskParams2);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 3 pinned to Core 2 */
    TaskP_Params_init(&taskParams3);
    taskParams3.name         = "WDT_ISR_T3";
    taskParams3.priority     = WATCHDOG_TASK_PRIORITY;
    taskParams3.stack        = Watchdog_Task3Stack;
    taskParams3.stackSize    = sizeof(Watchdog_Task3Stack);
    taskParams3.taskMain     = Watchdog_interruptWorkerTask;
    taskParams3.args         = &Watchdog_Task3Params;
    taskParams3.coreAffinity = WATCHDOG_CORE2_MASK;
    status = TaskP_construct(&Watchdog_Task3Obj, &taskParams3);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 4 pinned to Core 3 */
    TaskP_Params_init(&taskParams4);
    taskParams4.name         = "WDT_ISR_T4";
    taskParams4.priority     = WATCHDOG_TASK_PRIORITY;
    taskParams4.stack        = Watchdog_Task4Stack;
    taskParams4.stackSize    = sizeof(Watchdog_Task4Stack);
    taskParams4.taskMain     = Watchdog_interruptWorkerTask;
    taskParams4.args         = &Watchdog_Task4Params;
    taskParams4.coreAffinity = WATCHDOG_CORE3_MASK;
    status = TaskP_construct(&Watchdog_Task4Obj, &taskParams4);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Wait for all 4 tasks to complete */
    for (i = 0U; i < 4U; i++)
    {
        status = SemaphoreP_pend(&Watchdog_DoneSem, WATCHDOG_JOIN_TIMEOUT_MS);
        DebugP_assert(SystemP_SUCCESS == status);
    }
    totalElapsedUs = ClockP_getTimeUsec() - tStart;

    isrCount = Watchdog_IsrIncFlag;
    res1 = Watchdog_Task1Params.result;
    res2 = Watchdog_Task2Params.result;
    res3 = Watchdog_Task3Params.result;
    res4 = Watchdog_Task4Params.result;

    /* Teardown first so failed assertions do not leak tasks or sync objects */
    TaskP_destruct(&Watchdog_Task1Obj);
    TaskP_destruct(&Watchdog_Task2Obj);
    TaskP_destruct(&Watchdog_Task3Obj);
    TaskP_destruct(&Watchdog_Task4Obj);
    HwiP_destruct(&Watchdog_HwiObject);
    SemaphoreP_destruct(&Watchdog_InstanceMutex);
    SemaphoreP_destruct(&Watchdog_DoneSem);

    /* Verify ISR fired expected number of times */
    DebugP_log("[WATCHDOG SMP] Observed %u Watchdog ISR occurrences in %llu us (last ISR on Core %u)\r\n",
               isrCount, totalElapsedUs, (uint32_t)Watchdog_IsrLastCore);
    DebugP_assert(isrCount >= 3U);

    /* Validate upper and lower time margins matching test_watchdog.c (70% - 120%) */
    expTimeMs = gWatchdogParams[CONFIG_WDT0].expirationTime;
    if (expTimeMs == 0U)
    {
        expTimeMs = 1000U;
    }
    expectedTimeUs = (uint64_t)expTimeMs * 3ULL * 1000ULL;

    DebugP_assert(totalElapsedUs >= ((expectedTimeUs * 7ULL) / 10ULL));
    DebugP_assert(totalElapsedUs <= ((expectedTimeUs * 12ULL) / 10ULL));

    /* Validate results for all 4 tasks */
    DebugP_assert(SystemP_SUCCESS == res1);
    DebugP_assert(SystemP_SUCCESS == res2);
    DebugP_assert(SystemP_SUCCESS == res3);
    DebugP_assert(SystemP_SUCCESS == res4);

    DebugP_log("All tests have passed!!\r\n");
}

