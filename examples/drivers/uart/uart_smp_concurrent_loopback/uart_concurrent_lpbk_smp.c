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
 *  \file uart_concurrent_lpbk_smp.c
 *
 *  \brief Tests concurrent UART loopback using four FreeRTOS SMP tasks.
 *
 *  Each task sends and verifies an 8-byte tagged payload 10 times through
 *  the shared UART2 instance. Internal hardware loopback returns the
 *  transmitted data, and an application mutex protects each write/read
 *  round-trip from interleaving with another task.
 */

/* ========================================================================== */
/*                             Include Files                                  */
/* ========================================================================== */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <drivers/uart.h>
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
#define UART_TASK_STACK_SIZE           (8U * 1024U)
#define UART_TASK_PRIORITY             (3U)
#define UART_NUM_TASKS                 (4U)
#define UART_TRANSFER_TIMEOUT_MS       (5000U)
#define UART_JOIN_TIMEOUT_MS           (30000U)
#define UART_CORE0_MASK                (1U << 0)
#define UART_CORE1_MASK                (1U << 1)
#define UART_CORE2_MASK                (1U << 2)
#define UART_CORE3_MASK                (1U << 3)

/* Maximum payload size any task buffer needs to hold across all tests */
#define UART_MAX_PAYLOAD_LEN           (64U)

/* Small, fixed-size tagged payload correctness check */
#define UART_TAGGED_ITERATIONS         (10U)
#define UART_TAGGED_PAYLOAD_LEN        (8U)
#define UART_TAGGED_DELAY_US           (1000U)

/* ========================================================================== */
/*                              Structures                                    */
/* ========================================================================== */

/**
 * \brief Parameters passed to each SMP worker task exercising the shared
 *        UART instance.
 */
typedef struct {
    UART_Handle       handle;       /**< Shared UART driver instance handle */
    uint32_t          taskId;       /**< Unique task ID (1 - 4) */
    uint32_t          iterations;   /**< Number of write/read round-trips */
    uint32_t          payloadLen;   /**< Payload length in bytes */
    uint32_t          delayUs;      /**< Delay between round-trips in us */
    uint8_t           *txBuf;       /**< Per-task transmit buffer */
    uint8_t           *rxBuf;       /**< Per-task receive buffer */
    volatile int32_t  result;       /**< Execution result status */
} Uart_TaskParams;

/* ========================================================================== */
/*                            Global Variables                                */
/* ========================================================================== */

/**
 * \brief Synchronization objects:
 * - Uart_InstanceMutex: Mutex serializing write+read round-trips on the
 *   shared UART instance so a task's own transmitted bytes are never
 *   interleaved with, or consumed by, a peer task's read.
 * - Uart_DoneSem: Counting semaphore to join worker task completion.
 */
static SemaphoreP_Object Uart_InstanceMutex;
static SemaphoreP_Object Uart_DoneSem;

/* Shared UART instance handle, opened by SysConfig at boot */
static UART_Handle Uart_SharedHandle = NULL;

/* Task Stacks */
static uint8_t Uart_Task1Stack[UART_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t Uart_Task2Stack[UART_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t Uart_Task3Stack[UART_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t Uart_Task4Stack[UART_TASK_STACK_SIZE] __attribute__((aligned(128)));

/* Task Objects */
static TaskP_Object Uart_Task1Obj __attribute__((aligned(128)));
static TaskP_Object Uart_Task2Obj __attribute__((aligned(128)));
static TaskP_Object Uart_Task3Obj __attribute__((aligned(128)));
static TaskP_Object Uart_Task4Obj __attribute__((aligned(128)));

/* Task Parameters */
static Uart_TaskParams Uart_Task1Params __attribute__((aligned(128)));
static Uart_TaskParams Uart_Task2Params __attribute__((aligned(128)));
static Uart_TaskParams Uart_Task3Params __attribute__((aligned(128)));
static Uart_TaskParams Uart_Task4Params __attribute__((aligned(128)));

/* Task transmit/receive buffers, sized for the largest payload used */
static uint8_t Uart_Task1TxBuf[UART_MAX_PAYLOAD_LEN];
static uint8_t Uart_Task1RxBuf[UART_MAX_PAYLOAD_LEN];
static uint8_t Uart_Task2TxBuf[UART_MAX_PAYLOAD_LEN];
static uint8_t Uart_Task2RxBuf[UART_MAX_PAYLOAD_LEN];
static uint8_t Uart_Task3TxBuf[UART_MAX_PAYLOAD_LEN];
static uint8_t Uart_Task3RxBuf[UART_MAX_PAYLOAD_LEN];
static uint8_t Uart_Task4TxBuf[UART_MAX_PAYLOAD_LEN];
static uint8_t Uart_Task4RxBuf[UART_MAX_PAYLOAD_LEN];

/* ========================================================================== */
/*                          Function Declarations                             */
/* ========================================================================== */
static void Uart_loopbackWorkerTask(void *args);

/* ========================================================================== */
/*                          Function Definitions                              */
/* ========================================================================== */

/**
 * \brief Worker task that performs repeated write+read loopback round-trips
 *        on the shared UART instance. Each round-trip fills the task's
 *        transmit buffer with a pattern unique to its task ID, iteration,
 *        and byte index; transmits it; reads the same number of bytes
 *        back (looped internally by the UART hardware); and verifies the
 *        received bytes exactly match what was sent. The full write+read
 *        round-trip is serialized under Uart_InstanceMutex so that a
 *        peer task on another core can never transmit in between this
 *        task's write and read, which would otherwise let one task read
 *        back another task's bytes from the shared RX FIFO.
 *
 * \param args Pointer to this worker's Uart_TaskParams.
 */
static void Uart_loopbackWorkerTask(void *args)
{
    Uart_TaskParams *p = (Uart_TaskParams *)args;
    UART_Transaction writeTrans;
    UART_Transaction readTrans;
    int32_t retVal = SystemP_SUCCESS;
    int32_t wriatus, readStatus;
    uint32_t iter, idx;

    if ((p == NULL) || (p->handle == NULL))
    {
        DebugP_logError("[UART SMP] Invalid task parameters passed\r\n");
        if (p != NULL)
        {
            p->result = SystemP_FAILURE;
        }
        SemaphoreP_post(&Uart_DoneSem);
        while (1)
        {
            ClockP_usleep(100000U);
        }
    }

    DebugP_log("[UART SMP] Task %u starting loopback worker on Core "
               "%u\r\n", p->taskId, (uint32_t)Armv8_getCoreId());

    for (iter = 0U; iter < p->iterations; iter++)
    {
        /* Fill the transmit buffer with a pattern unique to this task,
         * iteration, and byte index, so any cross-task or stale-byte
         * corruption is immediately detectable on read-back */
        for (idx = 0U; idx < p->payloadLen; idx++)
        {
            p->txBuf[idx] = (uint8_t)(((p->taskId & 0x0FU) << 4) |
                                      ((iter + idx) & 0x0FU));
        }
        (void)memset(p->rxBuf, 0, p->payloadLen);

        UART_Transaction_init(&writeTrans);
        writeTrans.buf     = p->txBuf;
        writeTrans.count   = p->payloadLen;
        writeTrans.timeout = UART_TRANSFER_TIMEOUT_MS;

        UART_Transaction_init(&readTrans);
        readTrans.buf     = p->rxBuf;
        readTrans.count   = p->payloadLen;
        readTrans.timeout = UART_TRANSFER_TIMEOUT_MS;

        /* Acquire mutex so the write+read round-trip on the shared
         * instance is never interleaved with a peer task's round-trip */
        retVal = SemaphoreP_pend(&Uart_InstanceMutex,
                                 SystemP_WAIT_FOREVER);
        if (retVal != SystemP_SUCCESS)
        {
            DebugP_logError("[UART SMP] Task %u: Failed to acquire "
                            "mutex on Core %u\r\n",
                            p->taskId, (uint32_t)Armv8_getCoreId());
            retVal = SystemP_FAILURE;
            break;
        }

        wriatus = UART_write(p->handle, &writeTrans);
        readStatus  = SystemP_FAILURE;
        if (wriatus == SystemP_SUCCESS)
        {
            readStatus = UART_read(p->handle, &readTrans);
        }

        /* Release mutex immediately after completing the round-trip */
        SemaphoreP_post(&Uart_InstanceMutex);

        if ((wriatus != SystemP_SUCCESS) ||
            (writeTrans.status != UART_TRANSFER_STATUS_SUCCESS))
        {
            DebugP_logError("[UART SMP] Task %u (Core %u): Write failed "
                            "with status %d (txn status %u) on iter "
                            "%u\r\n", p->taskId,
                            (uint32_t)Armv8_getCoreId(), wriatus,
                            writeTrans.status, iter);
            retVal = SystemP_FAILURE;
            break;
        }

        if ((readStatus != SystemP_SUCCESS) ||
            (readTrans.status != UART_TRANSFER_STATUS_SUCCESS))
        {
            DebugP_logError("[UART SMP] Task %u (Core %u): Read failed "
                            "with status %d (txn status %u) on iter "
                            "%u\r\n", p->taskId,
                            (uint32_t)Armv8_getCoreId(), readStatus,
                            readTrans.status, iter);
            retVal = SystemP_FAILURE;
            break;
        }

        /* Verify the looped-back bytes exactly match what was sent */
        if (memcmp(p->txBuf, p->rxBuf, p->payloadLen) != 0)
        {
            DebugP_logError("[UART SMP] Task %u on Core %u: Data "
                            "mismatch on iter %u!\r\n", p->taskId,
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
        DebugP_log("[UART SMP] Task %u completed %u round-trips "
                   "successfully on Core %u\r\n", p->taskId,
                   p->iterations, (uint32_t)Armv8_getCoreId());
    }

    p->result = retVal;
    SemaphoreP_post(&Uart_DoneSem);
    while (1)
    {
        ClockP_usleep(100000U);
    }
}

/**
 * \brief  Case 1: Concurrent, small fixed-size tagged write+read
 *        loopback round-trips on the shared UART instance from four SMP
 *        cores (0-3). Validates that mutex-serialized access to a shared
 *        UART instance prevents cross-core data corruption, with every
 *        task receiving back exactly the bytes it transmitted.
 *
 * \param args Unused.
 */
void uart_concurrent_lpbk_smp_main(void *args)
{
    int32_t status, i;
    TaskP_Params taskParams1, taskParams2, taskParams3, taskParams4;
    uint32_t baseAddr;
    uint32_t res1, res2, res3, res4;

    (void)args;

    /* Retrieve the shared UART instance handle initialized by SysConfig */
    Uart_SharedHandle = gUartHandle[CONFIG_UART2];
    DebugP_assert(Uart_SharedHandle != NULL);

    /* Enable internal hardware loopback so no external wiring is needed */
    baseAddr = UART_getBaseAddr(Uart_SharedHandle);
    status = UART_enableLoopbackMode(baseAddr);
    DebugP_assert(status == SystemP_SUCCESS);

    status = SemaphoreP_constructMutex(&Uart_InstanceMutex);
    DebugP_assert(status == SystemP_SUCCESS);

    status = SemaphoreP_constructCounting(&Uart_DoneSem, 0U,
                                           UART_NUM_TASKS);
    DebugP_assert(status == SystemP_SUCCESS);

    /* Configure Task parameters */
    Uart_Task1Params.handle     = Uart_SharedHandle;
    Uart_Task1Params.taskId     = 1U;
    Uart_Task1Params.iterations = UART_TAGGED_ITERATIONS;
    Uart_Task1Params.payloadLen = UART_TAGGED_PAYLOAD_LEN;
    Uart_Task1Params.delayUs    = UART_TAGGED_DELAY_US;
    Uart_Task1Params.txBuf      = Uart_Task1TxBuf;
    Uart_Task1Params.rxBuf      = Uart_Task1RxBuf;
    Uart_Task1Params.result     = SystemP_FAILURE;

    Uart_Task2Params.handle     = Uart_SharedHandle;
    Uart_Task2Params.taskId     = 2U;
    Uart_Task2Params.iterations = UART_TAGGED_ITERATIONS;
    Uart_Task2Params.payloadLen = UART_TAGGED_PAYLOAD_LEN;
    Uart_Task2Params.delayUs    = UART_TAGGED_DELAY_US;
    Uart_Task2Params.txBuf      = Uart_Task2TxBuf;
    Uart_Task2Params.rxBuf      = Uart_Task2RxBuf;
    Uart_Task2Params.result     = SystemP_FAILURE;

    Uart_Task3Params.handle     = Uart_SharedHandle;
    Uart_Task3Params.taskId     = 3U;
    Uart_Task3Params.iterations = UART_TAGGED_ITERATIONS;
    Uart_Task3Params.payloadLen = UART_TAGGED_PAYLOAD_LEN;
    Uart_Task3Params.delayUs    = UART_TAGGED_DELAY_US;
    Uart_Task3Params.txBuf      = Uart_Task3TxBuf;
    Uart_Task3Params.rxBuf      = Uart_Task3RxBuf;
    Uart_Task3Params.result     = SystemP_FAILURE;

    Uart_Task4Params.handle     = Uart_SharedHandle;
    Uart_Task4Params.taskId     = 4U;
    Uart_Task4Params.iterations = UART_TAGGED_ITERATIONS;
    Uart_Task4Params.payloadLen = UART_TAGGED_PAYLOAD_LEN;
    Uart_Task4Params.delayUs    = UART_TAGGED_DELAY_US;
    Uart_Task4Params.txBuf      = Uart_Task4TxBuf;
    Uart_Task4Params.rxBuf      = Uart_Task4RxBuf;
    Uart_Task4Params.result     = SystemP_FAILURE;

    /* Create Task 1 pinned to Core 0 */
    TaskP_Params_init(&taskParams1);
    taskParams1.name         = "UART_TAG_T1";
    taskParams1.priority     = UART_TASK_PRIORITY;
    taskParams1.stack        = Uart_Task1Stack;
    taskParams1.stackSize    = sizeof(Uart_Task1Stack);
    taskParams1.taskMain     = Uart_loopbackWorkerTask;
    taskParams1.args         = &Uart_Task1Params;
    taskParams1.coreAffinity = UART_CORE0_MASK;
    status = TaskP_construct(&Uart_Task1Obj, &taskParams1);
    DebugP_assert(status == SystemP_SUCCESS);

    /* Create Task 2 pinned to Core 1 */
    TaskP_Params_init(&taskParams2);
    taskParams2.name         = "UART_TAG_T2";
    taskParams2.priority     = UART_TASK_PRIORITY;
    taskParams2.stack        = Uart_Task2Stack;
    taskParams2.stackSize    = sizeof(Uart_Task2Stack);
    taskParams2.taskMain     = Uart_loopbackWorkerTask;
    taskParams2.args         = &Uart_Task2Params;
    taskParams2.coreAffinity = UART_CORE1_MASK;
    status = TaskP_construct(&Uart_Task2Obj, &taskParams2);
    DebugP_assert(status == SystemP_SUCCESS);

    /* Create Task 3 pinned to Core 2 */
    TaskP_Params_init(&taskParams3);
    taskParams3.name         = "UART_TAG_T3";
    taskParams3.priority     = UART_TASK_PRIORITY;
    taskParams3.stack        = Uart_Task3Stack;
    taskParams3.stackSize    = sizeof(Uart_Task3Stack);
    taskParams3.taskMain     = Uart_loopbackWorkerTask;
    taskParams3.args         = &Uart_Task3Params;
    taskParams3.coreAffinity = UART_CORE2_MASK;
    status = TaskP_construct(&Uart_Task3Obj, &taskParams3);
    DebugP_assert(status == SystemP_SUCCESS);

    /* Create Task 4 pinned to Core 3 */
    TaskP_Params_init(&taskParams4);
    taskParams4.name         = "UART_TAG_T4";
    taskParams4.priority     = UART_TASK_PRIORITY;
    taskParams4.stack        = Uart_Task4Stack;
    taskParams4.stackSize    = sizeof(Uart_Task4Stack);
    taskParams4.taskMain     = Uart_loopbackWorkerTask;
    taskParams4.args         = &Uart_Task4Params;
    taskParams4.coreAffinity = UART_CORE3_MASK;
    status = TaskP_construct(&Uart_Task4Obj, &taskParams4);
    DebugP_assert(status == SystemP_SUCCESS);

    /* Wait for all tasks to complete */
    for (i = 0; i < (int32_t)UART_NUM_TASKS; i++)
    {
        status = SemaphoreP_pend(&Uart_DoneSem,
                                  UART_JOIN_TIMEOUT_MS);
        DebugP_assert(status == SystemP_SUCCESS);
    }

    /* Allow worker tasks to complete context switch and exit cleanly */
    ClockP_usleep(2000U);

    res1 = Uart_Task1Params.result;
    res2 = Uart_Task2Params.result;
    res3 = Uart_Task3Params.result;
    res4 = Uart_Task4Params.result;

    /* Teardown first so failed assertions do not leak tasks or objects */
    TaskP_destruct(&Uart_Task1Obj);
    TaskP_destruct(&Uart_Task2Obj);
    TaskP_destruct(&Uart_Task3Obj);
    TaskP_destruct(&Uart_Task4Obj);
    SemaphoreP_destruct(&Uart_InstanceMutex);
    SemaphoreP_destruct(&Uart_DoneSem);
    UART_disableLoopbackMode(baseAddr);

    /* Validate results for all 4 tasks */
    DebugP_assert(res1 == SystemP_SUCCESS);
    DebugP_assert(res2 == SystemP_SUCCESS);
    DebugP_assert(res3 == SystemP_SUCCESS);
    DebugP_assert(res4 == SystemP_SUCCESS);

    DebugP_log("All tests have passed!!\r\n");
}
