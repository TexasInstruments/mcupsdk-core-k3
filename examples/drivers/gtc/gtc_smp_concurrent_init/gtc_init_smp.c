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
 *  \file gtc_init_smp.c
 *
 *  \brief Tests concurrent GTC initialization from four FreeRTOS SMP cores.
 *
 *  Four worker tasks each call GTC_init() repeatedly. An application mutex
 *  serializes each initialization call. The test verifies that all calls
 *  succeed and that the free-running GTC counter advances during the test.
 */

/* ========================================================================== */
/*                             Include Files                                  */
/* ========================================================================== */
#include <stdio.h>
#include <inttypes.h>
#include <drivers/gtc.h>
#include <drivers/soc.h>
#include "ti_drivers_config.h"
#include "ti_drivers_open_close.h"
#include "ti_board_open_close.h"
#include <kernel/dpl/DebugP.h>
#include <kernel/dpl/ClockP.h>
#include <kernel/dpl/TaskP.h>
#include <kernel/dpl/SemaphoreP.h>
#include "FreeRTOS.h"
#include "task.h"

/* Core ID query function for A53 SMP */
extern uint64_t Armv8_getCoreId(void);

/* ========================================================================== */
/*                           Macros & Defines                                 */
/* ========================================================================== */
#define GTC_TASK_STACK_SIZE                 (8U * 1024U)
#define GTC_TASK_PRIORITY                   (3U)
#define GTC_NUM_TASKS                       (4U)
#define GTC_INIT_ITERATIONS                 (20U)
#define GTC_INIT_DELAY_US                   (200U)
#define GTC_JOIN_TIMEOUT_MS                 (30000U)
#define GTC_CORE0_MASK                      (1U << 0)
#define GTC_CORE1_MASK                      (1U << 1)
#define GTC_CORE2_MASK                      (1U << 2)
#define GTC_CORE3_MASK                      (1U << 3)

/* ========================================================================== */
/*                              Structures                                    */
/* ========================================================================== */

/**
 * \brief Parameters passed to each SMP worker task exercising the shared
 *        GTC counter.
 */
typedef struct {
    uint32_t          taskId;       /**< Unique task ID (1 - 4) */
    uint32_t          iterations;   /**< Number of operations/rounds to run */
    uint32_t          delayUs;      /**< Delay between operations, in us */
    uint64_t          clkRate;      /**< GTC clock rate in Hz (read-only) */
    volatile int32_t  result;       /**< Execution result status */
    volatile uint64_t sample;       /**< Counter value or measurement */
} Gtc_TaskParams;

/* ========================================================================== */
/*                            Global Variables                                */
/* ========================================================================== */

/**
 * \brief Synchronization objects:
 * - Gtc_InstanceMutex: Mutex serializing the shared GTC_init() sequence
 *   issued concurrently by all 4 worker tasks.
 * - Gtc_DoneSem: Counting semaphore to join worker task completion.
 */
static SemaphoreP_Object Gtc_InstanceMutex;
static SemaphoreP_Object Gtc_DoneSem;

/* Task Stacks */
static uint8_t Gtc_Task1Stack[GTC_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t Gtc_Task2Stack[GTC_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t Gtc_Task3Stack[GTC_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t Gtc_Task4Stack[GTC_TASK_STACK_SIZE] __attribute__((aligned(128)));

/* Task Objects */
static TaskP_Object Gtc_Task1Obj __attribute__((aligned(128)));
static TaskP_Object Gtc_Task2Obj __attribute__((aligned(128)));
static TaskP_Object Gtc_Task3Obj __attribute__((aligned(128)));
static TaskP_Object Gtc_Task4Obj __attribute__((aligned(128)));

/* Task Parameters */
static Gtc_TaskParams Gtc_Task1Params __attribute__((aligned(128)));
static Gtc_TaskParams Gtc_Task2Params __attribute__((aligned(128)));
static Gtc_TaskParams Gtc_Task3Params __attribute__((aligned(128)));
static Gtc_TaskParams Gtc_Task4Params __attribute__((aligned(128)));

/* ========================================================================== */
/*                          Function Declarations                             */
/* ========================================================================== */
static void Gtc_initWorkerTask(void *args);

/* ========================================================================== */
/*                          Function Definitions                              */
/* ========================================================================== */

/**
 * \brief Repeatedly initializes the shared GTC instance from one SMP core.
 *
 * Each GTC_init() call is protected by the application mutex. The worker
 * records the counter after all of its initialization calls succeed.
 *
 * \param args Pointer to this worker's Gtc_TaskParams.
 */
static void Gtc_initWorkerTask(void *args)
{
    Gtc_TaskParams *p = (Gtc_TaskParams *)args;
    int32_t retVal = SystemP_SUCCESS;
    uint32_t iter;

    DebugP_log("[GTC SMP] Task %u starting init worker on Core %u\r\n",
               p->taskId, (uint32_t)Armv8_getCoreId());

    for (iter = 0U; iter < p->iterations; iter++)
    {
        /* Serialize the shared FID and enable-register sequence. */
        retVal = SemaphoreP_pend(&Gtc_InstanceMutex, SystemP_WAIT_FOREVER);
        if (retVal != SystemP_SUCCESS)
        {
            DebugP_logError("[GTC SMP] Task %u: Failed to acquire mutex "
                            "on Core %u\r\n",
                            p->taskId, (uint32_t)Armv8_getCoreId());
            retVal = SystemP_FAILURE;
            break;
        }

        retVal = GTC_init();

        /* Release mutex immediately following the init sequence */
        SemaphoreP_post(&Gtc_InstanceMutex);

        if (retVal != SystemP_SUCCESS)
        {
            DebugP_logError("[GTC SMP] Task %u: GTC_init() failed on "
                            "Core %u\r\n",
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
        p->sample = GTC_getCount64();
        DebugP_log("[GTC SMP] Task %u completed %u init iterations on "
                   "Core %u\r\n",
                   p->taskId, p->iterations, (uint32_t)Armv8_getCoreId());
    }

    p->result = retVal;
    SemaphoreP_post(&Gtc_DoneSem);
    while (1)
    {
        ClockP_usleep(100000U);
    }
}

/**
 * \brief Tests concurrent GTC initialization on four SMP cores.
 *
 * Records a baseline counter value, starts one worker on each core, and
 * checks that every initialization succeeds and that the counter advances.
 *
 * \param args Unused.
 */
void gtc_init_smp_main(void *args)
{
    int32_t status, i;
    TaskP_Params taskParams1, taskParams2, taskParams3, taskParams4;
    uint64_t gtcCount0, gtcCount1;
    uint32_t res1, res2, res3, res4;

    /* Construct mutex and join semaphore */
    status = SemaphoreP_constructMutex(&Gtc_InstanceMutex);
    DebugP_assert(SystemP_SUCCESS == status);

    status = SemaphoreP_constructCounting(&Gtc_DoneSem, 0U,
                                           GTC_NUM_TASKS);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Establish a known baseline before starting concurrent init */
    status = GTC_init();
    DebugP_assert(SystemP_SUCCESS == status);
    gtcCount0 = GTC_getCount64();

    /* Configure Task parameters */
    Gtc_Task1Params.taskId     = 1U;
    Gtc_Task1Params.iterations = GTC_INIT_ITERATIONS;
    Gtc_Task1Params.delayUs    = GTC_INIT_DELAY_US;
    Gtc_Task1Params.result     = SystemP_FAILURE;

    Gtc_Task2Params.taskId     = 2U;
    Gtc_Task2Params.iterations = GTC_INIT_ITERATIONS;
    Gtc_Task2Params.delayUs    = GTC_INIT_DELAY_US;
    Gtc_Task2Params.result     = SystemP_FAILURE;

    Gtc_Task3Params.taskId     = 3U;
    Gtc_Task3Params.iterations = GTC_INIT_ITERATIONS;
    Gtc_Task3Params.delayUs    = GTC_INIT_DELAY_US;
    Gtc_Task3Params.result     = SystemP_FAILURE;

    Gtc_Task4Params.taskId     = 4U;
    Gtc_Task4Params.iterations = GTC_INIT_ITERATIONS;
    Gtc_Task4Params.delayUs    = GTC_INIT_DELAY_US;
    Gtc_Task4Params.result     = SystemP_FAILURE;

    /* Create Task 1 pinned to Core 0 */
    TaskP_Params_init(&taskParams1);
    taskParams1.name         = "GTC_INIT_T1";
    taskParams1.priority     = GTC_TASK_PRIORITY;
    taskParams1.stack        = Gtc_Task1Stack;
    taskParams1.stackSize    = sizeof(Gtc_Task1Stack);
    taskParams1.taskMain     = Gtc_initWorkerTask;
    taskParams1.args         = &Gtc_Task1Params;
    taskParams1.coreAffinity = GTC_CORE0_MASK;
    status = TaskP_construct(&Gtc_Task1Obj, &taskParams1);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 2 pinned to Core 1 */
    TaskP_Params_init(&taskParams2);
    taskParams2.name         = "GTC_INIT_T2";
    taskParams2.priority     = GTC_TASK_PRIORITY;
    taskParams2.stack        = Gtc_Task2Stack;
    taskParams2.stackSize    = sizeof(Gtc_Task2Stack);
    taskParams2.taskMain     = Gtc_initWorkerTask;
    taskParams2.args         = &Gtc_Task2Params;
    taskParams2.coreAffinity = GTC_CORE1_MASK;
    status = TaskP_construct(&Gtc_Task2Obj, &taskParams2);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 3 pinned to Core 2 */
    TaskP_Params_init(&taskParams3);
    taskParams3.name         = "GTC_INIT_T3";
    taskParams3.priority     = GTC_TASK_PRIORITY;
    taskParams3.stack        = Gtc_Task3Stack;
    taskParams3.stackSize    = sizeof(Gtc_Task3Stack);
    taskParams3.taskMain     = Gtc_initWorkerTask;
    taskParams3.args         = &Gtc_Task3Params;
    taskParams3.coreAffinity = GTC_CORE2_MASK;
    status = TaskP_construct(&Gtc_Task3Obj, &taskParams3);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 4 pinned to Core 3 */
    TaskP_Params_init(&taskParams4);
    taskParams4.name         = "GTC_INIT_T4";
    taskParams4.priority     = GTC_TASK_PRIORITY;
    taskParams4.stack        = Gtc_Task4Stack;
    taskParams4.stackSize    = sizeof(Gtc_Task4Stack);
    taskParams4.taskMain     = Gtc_initWorkerTask;
    taskParams4.args         = &Gtc_Task4Params;
    taskParams4.coreAffinity = GTC_CORE3_MASK;
    status = TaskP_construct(&Gtc_Task4Obj, &taskParams4);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Wait for all tasks to complete */
    for (i = 0; i < (int32_t)GTC_NUM_TASKS; i++)
    {
        status = SemaphoreP_pend(&Gtc_DoneSem, GTC_JOIN_TIMEOUT_MS);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    /* Allow worker tasks to complete context switch and exit cleanly */
    ClockP_usleep(2000U);

    gtcCount1 = GTC_getCount64();
    res1 = Gtc_Task1Params.result;
    res2 = Gtc_Task2Params.result;
    res3 = Gtc_Task3Params.result;
    res4 = Gtc_Task4Params.result;

    /* Teardown first so failed assertions do not leak tasks or objects */
    TaskP_destruct(&Gtc_Task1Obj);
    TaskP_destruct(&Gtc_Task2Obj);
    TaskP_destruct(&Gtc_Task3Obj);
    TaskP_destruct(&Gtc_Task4Obj);
    SemaphoreP_destruct(&Gtc_InstanceMutex);
    SemaphoreP_destruct(&Gtc_DoneSem);

    DebugP_log("[GTC SMP] Concurrent init: counter advanced from %"
               PRIu64 " to %" PRIu64 "\r\n", gtcCount0, gtcCount1);

    /* Concurrent re-init must not reset or stall the free-running counter */
    DebugP_assert(gtcCount0 < gtcCount1);

    /* Validate results for all 4 tasks */
    DebugP_assert(SystemP_SUCCESS == res1);
    DebugP_assert(SystemP_SUCCESS == res2);
    DebugP_assert(SystemP_SUCCESS == res3);
    DebugP_assert(SystemP_SUCCESS == res4);

    DebugP_log("All tests have passed!!\r\n");
}
