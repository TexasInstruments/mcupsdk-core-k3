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
 *  \file spinlock_concurrent_smp.c
 *
 *  \brief FreeRTOS SMP example for the SPINLOCK driver demonstrating
 *         concurrent access and mutual exclusion to the SAME hardware Spinlock
 *         instance (CSL_SPINLOCK0_BASE) by 4 tasks running across all 4 cores
 *         of A53.
 */

/* ========================================================================== */
/*                             Include Files                                  */
/* ========================================================================== */

#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#include <drivers/spinlock.h>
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
#include "spinlock_config.h"

/* Core ID query function for A53 SMP */
extern uint64_t Armv8_getCoreId(void);

/* ========================================================================== */
/*                           Macros & Defines                                 */
/* ========================================================================== */

#define SPINLOCK_TEST_TASK_STACK_SIZE          (8U * 1024U)
#define SPINLOCK_TEST_TASK_PRIORITY            (3U)
#define SPINLOCK_TEST_NUM_TASKS                (4U)
#define SPINLOCK_TEST_JOIN_TIMEOUT_MS          (30000U)

/* Core affinity masks for 4 cores of A53 */
#define SPINLOCK_TEST_CORE0_MASK               (1U << 0)
#define SPINLOCK_TEST_CORE1_MASK               (1U << 1)
#define SPINLOCK_TEST_CORE2_MASK               (1U << 2)
#define SPINLOCK_TEST_CORE3_MASK               (1U << 3)

/* Test locks */
#define SPINLOCK_TEST_SHARED_LOCK_NUM          (0U)
#define SPINLOCK_TEST_MUTEX_ITERATIONS         (100U)
#define SPINLOCK_TEST_MAX_SPIN_RETRIES         (200000U)
#define SPINLOCK_TEST_RETRY_DELAY_US           (10U)

/* ========================================================================== */
/*                              Structures                                    */
/* ========================================================================== */

/**
 * \brief Parameters passed to each SMP worker task.
 */
typedef struct {
    uint32_t          baseAddr;       /**< Shared Spinlock instance base address */
    uint32_t          taskId;         /**< Unique task ID (1 - 4) */
    uint32_t          expectedCoreId; /**< Expected A53 Core ID (0 - 3) */
    uint32_t          iterations;     /**< Number of operations to execute */
    uint32_t          lockNumber;     /**< Spinlock lock register index */
    uint32_t          contentionCount;/**< Number of times lock was found in use */
    volatile int32_t  result;         /**< Execution result status */
} Spinlock_TaskParams;

/* ========================================================================== */
/*                            Global Variables                                */
/* ========================================================================== */

/* Synchronization semaphore */
static SemaphoreP_Object Spinlock_DoneSem;

/* Task Stacks */
static uint8_t Spinlock_Task1Stack[SPINLOCK_TEST_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t Spinlock_Task2Stack[SPINLOCK_TEST_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t Spinlock_Task3Stack[SPINLOCK_TEST_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t Spinlock_Task4Stack[SPINLOCK_TEST_TASK_STACK_SIZE] __attribute__((aligned(128)));

/* Task Objects */
static TaskP_Object Spinlock_Task1Obj __attribute__((aligned(128)));
static TaskP_Object Spinlock_Task2Obj __attribute__((aligned(128)));
static TaskP_Object Spinlock_Task3Obj __attribute__((aligned(128)));
static TaskP_Object Spinlock_Task4Obj __attribute__((aligned(128)));

/* Task Parameters */
static Spinlock_TaskParams Spinlock_Task1Params __attribute__((aligned(128)));
static Spinlock_TaskParams Spinlock_Task2Params __attribute__((aligned(128)));
static Spinlock_TaskParams Spinlock_Task3Params __attribute__((aligned(128)));
static Spinlock_TaskParams Spinlock_Task4Params __attribute__((aligned(128)));

/* Shared variables protected by spinlock during mutual exclusion */
static volatile uint32_t Spinlock_SharedCounter = 0U;
static volatile uint32_t Spinlock_InCriticalSection = 0U;
static volatile uint32_t Spinlock_ViolationCount = 0U;

/* ========================================================================== */
/*                          Function Declarations                             */
/* ========================================================================== */

static void Spinlock_mutexWorkerTask(void *args);
void spinlock_concurrent_smp_main(void *args);

/* ========================================================================== */
/*                         Task Implementation Functions                      */
/* ========================================================================== */

/**
 * \brief Worker task for Mutual Exclusion & Contention.
 *
 * All 4 tasks run simultaneously across 4 A53 cores and contend for the SAME
 * lock register on the SAME hardware spinlock instance.
 */
static void Spinlock_mutexWorkerTask(void *args)
{
    Spinlock_TaskParams *p = (Spinlock_TaskParams *)args;
    uint32_t iter;
    uint32_t retry;
    int32_t lockStatus;
    uint32_t temp;
    uint32_t actualCoreId = (uint32_t)Armv8_getCoreId();

    DebugP_log("[SPINLOCK SMP] Task %u starting mutex worker on Core %u (expected Core %u)\r\n",
               p->taskId, actualCoreId, p->expectedCoreId);

    p->result = SystemP_SUCCESS;
    p->contentionCount = 0U;

    for (iter = 0U; iter < p->iterations; iter++)
    {
        /* Spin to acquire the hardware spinlock on the same instance */
        retry = 0U;
        do {
            lockStatus = Spinlock_lock(p->baseAddr, p->lockNumber);
            if (lockStatus == SPINLOCK_LOCK_STATUS_INUSE)
            {
                p->contentionCount++;
                retry++;
                ClockP_usleep(SPINLOCK_TEST_RETRY_DELAY_US);
            }
        } while ((lockStatus != SPINLOCK_LOCK_STATUS_FREE) &&
                 (retry < SPINLOCK_TEST_MAX_SPIN_RETRIES));

        if (lockStatus != SPINLOCK_LOCK_STATUS_FREE)
        {
            DebugP_logError("[SPINLOCK SMP] Task %u on Core %u: Lock acquisition timed out at iter %u\r\n",
                            p->taskId, actualCoreId, iter);
            p->result = SystemP_FAILURE;
            break;
        }

        /* Critical Section: Protected by the shared hardware spinlock */
        if (Spinlock_InCriticalSection != 0U)
        {
            /* Mutual exclusion violation detected! */
            Spinlock_ViolationCount++;
            DebugP_logError("[SPINLOCK SMP] VIOLATION: Task %u entered critical section while already occupied!\r\n",
                            p->taskId);
            p->result = SystemP_FAILURE;
        }

        Spinlock_InCriticalSection = 1U;

        /* Non-atomic shared counter increment with simulated workload */
        temp = Spinlock_SharedCounter;
        ClockP_usleep(15U);
        Spinlock_SharedCounter = temp + 1U;

        if (Spinlock_InCriticalSection != 1U)
        {
            Spinlock_ViolationCount++;
            p->result = SystemP_FAILURE;
        }

        Spinlock_InCriticalSection = 0U;

        /* Release the hardware spinlock on the shared instance */
        Spinlock_unlock(p->baseAddr, p->lockNumber);

        /* Brief delay to facilitate fair scheduling and contention between cores */
        ClockP_usleep(25U);
    }

    if (p->result == SystemP_SUCCESS)
    {
        DebugP_log("[SPINLOCK SMP] Task %u completed %u mutex iterations on Core %u (contention observed: %u times)\r\n",
                   p->taskId, p->iterations, actualCoreId, p->contentionCount);
    }

    ClockP_usleep(2000U);
    SemaphoreP_post(&Spinlock_DoneSem);
    while (1)
    {
        ClockP_usleep(100000U);
    }
}

/* ========================================================================== */
/*                            Main Function Entry                             */
/* ========================================================================== */

/**
 * \brief FreeRTOS SMP example main demonstrating concurrent access and
 *        mutual exclusion on the same hardware Spinlock instance from 4 tasks
 *        running across 4 A53 SMP cores.
 */
void spinlock_concurrent_smp_main(void *args)
{
    (void)args;
    int32_t status;
    uint32_t i;
    uint32_t baseAddr;
    TaskP_Params taskParams1, taskParams2, taskParams3, taskParams4;
    int32_t res1, res2, res3, res4;
    uint32_t expectedTotalIncrements = SPINLOCK_TEST_NUM_TASKS * SPINLOCK_TEST_MUTEX_ITERATIONS;

    baseAddr = (uint32_t)(uintptr_t)AddrTranslateP_getLocalAddr(CSL_SPINLOCK0_BASE);
    DebugP_assert(0U != baseAddr);

    /* Ensure initial lock state is free */
    Spinlock_unlock(baseAddr, SPINLOCK_TEST_SHARED_LOCK_NUM);

    /* Reset test tracking variables */
    Spinlock_SharedCounter = 0U;
    Spinlock_InCriticalSection = 0U;
    Spinlock_ViolationCount = 0U;

    status = SemaphoreP_constructCounting(&Spinlock_DoneSem, 0U, SPINLOCK_TEST_NUM_TASKS);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Setup Task 1 Params (Core 0) */
    Spinlock_Task1Params.baseAddr       = baseAddr;
    Spinlock_Task1Params.taskId         = 1U;
    Spinlock_Task1Params.expectedCoreId = 0U;
    Spinlock_Task1Params.iterations     = SPINLOCK_TEST_MUTEX_ITERATIONS;
    Spinlock_Task1Params.lockNumber     = SPINLOCK_TEST_SHARED_LOCK_NUM;
    Spinlock_Task1Params.result         = SystemP_FAILURE;

    /* Setup Task 2 Params (Core 1) */
    Spinlock_Task2Params.baseAddr       = baseAddr;
    Spinlock_Task2Params.taskId         = 2U;
    Spinlock_Task2Params.expectedCoreId = 1U;
    Spinlock_Task2Params.iterations     = SPINLOCK_TEST_MUTEX_ITERATIONS;
    Spinlock_Task2Params.lockNumber     = SPINLOCK_TEST_SHARED_LOCK_NUM;
    Spinlock_Task2Params.result         = SystemP_FAILURE;

    /* Setup Task 3 Params (Core 2) */
    Spinlock_Task3Params.baseAddr       = baseAddr;
    Spinlock_Task3Params.taskId         = 3U;
    Spinlock_Task3Params.expectedCoreId = 2U;
    Spinlock_Task3Params.iterations     = SPINLOCK_TEST_MUTEX_ITERATIONS;
    Spinlock_Task3Params.lockNumber     = SPINLOCK_TEST_SHARED_LOCK_NUM;
    Spinlock_Task3Params.result         = SystemP_FAILURE;

    /* Setup Task 4 Params (Core 3) */
    Spinlock_Task4Params.baseAddr       = baseAddr;
    Spinlock_Task4Params.taskId         = 4U;
    Spinlock_Task4Params.expectedCoreId = 3U;
    Spinlock_Task4Params.iterations     = SPINLOCK_TEST_MUTEX_ITERATIONS;
    Spinlock_Task4Params.lockNumber     = SPINLOCK_TEST_SHARED_LOCK_NUM;
    Spinlock_Task4Params.result         = SystemP_FAILURE;

    /* Create Task 1 pinned to Core 0 */
    TaskP_Params_init(&taskParams1);
    taskParams1.name         = (char *)"SpinlockWorker1";
    taskParams1.priority     = SPINLOCK_TEST_TASK_PRIORITY;
    taskParams1.stack        = Spinlock_Task1Stack;
    taskParams1.stackSize    = sizeof(Spinlock_Task1Stack);
    taskParams1.taskMain     = Spinlock_mutexWorkerTask;
    taskParams1.args         = &Spinlock_Task1Params;
    taskParams1.coreAffinity = SPINLOCK_TEST_CORE0_MASK;
    status = TaskP_construct(&Spinlock_Task1Obj, &taskParams1);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 2 pinned to Core 1 */
    TaskP_Params_init(&taskParams2);
    taskParams2.name         = (char *)"SpinlockWorker2";
    taskParams2.priority     = SPINLOCK_TEST_TASK_PRIORITY;
    taskParams2.stack        = Spinlock_Task2Stack;
    taskParams2.stackSize    = sizeof(Spinlock_Task2Stack);
    taskParams2.taskMain     = Spinlock_mutexWorkerTask;
    taskParams2.args         = &Spinlock_Task2Params;
    taskParams2.coreAffinity = SPINLOCK_TEST_CORE1_MASK;
    status = TaskP_construct(&Spinlock_Task2Obj, &taskParams2);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 3 pinned to Core 2 */
    TaskP_Params_init(&taskParams3);
    taskParams3.name         = (char *)"SpinlockWorker3";
    taskParams3.priority     = SPINLOCK_TEST_TASK_PRIORITY;
    taskParams3.stack        = Spinlock_Task3Stack;
    taskParams3.stackSize    = sizeof(Spinlock_Task3Stack);
    taskParams3.taskMain     = Spinlock_mutexWorkerTask;
    taskParams3.args         = &Spinlock_Task3Params;
    taskParams3.coreAffinity = SPINLOCK_TEST_CORE2_MASK;
    status = TaskP_construct(&Spinlock_Task3Obj, &taskParams3);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 4 pinned to Core 3 */
    TaskP_Params_init(&taskParams4);
    taskParams4.name         = (char *)"SpinlockWorker4";
    taskParams4.priority     = SPINLOCK_TEST_TASK_PRIORITY;
    taskParams4.stack        = Spinlock_Task4Stack;
    taskParams4.stackSize    = sizeof(Spinlock_Task4Stack);
    taskParams4.taskMain     = Spinlock_mutexWorkerTask;
    taskParams4.args         = &Spinlock_Task4Params;
    taskParams4.coreAffinity = SPINLOCK_TEST_CORE3_MASK;
    status = TaskP_construct(&Spinlock_Task4Obj, &taskParams4);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Wait for all 4 tasks to finish */
    for (i = 0U; i < SPINLOCK_TEST_NUM_TASKS; i++)
    {
        status = SemaphoreP_pend(&Spinlock_DoneSem, SPINLOCK_TEST_JOIN_TIMEOUT_MS);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    ClockP_usleep(2000U);

    res1 = Spinlock_Task1Params.result;
    res2 = Spinlock_Task2Params.result;
    res3 = Spinlock_Task3Params.result;
    res4 = Spinlock_Task4Params.result;

    /* Clean up tasks and semaphore */
    TaskP_destruct(&Spinlock_Task1Obj);
    TaskP_destruct(&Spinlock_Task2Obj);
    TaskP_destruct(&Spinlock_Task3Obj);
    TaskP_destruct(&Spinlock_Task4Obj);
    SemaphoreP_destruct(&Spinlock_DoneSem);

    /* Ensure final unlock */
    Spinlock_unlock(baseAddr, SPINLOCK_TEST_SHARED_LOCK_NUM);

    /* Verification */
    DebugP_assert(SystemP_SUCCESS == res1);
    DebugP_assert(SystemP_SUCCESS == res2);
    DebugP_assert(SystemP_SUCCESS == res3);
    DebugP_assert(SystemP_SUCCESS == res4);

    DebugP_assert(expectedTotalIncrements == Spinlock_SharedCounter);
    DebugP_assert(0U == Spinlock_ViolationCount);

    DebugP_log("All tests have passed!!\r\n");
}

