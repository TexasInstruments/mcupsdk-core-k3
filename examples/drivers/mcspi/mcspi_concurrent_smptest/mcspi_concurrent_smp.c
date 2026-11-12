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
 *  \file mcspi_concurrent_smp.c
 *
 *  \brief FreeRTOS SMP example for MCSPI driver demonstrating concurrent
 *         access to the SAME MCSPI driver instance by multiple tasks running
 *         across different SMP cores with mutex and semaphore synchronization.
 */

/* ========================================================================== */
/*                             Include Files                                  */
/* ========================================================================== */
#include <stdio.h>
#include <inttypes.h>
#include <string.h>
#include <drivers/mcspi.h>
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
#define MCSPI_TEST_TRANSFER_BYTES               (64U)
#define MCSPI_TEST_TASK_STACK_SIZE              (8U * 1024U)
#define MCSPI_TEST_TASK_PRIORITY                (3U)
#define MCSPI_TEST_JOIN_TIMEOUT_MS              (30000U)
#define MCSPI_TEST_CORE0_MASK                   (1U << 0)
#define MCSPI_TEST_CORE1_MASK                   (1U << 1)
#define MCSPI_TEST_CORE2_MASK                   (1U << 2)
#define MCSPI_TEST_CORE3_MASK                   (1U << 3)

/* ========================================================================== */
/*                              Structures                                    */
/* ========================================================================== */

/**
 * \brief Parameters passed to each SMP worker task.
 */
typedef struct {
    MCSPI_Handle      handle;         /**< Shared MCSPI driver handle */
    uint32_t          channel;        /**< Hardware channel assigned to this instance */
    uint32_t          taskId;         /**< Unique task ID (1, 2, 3, or 4) */
    uint8_t           patternSeed;    /**< Initial seed value for TX pattern */
    uint32_t          numTransfers;   /**< Number of transfer iterations */
    uint32_t          transferLength; /**< Transfer size in bytes */
    uint8_t          *txBuf;          /**< Dedicated TX buffer */
    uint8_t          *rxBuf;          /**< Dedicated RX buffer */
    volatile int32_t  result;         /**< Execution result status */
} Mcspi_TaskParams;

/* ========================================================================== */
/*                            Global Variables                                */
/* ========================================================================== */

/**
 * \brief Synchronization objects:
 * - Mcspi_InstanceMutex: Mutex to serialize access to the shared MCSPI instance.
 * - Mcspi_DoneSem: Counting semaphore to synchronize worker task completion.
 */
static SemaphoreP_Object Mcspi_InstanceMutex;
static SemaphoreP_Object Mcspi_DoneSem;

/* Task 1 Buffers */
static uint8_t Mcspi_Task1Tx[MCSPI_TEST_TRANSFER_BYTES] __attribute__((aligned(128)));
static uint8_t Mcspi_Task1Rx[MCSPI_TEST_TRANSFER_BYTES] __attribute__((aligned(128)));

/* Task 2 Buffers */
static uint8_t Mcspi_Task2Tx[MCSPI_TEST_TRANSFER_BYTES] __attribute__((aligned(128)));
static uint8_t Mcspi_Task2Rx[MCSPI_TEST_TRANSFER_BYTES] __attribute__((aligned(128)));

/* Task 3 Buffers */
static uint8_t Mcspi_Task3Tx[MCSPI_TEST_TRANSFER_BYTES] __attribute__((aligned(128)));
static uint8_t Mcspi_Task3Rx[MCSPI_TEST_TRANSFER_BYTES] __attribute__((aligned(128)));

/* Task 4 Buffers */
static uint8_t Mcspi_Task4Tx[MCSPI_TEST_TRANSFER_BYTES] __attribute__((aligned(128)));
static uint8_t Mcspi_Task4Rx[MCSPI_TEST_TRANSFER_BYTES] __attribute__((aligned(128)));

/* Task Stacks */
static uint8_t Mcspi_Task1Stack[MCSPI_TEST_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t Mcspi_Task2Stack[MCSPI_TEST_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t Mcspi_Task3Stack[MCSPI_TEST_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t Mcspi_Task4Stack[MCSPI_TEST_TASK_STACK_SIZE] __attribute__((aligned(128)));

/* Task Objects */
static TaskP_Object Mcspi_Task1Obj __attribute__((aligned(128)));
static TaskP_Object Mcspi_Task2Obj __attribute__((aligned(128)));
static TaskP_Object Mcspi_Task3Obj __attribute__((aligned(128)));
static TaskP_Object Mcspi_Task4Obj __attribute__((aligned(128)));

/* Task Parameters */
static Mcspi_TaskParams Mcspi_Task1Params __attribute__((aligned(128)));
static Mcspi_TaskParams Mcspi_Task2Params __attribute__((aligned(128)));
static Mcspi_TaskParams Mcspi_Task3Params __attribute__((aligned(128)));
static Mcspi_TaskParams Mcspi_Task4Params __attribute__((aligned(128)));

/* ========================================================================== */
/*                          Function Declarations                             */
/* ========================================================================== */
static int32_t Mcspi_compareBuffers(const uint8_t *tx, const uint8_t *rx, uint32_t len, uint32_t taskId);
static void Mcspi_workerTask(void *args);
void mcspi_concurrent_smp_main(void *args);

/* ========================================================================== */
/*                          Function Definitions                              */
/* ========================================================================== */

/**
 * \brief Validates received data against transmitted pattern.
 */
static int32_t Mcspi_compareBuffers(const uint8_t *tx, const uint8_t *rx, uint32_t len, uint32_t taskId)
{
    uint32_t i;

    for (i = 0U; i < len; i++)
    {
        if (tx[i] != rx[i])
        {
            DebugP_logError("[MCSPI SMP] Task %u: Data mismatch at byte %u: expected 0x%02X, actual 0x%02X\r\n",
                            taskId, i, tx[i], rx[i]);
            return SystemP_FAILURE;
        }
    }

    return SystemP_SUCCESS;
}

/**
 * \brief Worker task function executing on an SMP core.
 *        Accesses the shared MCSPI driver instance under mutex protection.
 */
static void Mcspi_workerTask(void *args)
{
    Mcspi_TaskParams *p = (Mcspi_TaskParams *)args;
    int32_t retVal = SystemP_SUCCESS;
    uint32_t iter, i;
    MCSPI_Transaction spiTransaction;

    if ((p == NULL) || (p->handle == NULL) || (p->txBuf == NULL) || (p->rxBuf == NULL))
    {
        DebugP_logError("[MCSPI SMP] Invalid task parameters passed\r\n");
        if (p != NULL)
        {
            p->result = SystemP_FAILURE;
        }
        SemaphoreP_post(&Mcspi_DoneSem);
        /* Sleep until destructed by main task */
        while (1)
        {
            ClockP_usleep(100000U);
        }
    }

    DebugP_log("[MCSPI SMP] Task %u starting on Core %u using shared MCSPI instance\r\n",
               p->taskId, (uint32_t)Armv8_getCoreId());

    for (iter = 0U; iter < p->numTransfers; iter++)
    {
        /* Populate TX buffer with a unique pattern for this task and iteration */
        for (i = 0U; i < p->transferLength; i++)
        {
            p->txBuf[i] = (uint8_t)(p->patternSeed + (uint8_t)iter + (uint8_t)i);
            p->rxBuf[i] = 0U;
        }

        /* Configure transaction */
        MCSPI_Transaction_init(&spiTransaction);
        spiTransaction.channel   = p->channel;
        spiTransaction.dataSize  = 8U;
        spiTransaction.csDisable = TRUE;
        spiTransaction.count     = p->transferLength;
        spiTransaction.txBuf     = (void *)p->txBuf;
        spiTransaction.rxBuf     = (void *)p->rxBuf;
        spiTransaction.args      = NULL;

        /* Acquire mutex to safely serialize hardware access to the shared MCSPI instance */
        retVal = SemaphoreP_pend(&Mcspi_InstanceMutex, SystemP_WAIT_FOREVER);
        if (retVal != SystemP_SUCCESS)
        {
            DebugP_logError("[MCSPI SMP] Task %u: Failed to acquire instance mutex on Core %u\r\n",
                            p->taskId, (uint32_t)Armv8_getCoreId());
            retVal = SystemP_FAILURE;
            break;
        }

        /* Perform blocking transfer on the shared MCSPI instance */
        retVal = MCSPI_transfer(p->handle, &spiTransaction);

        /* Release mutex immediately following hardware transaction completion */
        SemaphoreP_post(&Mcspi_InstanceMutex);

        if ((retVal != SystemP_SUCCESS) || (spiTransaction.status != MCSPI_TRANSFER_COMPLETED))
        {
            DebugP_logError("[MCSPI SMP] Task %u: Transfer failed (status: %d, spiStatus: %u) on iter %u\r\n",
                            p->taskId, retVal, spiTransaction.status, iter);
            retVal = SystemP_FAILURE;
            break;
        }

        /* Verify loopback data */
        retVal = Mcspi_compareBuffers(p->txBuf, p->rxBuf, p->transferLength, p->taskId);
        if (retVal != SystemP_SUCCESS)
        {
            DebugP_logError("[MCSPI SMP] Task %u: Buffer verification failed on iter %u\r\n",
                            p->taskId, iter);
            break;
        }

        /* Yield briefly between iterations to allow other SMP cores and scheduler to service events */
        ClockP_usleep(500U);
    }

    if (retVal == SystemP_SUCCESS)
    {
        DebugP_log("[MCSPI SMP] Task %u completed %u transfer successfully on Core %u\r\n",
                   p->taskId, p->numTransfers, (uint32_t)Armv8_getCoreId());
    }

    p->result = retVal;
    SemaphoreP_post(&Mcspi_DoneSem);
    /* Remain dormant until parent task deletes this task via TaskP_destruct() */
    while (1)
    {
        ClockP_usleep(100000U);
    }
}

/**
 * \brief FreeRTOS SMP example main demonstrating concurrent loopback transfers
 *        initiated by 4 SMP tasks running on different cores using the SAME MCSPI driver instance.
 *        Mutex protects access to the instance; counting semaphore joins tasks.
 */
void mcspi_concurrent_smp_main(void *args)
{
    int32_t status;
    MCSPI_Handle handle;
    TaskP_Params taskParams1, taskParams2, taskParams3, taskParams4;
    uint32_t i;
    int32_t res1, res2, res3, res4;
    
    /* Obtain shared MCSPI instance opened by Drivers_open() */
    handle = gMcspiHandle[CONFIG_MCSPI0];
    DebugP_assert(handle != NULL);

    /* Construct mutex for instance safety and counting semaphore for task join */
    status = SemaphoreP_constructMutex(&Mcspi_InstanceMutex);
    DebugP_assert(SystemP_SUCCESS == status);

    status = SemaphoreP_constructCounting(&Mcspi_DoneSem, 0U, 4U);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Configure Task 1 parameters */
    Mcspi_Task1Params.handle         = handle;
    Mcspi_Task1Params.channel        = gConfigMcspi0ChCfg[0].chNum;
    Mcspi_Task1Params.taskId         = 1U;
    Mcspi_Task1Params.patternSeed    = 0x11U;
    Mcspi_Task1Params.numTransfers   = 1U;
    Mcspi_Task1Params.transferLength = MCSPI_TEST_TRANSFER_BYTES;
    Mcspi_Task1Params.txBuf          = Mcspi_Task1Tx;
    Mcspi_Task1Params.rxBuf          = Mcspi_Task1Rx;
    Mcspi_Task1Params.result         = SystemP_FAILURE;

    /* Configure Task 2 parameters */
    Mcspi_Task2Params.handle         = handle;
    Mcspi_Task2Params.channel        = gConfigMcspi0ChCfg[0].chNum;
    Mcspi_Task2Params.taskId         = 2U;
    Mcspi_Task2Params.patternSeed    = 0x77U;
    Mcspi_Task2Params.numTransfers   = 1U;
    Mcspi_Task2Params.transferLength = MCSPI_TEST_TRANSFER_BYTES;
    Mcspi_Task2Params.txBuf          = Mcspi_Task2Tx;
    Mcspi_Task2Params.rxBuf          = Mcspi_Task2Rx;
    Mcspi_Task2Params.result         = SystemP_FAILURE;

    /* Configure Task 3 parameters */
    Mcspi_Task3Params.handle         = handle;
    Mcspi_Task3Params.channel        = gConfigMcspi0ChCfg[0].chNum;
    Mcspi_Task3Params.taskId         = 3U;
    Mcspi_Task3Params.patternSeed    = 0x33U;
    Mcspi_Task3Params.numTransfers   = 1U;
    Mcspi_Task3Params.transferLength = MCSPI_TEST_TRANSFER_BYTES;
    Mcspi_Task3Params.txBuf          = Mcspi_Task3Tx;
    Mcspi_Task3Params.rxBuf          = Mcspi_Task3Rx;
    Mcspi_Task3Params.result         = SystemP_FAILURE;

    /* Configure Task 4 parameters */
    Mcspi_Task4Params.handle         = handle;
    Mcspi_Task4Params.channel        = gConfigMcspi0ChCfg[0].chNum;
    Mcspi_Task4Params.taskId         = 4U;
    Mcspi_Task4Params.patternSeed    = 0x55U;
    Mcspi_Task4Params.numTransfers   = 1U;
    Mcspi_Task4Params.transferLength = MCSPI_TEST_TRANSFER_BYTES;
    Mcspi_Task4Params.txBuf          = Mcspi_Task4Tx;
    Mcspi_Task4Params.rxBuf          = Mcspi_Task4Rx;
    Mcspi_Task4Params.result         = SystemP_FAILURE;

    /* Create Task 1 pinned to Core 0 */
    TaskP_Params_init(&taskParams1);
    taskParams1.name         = "MCSPI_T1";
    taskParams1.priority     = MCSPI_TEST_TASK_PRIORITY;
    taskParams1.stack        = Mcspi_Task1Stack;
    taskParams1.stackSize    = sizeof(Mcspi_Task1Stack);
    taskParams1.taskMain     = Mcspi_workerTask;
    taskParams1.args         = &Mcspi_Task1Params;
    taskParams1.coreAffinity = MCSPI_TEST_CORE0_MASK;
    status = TaskP_construct(&Mcspi_Task1Obj, &taskParams1);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 2 pinned to Core 1 */
    TaskP_Params_init(&taskParams2);
    taskParams2.name         = "MCSPI_T2";
    taskParams2.priority     = MCSPI_TEST_TASK_PRIORITY;
    taskParams2.stack        = Mcspi_Task2Stack;
    taskParams2.stackSize    = sizeof(Mcspi_Task2Stack);
    taskParams2.taskMain     = Mcspi_workerTask;
    taskParams2.args         = &Mcspi_Task2Params;
    taskParams2.coreAffinity = MCSPI_TEST_CORE1_MASK;
    status = TaskP_construct(&Mcspi_Task2Obj, &taskParams2);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 3 pinned to Core 2 */
    TaskP_Params_init(&taskParams3);
    taskParams3.name         = "MCSPI_T3";
    taskParams3.priority     = MCSPI_TEST_TASK_PRIORITY;
    taskParams3.stack        = Mcspi_Task3Stack;
    taskParams3.stackSize    = sizeof(Mcspi_Task3Stack);
    taskParams3.taskMain     = Mcspi_workerTask;
    taskParams3.args         = &Mcspi_Task3Params;
    taskParams3.coreAffinity = MCSPI_TEST_CORE2_MASK;
    status = TaskP_construct(&Mcspi_Task3Obj, &taskParams3);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 4 pinned to Core 3 */
    TaskP_Params_init(&taskParams4);
    taskParams4.name         = "MCSPI_T4";
    taskParams4.priority     = MCSPI_TEST_TASK_PRIORITY;
    taskParams4.stack        = Mcspi_Task4Stack;
    taskParams4.stackSize    = sizeof(Mcspi_Task4Stack);
    taskParams4.taskMain     = Mcspi_workerTask;
    taskParams4.args         = &Mcspi_Task4Params;
    taskParams4.coreAffinity = MCSPI_TEST_CORE3_MASK;
    status = TaskP_construct(&Mcspi_Task4Obj, &taskParams4);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Wait for all 4 tasks to complete using join semaphore */
    for (i = 0U; i < 4U; i++)
    {
        status = SemaphoreP_pend(&Mcspi_DoneSem, MCSPI_TEST_JOIN_TIMEOUT_MS);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    /* Allow worker tasks on secondary cores to complete context switch and exit cleanly */
    ClockP_usleep(2000U);

    res1 = Mcspi_Task1Params.result;
    res2 = Mcspi_Task2Params.result;
    res3 = Mcspi_Task3Params.result;
    res4 = Mcspi_Task4Params.result;

    /* Teardown */
    TaskP_destruct(&Mcspi_Task1Obj);
    TaskP_destruct(&Mcspi_Task2Obj);
    TaskP_destruct(&Mcspi_Task3Obj);
    TaskP_destruct(&Mcspi_Task4Obj);
    SemaphoreP_destruct(&Mcspi_InstanceMutex);
    SemaphoreP_destruct(&Mcspi_DoneSem);

    /* Validate results for all 4 tasks */
    DebugP_assert(SystemP_SUCCESS == res1);
    DebugP_assert(SystemP_SUCCESS == res2);
    DebugP_assert(SystemP_SUCCESS == res3);
    DebugP_assert(SystemP_SUCCESS == res4);

    DebugP_log("All tests have passed!!\r\n");
}

