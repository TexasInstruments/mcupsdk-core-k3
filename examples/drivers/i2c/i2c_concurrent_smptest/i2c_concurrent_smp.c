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
 *  \file i2c_concurrent_smp.c
 *
 *  \brief FreeRTOS SMP example for I2C driver demonstrating concurrent
 *         multi-byte write, read, and compare transfers on the SAME I2C
 *         driver instance (CONFIG_I2C0) executed by multiple tasks running
 *         across different SMP cores with mutex and semaphore synchronization.
 */

/* ========================================================================== */
/*                             Include Files                                  */
/* ========================================================================== */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <drivers/i2c.h>
#include "ti_drivers_config.h"
#include "ti_drivers_open_close.h"
#include "ti_board_open_close.h"
#include <kernel/dpl/DebugP.h>
#include <kernel/dpl/ClockP.h>
#include <kernel/dpl/TaskP.h>
#include <kernel/dpl/SemaphoreP.h>
#include "FreeRTOS.h"
#include "task.h"
#include "i2c_config.h"

/* Core ID query function for A53 SMP */
extern uint64_t Armv8_getCoreId(void);

/* ========================================================================== */
/*                           Macros & Defines                                 */
/* ========================================================================== */
#define I2C_TASK_STACK_SIZE          (8U * 1024U)
#define I2C_TASK_PRIORITY            (3U)
#define I2C_JOIN_TIMEOUT_MS          (30000U)
#define I2C_TRANSFER_TIMEOUT_MS      (5000U)
#define I2C_NUM_ITERATIONS           (100U)
#define I2C_DATA_LEN                 (2U)
#define I2C_EEPROM_MEM_ADDR_TASK1    (0x0400U)
#define I2C_EEPROM_MEM_ADDR_TASK2    (0x0410U)
#define I2C_EEPROM_MEM_ADDR_TASK3    (0x0420U)
#define I2C_EEPROM_MEM_ADDR_TASK4    (0x0430U)

#if defined(SOC_AM62DX)
#define I2C_TARGET_EEPROM_ADDR       (0x54U)
#elif defined(SOC_AM62X) || defined(SOC_AM62AX)
#define I2C_TARGET_EEPROM_ADDR       (0x51U)
#else
#define I2C_TARGET_EEPROM_ADDR       (0x50U)
#endif

#define I2C_CORE0_MASK               (1U << 0)
#define I2C_CORE1_MASK               (1U << 1)
#define I2C_CORE2_MASK               (1U << 2)
#define I2C_CORE3_MASK               (1U << 3)

/* ========================================================================== */
/*                              Structures                                    */
/* ========================================================================== */

/**
 * \brief Parameters passed to each SMP worker task.
 */
typedef struct {
    I2C_Handle        handle;          /**< Shared I2C driver instance handle */
    uint32_t          taskId;          /**< Unique task ID (1, 2, 3, or 4) */
    uint32_t          targetAddress;   /**< Target peripheral slave address */
    uint32_t          memAddress;      /**< Target peripheral memory address offset */
    uint32_t          iterations;      /**< Number of operations to execute */
    uint32_t          delayUs;         /**< Inter-operation delay in microseconds */
    volatile int32_t  result;          /**< Task outcome status */
} I2c_TaskParams;

/* ========================================================================== */
/*                            Global Variables                                */
/* ========================================================================== */

/**
 * \brief Synchronization objects:
 * - I2c_InstanceMutex: Mutex to serialize access to the shared I2C controller instance.
 * - I2c_DoneSem: Counting semaphore to synchronize worker task completion.
 */
static SemaphoreP_Object I2c_InstanceMutex;
static SemaphoreP_Object I2c_DoneSem;

/* Shared I2C controller handle */
static I2C_Handle I2c_SharedHandle = NULL;

/* Task Stacks */
static uint8_t I2c_Task1Stack[I2C_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t I2c_Task2Stack[I2C_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t I2c_Task3Stack[I2C_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t I2c_Task4Stack[I2C_TASK_STACK_SIZE] __attribute__((aligned(128)));

/* Task Objects */
static TaskP_Object I2c_Task1Obj __attribute__((aligned(128)));
static TaskP_Object I2c_Task2Obj __attribute__((aligned(128)));
static TaskP_Object I2c_Task3Obj __attribute__((aligned(128)));
static TaskP_Object I2c_Task4Obj __attribute__((aligned(128)));

/* Task Parameters */
static I2c_TaskParams I2c_Task1Params __attribute__((aligned(128)));
static I2c_TaskParams I2c_Task2Params __attribute__((aligned(128)));
static I2c_TaskParams I2c_Task3Params __attribute__((aligned(128)));
static I2c_TaskParams I2c_Task4Params __attribute__((aligned(128)));

/* Task Buffers */
static uint8_t I2c_Task1TxBuf[I2C_DATA_LEN + 2U];
static uint8_t I2c_Task1RxBuf[I2C_DATA_LEN];
static uint8_t I2c_Task2TxBuf[I2C_DATA_LEN + 2U];
static uint8_t I2c_Task2RxBuf[I2C_DATA_LEN];
static uint8_t I2c_Task3TxBuf[I2C_DATA_LEN + 2U];
static uint8_t I2c_Task3RxBuf[I2C_DATA_LEN];
static uint8_t I2c_Task4TxBuf[I2C_DATA_LEN + 2U];
static uint8_t I2c_Task4RxBuf[I2C_DATA_LEN];

/* ========================================================================== */
/*                          Function Declarations                             */
/* ========================================================================== */
static void I2c_transferWorkerTask(void *args);
void i2c_concurrent_smp_main(void *args);

/* ========================================================================== */
/*                          Function Definitions                              */
/* ========================================================================== */

/**
 * \brief Worker task function executing read/transfer transactions on the shared I2C instance.
 *        Serializes controller transactions under I2c_InstanceMutex.
 */
static void I2c_transferWorkerTask(void *args)
{
    I2c_TaskParams *p = (I2c_TaskParams *)args;
    uint8_t addrSize = 2U;
    uint8_t *txBuf;
    uint8_t *rxBuf;
    I2C_Transaction txn;
    int32_t status;
    uint32_t memAddr;
    uint32_t iteration;
    int32_t retVal = SystemP_SUCCESS;

    if ((p == NULL) || (p->handle == NULL))
    {
        DebugP_logError("[I2C SMP] Invalid task parameters passed\r\n");
        if (p != NULL)
        {
            p->result = SystemP_FAILURE;
        }
        ClockP_usleep(2000U);
        SemaphoreP_post(&I2c_DoneSem);
        while (1)
        {
            ClockP_usleep(100000U);
        }
    }

    if (p->taskId == 1U)
    {
        txBuf = I2c_Task1TxBuf;
        rxBuf = I2c_Task1RxBuf;
    }
    else if (p->taskId == 2U)
    {
        txBuf = I2c_Task2TxBuf;
        rxBuf = I2c_Task2RxBuf;
    }
    else if (p->taskId == 3U)
    {
        txBuf = I2c_Task3TxBuf;
        rxBuf = I2c_Task3RxBuf;
    }
    else
    {
        txBuf = I2c_Task4TxBuf;
        rxBuf = I2c_Task4RxBuf;
    }

    DebugP_log("[I2C SMP] Task %u starting on Core %u using shared I2C instance\r\n",
               p->taskId, (uint32_t)Armv8_getCoreId());

    if (p->delayUs > 0U)
    {
        ClockP_usleep(p->delayUs);
    }

    /* Use a unique address per core */
    memAddr = p->memAddress;

    /* Pack address bytes (big-endian: MSB first) */
    if (addrSize == 1U)
    {
        txBuf[0] = (uint8_t)memAddr;
    }
    else
    {
        txBuf[0] = (uint8_t)(memAddr >> 8); /* MSB */
        txBuf[1] = (uint8_t)memAddr;        /* LSB */
    }

    /* Data to write */
    txBuf[addrSize + 0] = 0x00U + (uint8_t)p->taskId;
    txBuf[addrSize + 1] = 0xFFU + (uint8_t)p->taskId;

    for (iteration = 0U; (iteration < p->iterations) && (retVal == SystemP_SUCCESS); iteration++)
    {
        /* Write 2 bytes */
        I2C_Transaction_init(&txn);
        txn.targetAddress = p->targetAddress;
        txn.writeBuf      = txBuf;
        txn.writeCount    = addrSize + 2U;
        txn.readBuf       = NULL;
        txn.readCount     = 0U;
        txn.timeout       = I2C_TRANSFER_TIMEOUT_MS;

        retVal = SemaphoreP_pend(&I2c_InstanceMutex, SystemP_WAIT_FOREVER);
        if (retVal == SystemP_SUCCESS)
        {
            status = I2C_transfer(p->handle, &txn);
            SemaphoreP_post(&I2c_InstanceMutex);
            if ((status != SystemP_SUCCESS) || (txn.status != I2C_STS_SUCCESS))
            {
                DebugP_logError("[I2C SMP] Task %u (Core %u): Write transfer failed with status %d (txn status %u)\r\n",
                                p->taskId, (uint32_t)Armv8_getCoreId(), status, txn.status);
                retVal = SystemP_FAILURE;
            }
        }
        else
        {
            retVal = SystemP_FAILURE;
        }

        if (retVal == SystemP_SUCCESS)
        {
            ClockP_usleep(50000U);

            /* Read back 2 bytes */
            rxBuf[0] = 0U;
            rxBuf[1] = 0U;

            I2C_Transaction_init(&txn);
            txn.targetAddress = p->targetAddress;
            txn.writeBuf      = txBuf;
            txn.writeCount    = addrSize;
            txn.readBuf       = rxBuf;
            txn.readCount     = 2U;
            txn.timeout       = I2C_TRANSFER_TIMEOUT_MS;

            retVal = SemaphoreP_pend(&I2c_InstanceMutex, SystemP_WAIT_FOREVER);
            if (retVal == SystemP_SUCCESS)
            {
                status = I2C_transfer(p->handle, &txn);
                SemaphoreP_post(&I2c_InstanceMutex);
                if ((status != SystemP_SUCCESS) || (txn.status != I2C_STS_SUCCESS))
                {
                    DebugP_logError("[I2C SMP] Task %u (Core %u): Read transfer failed with status %d (txn status %u)\r\n",
                                    p->taskId, (uint32_t)Armv8_getCoreId(), status, txn.status);
                    retVal = SystemP_FAILURE;
                }
            }
            else
            {
                retVal = SystemP_FAILURE;
            }
        }

        /* Compare read-back data with written data */
        if (retVal == SystemP_SUCCESS)
        {
            if ((rxBuf[0] != txBuf[addrSize + 0]) || (rxBuf[1] != txBuf[addrSize + 1]))
            {
                DebugP_logError("[I2C SMP] Task %u on Core %u: Data mismatch at addr 0x%04X! Expected: [0x%02X, 0x%02X], Received: [0x%02X, 0x%02X]\r\n",
                                p->taskId, (uint32_t)Armv8_getCoreId(), memAddr,
                                txBuf[addrSize + 0], txBuf[addrSize + 1], rxBuf[0], rxBuf[1]);
                retVal = SystemP_FAILURE;
            }
        }
    }

    if (retVal == SystemP_SUCCESS)
    {
        DebugP_log("[I2C SMP] Task %u completed %u write/read/compare iterations successfully on Core %u\r\n",
                   p->taskId, p->iterations, (uint32_t)Armv8_getCoreId());
    }

    p->result = retVal;
    ClockP_usleep(2000U);
    SemaphoreP_post(&I2c_DoneSem);
    while (1)
    {
        ClockP_usleep(100000U);
    }
}

/**
 * \brief Concurrent multi-byte transfers executed by 4 SMP tasks
 *        running on Cores 0, 1, 2, and 3 using the SAME I2C driver instance.
 *        Mutex serializes hardware transfers; counting semaphore joins tasks.
 */
void i2c_concurrent_smp_main(void *args)
{
    int32_t status;
    TaskP_Params taskParams1, taskParams2, taskParams3, taskParams4;
    uint32_t i;
    int32_t res1, res2, res3, res4;

    (void)args;

    DebugP_log("[I2C SMP] Starting I2C SMP Concurrent Transfer Example...\r\n");

    I2c_SharedHandle = gI2cHandle[CONFIG_I2C0];
    DebugP_assert(I2c_SharedHandle != NULL);

    status = SemaphoreP_constructMutex(&I2c_InstanceMutex);
    DebugP_assert(SystemP_SUCCESS == status);

    status = SemaphoreP_constructCounting(&I2c_DoneSem, 0, 4);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Configure parameters for Task 1: Core 0, EEPROM address, offset 0x0400 */
    I2c_Task1Params.handle        = I2c_SharedHandle;
    I2c_Task1Params.taskId        = 1U;
    I2c_Task1Params.targetAddress = I2C_TARGET_EEPROM_ADDR;
    I2c_Task1Params.memAddress    = I2C_EEPROM_MEM_ADDR_TASK1;
    I2c_Task1Params.iterations    = I2C_NUM_ITERATIONS;
    I2c_Task1Params.delayUs       = 0U;
    I2c_Task1Params.result        = SystemP_FAILURE;

    /* Configure parameters for Task 2: Core 1, EEPROM address, offset 0x0410 */
    I2c_Task2Params.handle        = I2c_SharedHandle;
    I2c_Task2Params.taskId        = 2U;
    I2c_Task2Params.targetAddress = I2C_TARGET_EEPROM_ADDR;
    I2c_Task2Params.memAddress    = I2C_EEPROM_MEM_ADDR_TASK2;
    I2c_Task2Params.iterations    = I2C_NUM_ITERATIONS;
    I2c_Task2Params.delayUs       = 60000U;
    I2c_Task2Params.result        = SystemP_FAILURE;

    /* Configure parameters for Task 3: Core 2, EEPROM address, offset 0x0420 */
    I2c_Task3Params.handle        = I2c_SharedHandle;
    I2c_Task3Params.taskId        = 3U;
    I2c_Task3Params.targetAddress = I2C_TARGET_EEPROM_ADDR;
    I2c_Task3Params.memAddress    = I2C_EEPROM_MEM_ADDR_TASK3;
    I2c_Task3Params.iterations    = I2C_NUM_ITERATIONS;
    I2c_Task3Params.delayUs       = 120000U;
    I2c_Task3Params.result        = SystemP_FAILURE;

    /* Configure parameters for Task 4: Core 3, EEPROM address, offset 0x0430 */
    I2c_Task4Params.handle        = I2c_SharedHandle;
    I2c_Task4Params.taskId        = 4U;
    I2c_Task4Params.targetAddress = I2C_TARGET_EEPROM_ADDR;
    I2c_Task4Params.memAddress    = I2C_EEPROM_MEM_ADDR_TASK4;
    I2c_Task4Params.iterations    = I2C_NUM_ITERATIONS;
    I2c_Task4Params.delayUs       = 180000U;
    I2c_Task4Params.result        = SystemP_FAILURE;

    /* Create Task 1 pinned to Core 0 */
    TaskP_Params_init(&taskParams1);
    taskParams1.name         = "I2c_TxTask1";
    taskParams1.stackSize    = sizeof(I2c_Task1Stack);
    taskParams1.stack        = I2c_Task1Stack;
    taskParams1.priority     = I2C_TASK_PRIORITY;
    taskParams1.coreAffinity = I2C_CORE0_MASK;
    taskParams1.args         = (void *)&I2c_Task1Params;
    taskParams1.taskMain     = I2c_transferWorkerTask;

    status = TaskP_construct(&I2c_Task1Obj, &taskParams1);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 2 pinned to Core 1 */
    TaskP_Params_init(&taskParams2);
    taskParams2.name         = "I2c_TxTask2";
    taskParams2.stackSize    = sizeof(I2c_Task2Stack);
    taskParams2.stack        = I2c_Task2Stack;
    taskParams2.priority     = I2C_TASK_PRIORITY;
    taskParams2.coreAffinity = I2C_CORE1_MASK;
    taskParams2.args         = (void *)&I2c_Task2Params;
    taskParams2.taskMain     = I2c_transferWorkerTask;

    status = TaskP_construct(&I2c_Task2Obj, &taskParams2);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 3 pinned to Core 2 */
    TaskP_Params_init(&taskParams3);
    taskParams3.name         = "I2c_TxTask3";
    taskParams3.stackSize    = sizeof(I2c_Task3Stack);
    taskParams3.stack        = I2c_Task3Stack;
    taskParams3.priority     = I2C_TASK_PRIORITY;
    taskParams3.coreAffinity = I2C_CORE2_MASK;
    taskParams3.args         = (void *)&I2c_Task3Params;
    taskParams3.taskMain     = I2c_transferWorkerTask;

    status = TaskP_construct(&I2c_Task3Obj, &taskParams3);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 4 pinned to Core 3 */
    TaskP_Params_init(&taskParams4);
    taskParams4.name         = "I2c_TxTask4";
    taskParams4.stackSize    = sizeof(I2c_Task4Stack);
    taskParams4.stack        = I2c_Task4Stack;
    taskParams4.priority     = I2C_TASK_PRIORITY;
    taskParams4.coreAffinity = I2C_CORE3_MASK;
    taskParams4.args         = (void *)&I2c_Task4Params;
    taskParams4.taskMain     = I2c_transferWorkerTask;

    status = TaskP_construct(&I2c_Task4Obj, &taskParams4);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Join all 4 tasks */
    for (i = 0U; i < 4U; i++)
    {
        status = SemaphoreP_pend(&I2c_DoneSem, I2C_JOIN_TIMEOUT_MS);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    res1 = I2c_Task1Params.result;
    res2 = I2c_Task2Params.result;
    res3 = I2c_Task3Params.result;
    res4 = I2c_Task4Params.result;

    /* Clean up */
    ClockP_usleep(2000U);
    TaskP_destruct(&I2c_Task1Obj);
    TaskP_destruct(&I2c_Task2Obj);
    TaskP_destruct(&I2c_Task3Obj);
    TaskP_destruct(&I2c_Task4Obj);
    SemaphoreP_destruct(&I2c_InstanceMutex);
    SemaphoreP_destruct(&I2c_DoneSem);

    /* Validate execution results */
    DebugP_assert(SystemP_SUCCESS == res1);
    DebugP_assert(SystemP_SUCCESS == res2);
    DebugP_assert(SystemP_SUCCESS == res3);
    DebugP_assert(SystemP_SUCCESS == res4);

    DebugP_log("All tests have passed!!\r\n");
}

