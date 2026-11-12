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
 *  \file watchdog_concurrent_smp.c
 *
 *  \brief FreeRTOS SMP example for Watchdog (WDT/RTI) driver demonstrating
 *         concurrent periodic servicing of the SAME Watchdog instance by
 *         multiple tasks running across different A53 SMP cores with
 *         mutex protection.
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
#define WATCHDOG_CLEAR_ITERATIONS         (10U)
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

/* Globals for Watchdog interrupt verification */
static volatile uint32_t Watchdog_IsrIncFlag = 0U;
static volatile uint64_t Watchdog_IsrLastCore = 0U;
static HwiP_Object       Watchdog_HwiObject;

/* ========================================================================== */
/*                          Function Declarations                             */
/* ========================================================================== */
static void Watchdog_isrCallback(void *arg);
static void Watchdog_clearWorkerTask(void *args);
void watchdog_concurrent_smp_main(void *args);

/* ========================================================================== */
/*                          Function Definitions                              */
/* ========================================================================== */

/**
 * \brief Watchdog interrupt callback to catch unexpected watchdog expiration.
 */
static void Watchdog_isrCallback(void *arg)
{
    (void)arg;
    Watchdog_IsrIncFlag++;
    Watchdog_IsrLastCore = Armv8_getCoreId();
}

/**
 * \brief Worker task function that periodically services the shared Watchdog instance.
 *        Serializes RTI key writes under mutex protection so dual-write key
 *        sequences are not interleaved between cores.
 */
static void Watchdog_clearWorkerTask(void *args)
{
    Watchdog_TaskParams *p = (Watchdog_TaskParams *)args;
    int32_t retVal = SystemP_SUCCESS;
    uint32_t iter;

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

    DebugP_log("[WATCHDOG SMP] Task %u starting clear worker on Core %u using shared instance\r\n",
               p->taskId, (uint32_t)Armv8_getCoreId());

    for (iter = 0U; iter < p->iterations; iter++)
    {
        /* Acquire mutex to safely serialize RTI key write sequence to the shared instance */
        retVal = SemaphoreP_pend(&Watchdog_InstanceMutex, SystemP_WAIT_FOREVER);
        if (retVal != SystemP_SUCCESS)
        {
            DebugP_logError("[WATCHDOG SMP] Task %u: Failed to acquire instance mutex on Core %u\r\n",
                            p->taskId, (uint32_t)Armv8_getCoreId());
            retVal = SystemP_FAILURE;
            break;
        }

        /* Service the shared Watchdog instance */
        Watchdog_clear(p->handle);

        /* Release mutex immediately following key write */
        SemaphoreP_post(&Watchdog_InstanceMutex);

        /* Verify that on-time servicing prevented any watchdog timeout ISR */
        if (Watchdog_IsrIncFlag != 0U)
        {
            DebugP_logError("[WATCHDOG SMP] Task %u on Core %u: Unexpected Watchdog ISR detected!\r\n",
                            p->taskId, (uint32_t)Armv8_getCoreId());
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
        DebugP_log("[WATCHDOG SMP] Task %u completed %u service iteration successfully on Core %u\r\n",
                   p->taskId, p->iterations, (uint32_t)Armv8_getCoreId());
    }

    p->result = retVal;
    SemaphoreP_post(&Watchdog_DoneSem);
    while (1)
    {
        ClockP_usleep(100000U);
    }
}

/**
 * \brief Concurrent periodic servicing of the SAME Watchdog instance
 *        by 4 SMP tasks running on Cores 0, 1, 2, and 3.
 *        Mutex serializes RTI key writes; counting semaphore joins tasks.
 */
void watchdog_concurrent_smp_main(void *args)
{
    int32_t status, i;
    Watchdog_Handle handle;
    TaskP_Params taskParams1, taskParams2, taskParams3, taskParams4;
    HwiP_Params hwiPrms;
    uint32_t isrCount, res1, res2, res3, res4;

    DebugP_log("[WATCHDOG SMP] Concurrent Clear Example Started ...\r\n");

    /* Obtain shared Watchdog instance opened by Drivers_open() */
    handle = gWatchdogHandle[CONFIG_WDT0];
    DebugP_assert(handle != NULL);

    /* Construct mutex for instance safety and counting semaphore for task join */
    status = SemaphoreP_constructMutex(&Watchdog_InstanceMutex);
    DebugP_assert(SystemP_SUCCESS == status);

    status = SemaphoreP_constructCounting(&Watchdog_DoneSem, 0U, 4U);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Clear watchdog and any pending interrupt before starting test */
    Watchdog_clear(handle);
    HwiP_clearInt(CONFIG_WDT0_INTR);

    /* Register Watchdog interrupt to verify that on-time servicing prevents any ISR */
    HwiP_Params_init(&hwiPrms);
    hwiPrms.intNum   = CONFIG_WDT0_INTR;
    hwiPrms.callback = Watchdog_isrCallback;
    hwiPrms.args     = NULL;
    hwiPrms.isPulse  = 1U;

    Watchdog_IsrIncFlag = 0U;
    Watchdog_IsrLastCore = 0U;
    status = HwiP_construct(&Watchdog_HwiObject, &hwiPrms);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Configure Task 1 parameters */
    Watchdog_Task1Params.handle     = handle;
    Watchdog_Task1Params.taskId     = 1U;
    Watchdog_Task1Params.iterations = WATCHDOG_CLEAR_ITERATIONS;
    Watchdog_Task1Params.delayUs    = 5000U; /* 5 ms delay */
    Watchdog_Task1Params.result     = SystemP_FAILURE;

    /* Configure Task 2 parameters */
    Watchdog_Task2Params.handle     = handle;
    Watchdog_Task2Params.taskId     = 2U;
    Watchdog_Task2Params.iterations = WATCHDOG_CLEAR_ITERATIONS;
    Watchdog_Task2Params.delayUs    = 5000U; /* 5 ms delay */
    Watchdog_Task2Params.result     = SystemP_FAILURE;

    /* Configure Task 3 parameters */
    Watchdog_Task3Params.handle     = handle;
    Watchdog_Task3Params.taskId     = 3U;
    Watchdog_Task3Params.iterations = WATCHDOG_CLEAR_ITERATIONS;
    Watchdog_Task3Params.delayUs    = 5000U; /* 5 ms delay */
    Watchdog_Task3Params.result     = SystemP_FAILURE;

    /* Configure Task 4 parameters */
    Watchdog_Task4Params.handle     = handle;
    Watchdog_Task4Params.taskId     = 4U;
    Watchdog_Task4Params.iterations = WATCHDOG_CLEAR_ITERATIONS;
    Watchdog_Task4Params.delayUs    = 5000U; /* 5 ms delay */
    Watchdog_Task4Params.result     = SystemP_FAILURE;

    /* Create Task 1 pinned to Core 0 */
    TaskP_Params_init(&taskParams1);
    taskParams1.name         = "WDT_CLR_T1";
    taskParams1.priority     = WATCHDOG_TASK_PRIORITY;
    taskParams1.stack        = Watchdog_Task1Stack;
    taskParams1.stackSize    = sizeof(Watchdog_Task1Stack);
    taskParams1.taskMain     = Watchdog_clearWorkerTask;
    taskParams1.args         = &Watchdog_Task1Params;
    taskParams1.coreAffinity = WATCHDOG_CORE0_MASK;
    status = TaskP_construct(&Watchdog_Task1Obj, &taskParams1);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 2 pinned to Core 1 */
    TaskP_Params_init(&taskParams2);
    taskParams2.name         = "WDT_CLR_T2";
    taskParams2.priority     = WATCHDOG_TASK_PRIORITY;
    taskParams2.stack        = Watchdog_Task2Stack;
    taskParams2.stackSize    = sizeof(Watchdog_Task2Stack);
    taskParams2.taskMain     = Watchdog_clearWorkerTask;
    taskParams2.args         = &Watchdog_Task2Params;
    taskParams2.coreAffinity = WATCHDOG_CORE1_MASK;
    status = TaskP_construct(&Watchdog_Task2Obj, &taskParams2);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 3 pinned to Core 2 */
    TaskP_Params_init(&taskParams3);
    taskParams3.name         = "WDT_CLR_T3";
    taskParams3.priority     = WATCHDOG_TASK_PRIORITY;
    taskParams3.stack        = Watchdog_Task3Stack;
    taskParams3.stackSize    = sizeof(Watchdog_Task3Stack);
    taskParams3.taskMain     = Watchdog_clearWorkerTask;
    taskParams3.args         = &Watchdog_Task3Params;
    taskParams3.coreAffinity = WATCHDOG_CORE2_MASK;
    status = TaskP_construct(&Watchdog_Task3Obj, &taskParams3);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 4 pinned to Core 3 */
    TaskP_Params_init(&taskParams4);
    taskParams4.name         = "WDT_CLR_T4";
    taskParams4.priority     = WATCHDOG_TASK_PRIORITY;
    taskParams4.stack        = Watchdog_Task4Stack;
    taskParams4.stackSize    = sizeof(Watchdog_Task4Stack);
    taskParams4.taskMain     = Watchdog_clearWorkerTask;
    taskParams4.args         = &Watchdog_Task4Params;
    taskParams4.coreAffinity = WATCHDOG_CORE3_MASK;
    status = TaskP_construct(&Watchdog_Task4Obj, &taskParams4);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Wait for all 4 tasks to complete using join semaphore */
    for (i = 0U; i < 4U; i++)
    {
        status = SemaphoreP_pend(&Watchdog_DoneSem, WATCHDOG_JOIN_TIMEOUT_MS);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    /* Allow worker tasks to complete context switch and exit cleanly */
    ClockP_usleep(2000U);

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

    /* Verify NO watchdog interrupt occurred during valid servicing across SMP cores */
    DebugP_assert(0U == isrCount);

    /* Validate results for all 4 tasks */
    DebugP_assert(SystemP_SUCCESS == res1);
    DebugP_assert(SystemP_SUCCESS == res2);
    DebugP_assert(SystemP_SUCCESS == res3);
    DebugP_assert(SystemP_SUCCESS == res4);

    DebugP_log("All tests have passed!!\r\n");
}

