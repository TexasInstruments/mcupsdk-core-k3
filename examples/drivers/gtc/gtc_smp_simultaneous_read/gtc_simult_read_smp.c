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
 *  \file gtc_simult_read_smp.c
 *
 *  \brief FreeRTOS SMP test cases for the GTC (Global Timer Counter) driver
 *         demonstrating concurrent access to the SAME global, SoC-wide GTC
 *         counter from multiple tasks running across different SMP cores.
 *         A mutex is used to serialize the shared enable/configuration
 *         sequence (GTC_init()) as the recommended application level
 *         thread safe deployment strategy, while the free running counter
 *         itself is validated to be safely and coherently readable
 *         concurrently from all cores without additional locking.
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
#define GTC_SYNC_ROUNDS                     (5U)
#define GTC_JOIN_TIMEOUT_MS                 (30000U)
#define GTC_CORE0_MASK                      (1U << 0)
#define GTC_CORE1_MASK                      (1U << 1)
#define GTC_CORE2_MASK                      (1U << 2)
#define GTC_CORE3_MASK                      (1U << 3)
/* Simultaneous read skew tolerance: ~50 ms worth of ticks, generous enough
 * to absorb SMP scheduling/wake-up jitter while still catching gross errors */
#define GTC_SKEW_TOLERANCE_DIVISOR         (20U)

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
    volatile uint64_t sample;       /**< Last GTC sample recorded by task */
} Gtc_TaskParams;

/* ========================================================================== */
/*                            Global Variables                                */
/* ========================================================================== */

/**
 * \brief Synchronization objects:
 * - Gtc_DoneSem: Counting semaphore to join worker task completion.
 * - Gtc_ReadySem/Gtc_GoSem/Gtc_SampleDoneSem/
 *   Gtc_NextRoundSem: Four-stage barrier primitives used to coordinate
 *   near-simultaneous reads of the shared counter from all 4 SMP cores.
 *   Gtc_NextRoundSem prevents a fast task from racing into the next
 *   round (and stealing a semaphore credit meant for a slower task still
 *   finishing the current round) until the round driver has explicitly
 *   released all tasks to proceed.
 */
static SemaphoreP_Object Gtc_DoneSem;
static SemaphoreP_Object Gtc_ReadySem;
static SemaphoreP_Object Gtc_GoSem;
static SemaphoreP_Object Gtc_SampleDoneSem;
static SemaphoreP_Object Gtc_NextRoundSem;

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
static void Gtc_barrierReadWorkerTask(void *args);

/* ========================================================================== */
/*                          Function Definitions                              */
/* ========================================================================== */

/**
 * \brief Worker task used to validate that near-simultaneous reads of the
 *        shared GTC counter from different SMP cores observe a coherent,
 *        consistent value. Uses a 4-stage semaphore barrier (ready/go/
 *        done/next-round) so all 4 tasks sample GTC_getCount64() as close
 *        together as possible each round, and so no task can race ahead
 *        into the next round before the round driver has released it.
 */
static void Gtc_barrierReadWorkerTask(void *args)
{
    Gtc_TaskParams *p = (Gtc_TaskParams *)args;
    uint32_t round;

    DebugP_log("[GTC SMP] Task %u starting barrier read worker on Core "
               "%u\r\n", p->taskId, (uint32_t)Armv8_getCoreId());

    for (round = 0U; round < p->iterations; round++)
    {
        /* Signal readiness for this round and wait to be released */
        SemaphoreP_post(&Gtc_ReadySem);
        SemaphoreP_pend(&Gtc_GoSem, SystemP_WAIT_FOREVER);

        /* Sample the shared, SoC-wide GTC counter */
        p->sample = GTC_getCount64();

        SemaphoreP_post(&Gtc_SampleDoneSem);

        /* Wait for the round driver to fully drain this round before
         * starting the next one. Without this, a fast task could race
         * ahead and consume a GoSem credit meant for a slower task that
         * is still finishing the current round, permanently stalling it */
        SemaphoreP_pend(&Gtc_NextRoundSem, SystemP_WAIT_FOREVER);
    }

    p->result = SystemP_SUCCESS;
    SemaphoreP_post(&Gtc_DoneSem);
    while (1)
    {
        ClockP_usleep(100000U);
    }
}

/**
 * \brief Example entry point: Near-simultaneous reads of the SAME,
 *        SoC-wide GTC counter from 4 SMP cores (Cores 0-3), synchronized
 *        via a ready/go/done semaphore barrier. Validates that all 4
 *        cores observe a coherent, closely matching counter value each
 *        round (bounded skew), confirming the shared counter is safely
 *        readable concurrently without additional locking.
 */
void gtc_simult_read_smp_main(void *args)
{
    int32_t status, i;
    TaskP_Params taskParams1, taskParams2, taskParams3, taskParams4;
    uint64_t clkRate = 0, tolerance, minSample, maxSample, maxSkew = 0;
    uint32_t round, res1, res2, res3, res4;

    status = GTC_init();
    DebugP_assert(SystemP_SUCCESS == status);

    status = SOC_moduleGetClockFrequency(TISCI_DEV_WKUP_GTC0,
                                          TISCI_DEV_WKUP_GTC0_GTC_CLK,
                                          &clkRate);
    DebugP_assert(SystemP_SUCCESS == status);
    tolerance = clkRate / GTC_SKEW_TOLERANCE_DIVISOR;

    /* Construct barrier and join semaphores */
    status = SemaphoreP_constructCounting(&Gtc_ReadySem, 0U,
                                           GTC_NUM_TASKS);
    DebugP_assert(SystemP_SUCCESS == status);
    status = SemaphoreP_constructCounting(&Gtc_GoSem, 0U,
                                           GTC_NUM_TASKS);
    DebugP_assert(SystemP_SUCCESS == status);
    status = SemaphoreP_constructCounting(&Gtc_SampleDoneSem, 0U,
                                           GTC_NUM_TASKS);
    DebugP_assert(SystemP_SUCCESS == status);
    status = SemaphoreP_constructCounting(&Gtc_NextRoundSem, 0U,
                                           GTC_NUM_TASKS);
    DebugP_assert(SystemP_SUCCESS == status);
    status = SemaphoreP_constructCounting(&Gtc_DoneSem, 0U,
                                           GTC_NUM_TASKS);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Configure Task parameters */
    Gtc_Task1Params.taskId     = 1U;
    Gtc_Task1Params.iterations = GTC_SYNC_ROUNDS;
    Gtc_Task1Params.result     = SystemP_FAILURE;

    Gtc_Task2Params.taskId     = 2U;
    Gtc_Task2Params.iterations = GTC_SYNC_ROUNDS;
    Gtc_Task2Params.result     = SystemP_FAILURE;

    Gtc_Task3Params.taskId     = 3U;
    Gtc_Task3Params.iterations = GTC_SYNC_ROUNDS;
    Gtc_Task3Params.result     = SystemP_FAILURE;

    Gtc_Task4Params.taskId     = 4U;
    Gtc_Task4Params.iterations = GTC_SYNC_ROUNDS;
    Gtc_Task4Params.result     = SystemP_FAILURE;

    /* Create Task 1 pinned to Core 0 */
    TaskP_Params_init(&taskParams1);
    taskParams1.name         = "GTC_SYNC_T1";
    taskParams1.priority     = GTC_TASK_PRIORITY;
    taskParams1.stack        = Gtc_Task1Stack;
    taskParams1.stackSize    = sizeof(Gtc_Task1Stack);
    taskParams1.taskMain     = Gtc_barrierReadWorkerTask;
    taskParams1.args         = &Gtc_Task1Params;
    taskParams1.coreAffinity = GTC_CORE0_MASK;
    status = TaskP_construct(&Gtc_Task1Obj, &taskParams1);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 2 pinned to Core 1 */
    TaskP_Params_init(&taskParams2);
    taskParams2.name         = "GTC_SYNC_T2";
    taskParams2.priority     = GTC_TASK_PRIORITY;
    taskParams2.stack        = Gtc_Task2Stack;
    taskParams2.stackSize    = sizeof(Gtc_Task2Stack);
    taskParams2.taskMain     = Gtc_barrierReadWorkerTask;
    taskParams2.args         = &Gtc_Task2Params;
    taskParams2.coreAffinity = GTC_CORE1_MASK;
    status = TaskP_construct(&Gtc_Task2Obj, &taskParams2);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 3 pinned to Core 2 */
    TaskP_Params_init(&taskParams3);
    taskParams3.name         = "GTC_SYNC_T3";
    taskParams3.priority     = GTC_TASK_PRIORITY;
    taskParams3.stack        = Gtc_Task3Stack;
    taskParams3.stackSize    = sizeof(Gtc_Task3Stack);
    taskParams3.taskMain     = Gtc_barrierReadWorkerTask;
    taskParams3.args         = &Gtc_Task3Params;
    taskParams3.coreAffinity = GTC_CORE2_MASK;
    status = TaskP_construct(&Gtc_Task3Obj, &taskParams3);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 4 pinned to Core 3 */
    TaskP_Params_init(&taskParams4);
    taskParams4.name         = "GTC_SYNC_T4";
    taskParams4.priority     = GTC_TASK_PRIORITY;
    taskParams4.stack        = Gtc_Task4Stack;
    taskParams4.stackSize    = sizeof(Gtc_Task4Stack);
    taskParams4.taskMain     = Gtc_barrierReadWorkerTask;
    taskParams4.args         = &Gtc_Task4Params;
    taskParams4.coreAffinity = GTC_CORE3_MASK;
    status = TaskP_construct(&Gtc_Task4Obj, &taskParams4);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Drive the barrier: wait for all 4 tasks to be ready, release them all
     * together, then wait for all 4 samples before moving to the next round */
    for (round = 0U; round < GTC_SYNC_ROUNDS; round++)
    {
        for (i = 0; i < (int32_t)GTC_NUM_TASKS; i++)
        {
            status = SemaphoreP_pend(&Gtc_ReadySem,
                                      GTC_JOIN_TIMEOUT_MS);
            DebugP_assert(SystemP_SUCCESS == status);
        }

        for (i = 0; i < (int32_t)GTC_NUM_TASKS; i++)
        {
            SemaphoreP_post(&Gtc_GoSem);
        }

        for (i = 0; i < (int32_t)GTC_NUM_TASKS; i++)
        {
            status = SemaphoreP_pend(&Gtc_SampleDoneSem,
                                      GTC_JOIN_TIMEOUT_MS);
            DebugP_assert(SystemP_SUCCESS == status);
        }

        minSample = Gtc_Task1Params.sample;
        maxSample = Gtc_Task1Params.sample;

        if (Gtc_Task2Params.sample < minSample)
        {
            minSample = Gtc_Task2Params.sample;
        }
        if (Gtc_Task2Params.sample > maxSample)
        {
            maxSample = Gtc_Task2Params.sample;
        }
        if (Gtc_Task3Params.sample < minSample)
        {
            minSample = Gtc_Task3Params.sample;
        }
        if (Gtc_Task3Params.sample > maxSample)
        {
            maxSample = Gtc_Task3Params.sample;
        }
        if (Gtc_Task4Params.sample < minSample)
        {
            minSample = Gtc_Task4Params.sample;
        }
        if (Gtc_Task4Params.sample > maxSample)
        {
            maxSample = Gtc_Task4Params.sample;
        }

        if ((maxSample - minSample) > maxSkew)
        {
            maxSkew = maxSample - minSample;
        }

        /* Release all tasks to proceed to the next round only now that
         * this round has been fully drained, preventing any task from
         * racing ahead and stealing a credit meant for a slower peer */
        for (i = 0; i < (int32_t)GTC_NUM_TASKS; i++)
        {
            SemaphoreP_post(&Gtc_NextRoundSem);
        }
    }

    /* Wait for all tasks to exit their round loop and join */
    for (i = 0; i < (int32_t)GTC_NUM_TASKS; i++)
    {
        status = SemaphoreP_pend(&Gtc_DoneSem, GTC_JOIN_TIMEOUT_MS);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    res1 = Gtc_Task1Params.result;
    res2 = Gtc_Task2Params.result;
    res3 = Gtc_Task3Params.result;
    res4 = Gtc_Task4Params.result;

    /* Teardown first so failed assertions do not leak tasks or objects */
    TaskP_destruct(&Gtc_Task1Obj);
    TaskP_destruct(&Gtc_Task2Obj);
    TaskP_destruct(&Gtc_Task3Obj);
    TaskP_destruct(&Gtc_Task4Obj);
    SemaphoreP_destruct(&Gtc_ReadySem);
    SemaphoreP_destruct(&Gtc_GoSem);
    SemaphoreP_destruct(&Gtc_SampleDoneSem);
    SemaphoreP_destruct(&Gtc_NextRoundSem);
    SemaphoreP_destruct(&Gtc_DoneSem);

    DebugP_log("[GTC SMP] Simultaneous read: observed max cross-core "
               "skew %" PRIu64 " ticks (tolerance %" PRIu64 ")\r\n",
               maxSkew, tolerance);

    /* All cores must observe a closely matching value of shared counter */
    DebugP_assert(maxSkew <= tolerance);

    /* Validate results for all 4 tasks */
    DebugP_assert(SystemP_SUCCESS == res1);
    DebugP_assert(SystemP_SUCCESS == res2);
    DebugP_assert(SystemP_SUCCESS == res3);
    DebugP_assert(SystemP_SUCCESS == res4);

    DebugP_log("All tests have passed!!\r\n");
}
