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
 *  \file gpio_state_sync_smp.c
 *
 *  \brief FreeRTOS SMP example for GPIO driver demonstrating inter-core
 *         state synchronization and readback verification across all 4 A53
 *         SMP cores on the SAME GPIO instance.
 */

/* ========================================================================== */
/*                             Include Files                                  */
/* ========================================================================== */

#include <stdio.h>
#include <string.h>
#include <inttypes.h>
#include <kernel/dpl/DebugP.h>
#include <kernel/dpl/ClockP.h>
#include <kernel/dpl/SemaphoreP.h>
#include <kernel/dpl/TaskP.h>
#include <kernel/dpl/AddrTranslateP.h>
#include <drivers/gpio.h>
#include <drivers/hw_include/cslr_soc.h>
#include "ti_drivers_config.h"
#include "FreeRTOS.h"
#include "task.h"

/* ========================================================================== */
/*                           Macros & Typedefs                                */
/* ========================================================================== */

#define GPIO_TEST_TASK1_PRI             (2U)
#define GPIO_TEST_TASK2_PRI             (2U)
#define GPIO_TEST_TASK3_PRI             (2U)
#define GPIO_TEST_TASK4_PRI             (2U)
#define GPIO_TEST_TASK_STACK_SIZE       (4096U)
#define GPIO_TEST_JOIN_TIMEOUT_MS       (5000U)
#define GPIO_TEST_NUM_TASKS             (4U)

#define GPIO_TEST_CORE0_MASK            (1U << 0)
#define GPIO_TEST_CORE1_MASK            (1U << 1)
#define GPIO_TEST_CORE2_MASK            (1U << 2)
#define GPIO_TEST_CORE3_MASK            (1U << 3)

/* ========================================================================== */
/*                         Structures and Enums                               */
/* ========================================================================== */

typedef struct {
    uint32_t taskId;
    uint32_t coreMask;
    uint32_t iterations;
    volatile int32_t status;
} Gpio_TaskParams;

/* ========================================================================== */
/*                 External Functions Declaration                             */
/* ========================================================================== */

extern uint64_t Armv8_getCoreId(void);

/* ========================================================================== */
/*                            Global Variables                                */
/* ========================================================================== */

/* Shared GPIO instance base address and pin number */
static uint32_t Gpio_BaseAddr;
static uint32_t Gpio_PinNum;

/* Mutex for thread-safe access to the shared GPIO instance */
static SemaphoreP_Object Gpio_InstanceMutex;

/* Counting semaphore to wait for worker tasks */
static SemaphoreP_Object Gpio_DoneSem;

/* Handshake synchronization semaphores across all 4 cores */
static SemaphoreP_Object Gpio_SyncSem1;
static SemaphoreP_Object Gpio_SyncSem2;
static SemaphoreP_Object Gpio_SyncSem3;
static SemaphoreP_Object Gpio_SyncSem4;

/* Statically allocated Task objects to prevent SMP stack corruption */
static TaskP_Object Gpio_Task1Obj __attribute__((aligned(128)));
static TaskP_Object Gpio_Task2Obj __attribute__((aligned(128)));
static TaskP_Object Gpio_Task3Obj __attribute__((aligned(128)));
static TaskP_Object Gpio_Task4Obj __attribute__((aligned(128)));

static uint8_t Gpio_Task1Stack[GPIO_TEST_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t Gpio_Task2Stack[GPIO_TEST_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t Gpio_Task3Stack[GPIO_TEST_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t Gpio_Task4Stack[GPIO_TEST_TASK_STACK_SIZE] __attribute__((aligned(128)));

/* Parameters for test tasks */
static Gpio_TaskParams Gpio_Task1Params __attribute__((aligned(128)));
static Gpio_TaskParams Gpio_Task2Params __attribute__((aligned(128)));
static Gpio_TaskParams Gpio_Task3Params __attribute__((aligned(128)));
static Gpio_TaskParams Gpio_Task4Params __attribute__((aligned(128)));

/* ========================================================================== */
/*                          Function Declarations                             */
/* ========================================================================== */

static void Gpio_syncTask1(void *args);
static void Gpio_syncTask2(void *args);
static void Gpio_syncTask3(void *args);
static void Gpio_syncTask4(void *args);
void gpio_state_sync_smp_main(void *args);

/* ========================================================================== */
/*                          Function Definitions                              */
/* ========================================================================== */

/**
 * \brief Task 1 for Inter-Core State Synchronization (Runs on Core 0)
 */
static void Gpio_syncTask1(void *args)
{
    Gpio_TaskParams *p = (Gpio_TaskParams *)args;
    uint32_t pinVal;
    int32_t status;

    DebugP_log("[GPIO SMP] Sync Task 1 starting on Core %u\r\n", (uint32_t)Armv8_getCoreId());
    p->status = SystemP_SUCCESS;

    /* Core 0 acquires mutex, sets pin to OUTPUT and writes HIGH */
    status = SemaphoreP_pend(&Gpio_InstanceMutex, SystemP_WAIT_FOREVER);
    if (status != SystemP_SUCCESS)
    {
        p->status = SystemP_FAILURE;
        SemaphoreP_post(&Gpio_SyncSem1);
        SemaphoreP_post(&Gpio_DoneSem);
        while (1)
        {
            ClockP_usleep(100000U);
        }
    }

    GPIO_setDirMode(Gpio_BaseAddr, Gpio_PinNum, GPIO_DIRECTION_OUTPUT);
    GPIO_pinWriteHigh(Gpio_BaseAddr, Gpio_PinNum);
    ClockP_usleep(20U);
    pinVal = GPIO_pinOutValueRead(Gpio_BaseAddr, Gpio_PinNum);
    if (pinVal != GPIO_PIN_HIGH)
    {
        DebugP_log("ERROR: [GPIO SMP] Sync Task 1 failed HIGH write verification\r\n");
        p->status = SystemP_FAILURE;
    }
    SemaphoreP_post(&Gpio_InstanceMutex);

    /* Signal Task 2 that pin is HIGH */
    SemaphoreP_post(&Gpio_SyncSem1);

    /* Wait for Task 4 to write LOW */
    SemaphoreP_pend(&Gpio_SyncSem4, SystemP_WAIT_FOREVER);

    /* Core 0 reads back pin on same instance and verifies LOW */
    status = SemaphoreP_pend(&Gpio_InstanceMutex, SystemP_WAIT_FOREVER);
    if (status != SystemP_SUCCESS)
    {
        p->status = SystemP_FAILURE;
    }
    else
    {
        pinVal = GPIO_pinOutValueRead(Gpio_BaseAddr, Gpio_PinNum);
        if (pinVal != GPIO_PIN_LOW)
        {
            DebugP_log("ERROR: [GPIO SMP] Sync Task 1 expected LOW after Task 4 write, got %u\r\n", pinVal);
            p->status = SystemP_FAILURE;
        }
        else
        {
            DebugP_log("[GPIO SMP] Sync Task 1 confirmed LOW state set by Core 3\r\n");
        }
        SemaphoreP_post(&Gpio_InstanceMutex);
    }

    ClockP_usleep(2000U);
    SemaphoreP_post(&Gpio_DoneSem);
    while (1)
    {
        ClockP_usleep(100000U);
    }
}

/**
 * \brief Task 2 for Inter-Core State Synchronization (Runs on Core 1)
 */
static void Gpio_syncTask2(void *args)
{
    Gpio_TaskParams *p = (Gpio_TaskParams *)args;
    uint32_t pinVal;
    int32_t status;

    DebugP_log("[GPIO SMP] Sync Task 2 starting on Core %u\r\n", (uint32_t)Armv8_getCoreId());
    p->status = SystemP_SUCCESS;

    /* Wait for Task 1 to set pin HIGH */
    SemaphoreP_pend(&Gpio_SyncSem1, SystemP_WAIT_FOREVER);

    /* Core 1 verifies pin is HIGH on same instance */
    status = SemaphoreP_pend(&Gpio_InstanceMutex, SystemP_WAIT_FOREVER);
    if (status != SystemP_SUCCESS)
    {
        p->status = SystemP_FAILURE;
        SemaphoreP_post(&Gpio_SyncSem2);
        SemaphoreP_post(&Gpio_DoneSem);
        while (1)
        {
            ClockP_usleep(100000U);
        }
    }

    pinVal = GPIO_pinOutValueRead(Gpio_BaseAddr, Gpio_PinNum);
    if (pinVal != GPIO_PIN_HIGH)
    {
        DebugP_log("ERROR: [GPIO SMP] Sync Task 2 expected HIGH set by Core 0, got %u\r\n", pinVal);
        p->status = SystemP_FAILURE;
    }
    else
    {
        DebugP_log("[GPIO SMP] Sync Task 2 confirmed HIGH state set by Core 0\r\n");
    }

    /* Core 1 writes LOW */
    GPIO_pinWriteLow(Gpio_BaseAddr, Gpio_PinNum);
    ClockP_usleep(20U);
    pinVal = GPIO_pinOutValueRead(Gpio_BaseAddr, Gpio_PinNum);
    if (pinVal != GPIO_PIN_LOW)
    {
        DebugP_log("ERROR: [GPIO SMP] Sync Task 2 failed LOW write verification\r\n");
        p->status = SystemP_FAILURE;
    }
    SemaphoreP_post(&Gpio_InstanceMutex);

    /* Signal Task 3 that pin is LOW */
    SemaphoreP_post(&Gpio_SyncSem2);

    ClockP_usleep(2000U);
    SemaphoreP_post(&Gpio_DoneSem);
    while (1)
    {
        ClockP_usleep(100000U);
    }
}

/**
 * \brief Task 3 for Inter-Core State Synchronization (Runs on Core 2)
 */
static void Gpio_syncTask3(void *args)
{
    Gpio_TaskParams *p = (Gpio_TaskParams *)args;
    uint32_t pinVal;
    int32_t status;

    DebugP_log("[GPIO SMP] Sync Task 3 starting on Core %u\r\n", (uint32_t)Armv8_getCoreId());
    p->status = SystemP_SUCCESS;

    /* Wait for Task 2 to set pin LOW */
    SemaphoreP_pend(&Gpio_SyncSem2, SystemP_WAIT_FOREVER);

    /* Core 2 verifies pin is LOW on same instance */
    status = SemaphoreP_pend(&Gpio_InstanceMutex, SystemP_WAIT_FOREVER);
    if (status != SystemP_SUCCESS)
    {
        p->status = SystemP_FAILURE;
        SemaphoreP_post(&Gpio_SyncSem3);
        SemaphoreP_post(&Gpio_DoneSem);
        while (1)
        {
            ClockP_usleep(100000U);
        }
    }

    pinVal = GPIO_pinOutValueRead(Gpio_BaseAddr, Gpio_PinNum);
    if (pinVal != GPIO_PIN_LOW)
    {
        DebugP_log("ERROR: [GPIO SMP] Sync Task 3 expected LOW set by Core 1, got %u\r\n", pinVal);
        p->status = SystemP_FAILURE;
    }
    else
    {
        DebugP_log("[GPIO SMP] Sync Task 3 confirmed LOW state set by Core 1\r\n");
    }

    /* Core 2 writes HIGH */
    GPIO_pinWriteHigh(Gpio_BaseAddr, Gpio_PinNum);
    ClockP_usleep(20U);
    pinVal = GPIO_pinOutValueRead(Gpio_BaseAddr, Gpio_PinNum);
    if (pinVal != GPIO_PIN_HIGH)
    {
        DebugP_log("ERROR: [GPIO SMP] Sync Task 3 failed HIGH write verification\r\n");
        p->status = SystemP_FAILURE;
    }
    SemaphoreP_post(&Gpio_InstanceMutex);

    /* Signal Task 4 that pin is HIGH */
    SemaphoreP_post(&Gpio_SyncSem3);

    ClockP_usleep(2000U);
    SemaphoreP_post(&Gpio_DoneSem);
    while (1)
    {
        ClockP_usleep(100000U);
    }
}

/**
 * \brief Task 4 for Inter-Core State Synchronization (Runs on Core 3)
 */
static void Gpio_syncTask4(void *args)
{
    Gpio_TaskParams *p = (Gpio_TaskParams *)args;
    uint32_t pinVal;
    int32_t status;

    DebugP_log("[GPIO SMP] Sync Task 4 starting on Core %u\r\n", (uint32_t)Armv8_getCoreId());
    p->status = SystemP_SUCCESS;

    /* Wait for Task 3 to set pin HIGH */
    SemaphoreP_pend(&Gpio_SyncSem3, SystemP_WAIT_FOREVER);

    /* Core 3 verifies pin is HIGH on same instance */
    status = SemaphoreP_pend(&Gpio_InstanceMutex, SystemP_WAIT_FOREVER);
    if (status != SystemP_SUCCESS)
    {
        p->status = SystemP_FAILURE;
        SemaphoreP_post(&Gpio_SyncSem4);
        SemaphoreP_post(&Gpio_DoneSem);
        while (1)
        {
            ClockP_usleep(100000U);
        }
    }

    pinVal = GPIO_pinOutValueRead(Gpio_BaseAddr, Gpio_PinNum);
    if (pinVal != GPIO_PIN_HIGH)
    {
        DebugP_log("ERROR: [GPIO SMP] Sync Task 4 expected HIGH set by Core 2, got %u\r\n", pinVal);
        p->status = SystemP_FAILURE;
    }
    else
    {
        DebugP_log("[GPIO SMP] Sync Task 4 confirmed HIGH state set by Core 2\r\n");
    }

    /* Core 3 writes LOW */
    GPIO_pinWriteLow(Gpio_BaseAddr, Gpio_PinNum);
    ClockP_usleep(20U);
    pinVal = GPIO_pinOutValueRead(Gpio_BaseAddr, Gpio_PinNum);
    if (pinVal != GPIO_PIN_LOW)
    {
        DebugP_log("ERROR: [GPIO SMP] Sync Task 4 failed LOW write verification\r\n");
        p->status = SystemP_FAILURE;
    }
    SemaphoreP_post(&Gpio_InstanceMutex);

    /* Signal Task 1 that pin is LOW */
    SemaphoreP_post(&Gpio_SyncSem4);

    ClockP_usleep(2000U);
    SemaphoreP_post(&Gpio_DoneSem);
    while (1)
    {
        ClockP_usleep(100000U);
    }
}

/**
 * \brief FreeRTOS SMP example main demonstrating inter-core state synchronization
 *        across 4 A53 SMP cores on the same GPIO instance.
 */
void gpio_state_sync_smp_main(void *args)
{
    int32_t status;
    TaskP_Params taskParams1, taskParams2, taskParams3, taskParams4;
    uint32_t i;
    int32_t res1, res2, res3, res4;

    (void)args;

    /* Translate physical GPIO instance base address to local core virtual address */
    Gpio_BaseAddr = (uint32_t)(uintptr_t)AddrTranslateP_getLocalAddr(CONFIG_GPIO0_BASE_ADDR);
    Gpio_PinNum   = CONFIG_GPIO0_PIN;

    /* Construct mutex and synchronization semaphores for all 4 cores */
    status = SemaphoreP_constructMutex(&Gpio_InstanceMutex);
    DebugP_assert(SystemP_SUCCESS == status);

    status = SemaphoreP_constructCounting(&Gpio_DoneSem, 0U, GPIO_TEST_NUM_TASKS);
    DebugP_assert(SystemP_SUCCESS == status);

    status = SemaphoreP_constructBinary(&Gpio_SyncSem1, 0U);
    DebugP_assert(SystemP_SUCCESS == status);

    status = SemaphoreP_constructBinary(&Gpio_SyncSem2, 0U);
    DebugP_assert(SystemP_SUCCESS == status);

    status = SemaphoreP_constructBinary(&Gpio_SyncSem3, 0U);
    DebugP_assert(SystemP_SUCCESS == status);

    status = SemaphoreP_constructBinary(&Gpio_SyncSem4, 0U);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Setup Task 1 pinned to Core 0 */
    Gpio_Task1Params.taskId = 1U;
    Gpio_Task1Params.coreMask = GPIO_TEST_CORE0_MASK;
    Gpio_Task1Params.iterations = 1U;
    Gpio_Task1Params.status = SystemP_SUCCESS;

    TaskP_Params_init(&taskParams1);
    taskParams1.name         = (char *)"GpioSync1";
    taskParams1.stackSize    = GPIO_TEST_TASK_STACK_SIZE;
    taskParams1.stack        = Gpio_Task1Stack;
    taskParams1.priority     = GPIO_TEST_TASK1_PRI;
    taskParams1.coreAffinity = GPIO_TEST_CORE0_MASK;
    taskParams1.args         = (void *)&Gpio_Task1Params;
    taskParams1.taskMain     = Gpio_syncTask1;

    /* Setup Task 2 pinned to Core 1 */
    Gpio_Task2Params.taskId = 2U;
    Gpio_Task2Params.coreMask = GPIO_TEST_CORE1_MASK;
    Gpio_Task2Params.iterations = 1U;
    Gpio_Task2Params.status = SystemP_SUCCESS;

    TaskP_Params_init(&taskParams2);
    taskParams2.name         = (char *)"GpioSync2";
    taskParams2.stackSize    = GPIO_TEST_TASK_STACK_SIZE;
    taskParams2.stack        = Gpio_Task2Stack;
    taskParams2.priority     = GPIO_TEST_TASK2_PRI;
    taskParams2.coreAffinity = GPIO_TEST_CORE1_MASK;
    taskParams2.args         = (void *)&Gpio_Task2Params;
    taskParams2.taskMain     = Gpio_syncTask2;

    /* Setup Task 3 pinned to Core 2 */
    Gpio_Task3Params.taskId = 3U;
    Gpio_Task3Params.coreMask = GPIO_TEST_CORE2_MASK;
    Gpio_Task3Params.iterations = 1U;
    Gpio_Task3Params.status = SystemP_SUCCESS;

    TaskP_Params_init(&taskParams3);
    taskParams3.name         = (char *)"GpioSync3";
    taskParams3.stackSize    = GPIO_TEST_TASK_STACK_SIZE;
    taskParams3.stack        = Gpio_Task3Stack;
    taskParams3.priority     = GPIO_TEST_TASK3_PRI;
    taskParams3.coreAffinity = GPIO_TEST_CORE2_MASK;
    taskParams3.args         = (void *)&Gpio_Task3Params;
    taskParams3.taskMain     = Gpio_syncTask3;

    /* Setup Task 4 pinned to Core 3 */
    Gpio_Task4Params.taskId = 4U;
    Gpio_Task4Params.coreMask = GPIO_TEST_CORE3_MASK;
    Gpio_Task4Params.iterations = 1U;
    Gpio_Task4Params.status = SystemP_SUCCESS;

    TaskP_Params_init(&taskParams4);
    taskParams4.name         = (char *)"GpioSync4";
    taskParams4.stackSize    = GPIO_TEST_TASK_STACK_SIZE;
    taskParams4.stack        = Gpio_Task4Stack;
    taskParams4.priority     = GPIO_TEST_TASK4_PRI;
    taskParams4.coreAffinity = GPIO_TEST_CORE3_MASK;
    taskParams4.args         = (void *)&Gpio_Task4Params;
    taskParams4.taskMain     = Gpio_syncTask4;

    /* Launch all 4 tasks */
    status = TaskP_construct(&Gpio_Task1Obj, &taskParams1);
    DebugP_assert(SystemP_SUCCESS == status);

    status = TaskP_construct(&Gpio_Task2Obj, &taskParams2);
    DebugP_assert(SystemP_SUCCESS == status);

    status = TaskP_construct(&Gpio_Task3Obj, &taskParams3);
    DebugP_assert(SystemP_SUCCESS == status);

    status = TaskP_construct(&Gpio_Task4Obj, &taskParams4);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Wait for all 4 tasks to complete */
    for (i = 0U; i < GPIO_TEST_NUM_TASKS; i++)
    {
        status = SemaphoreP_pend(&Gpio_DoneSem, GPIO_TEST_JOIN_TIMEOUT_MS);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    ClockP_usleep(2000U);

    res1 = Gpio_Task1Params.status;
    res2 = Gpio_Task2Params.status;
    res3 = Gpio_Task3Params.status;
    res4 = Gpio_Task4Params.status;

    /* Clean up */
    TaskP_destruct(&Gpio_Task1Obj);
    TaskP_destruct(&Gpio_Task2Obj);
    TaskP_destruct(&Gpio_Task3Obj);
    TaskP_destruct(&Gpio_Task4Obj);
    SemaphoreP_destruct(&Gpio_SyncSem1);
    SemaphoreP_destruct(&Gpio_SyncSem2);
    SemaphoreP_destruct(&Gpio_SyncSem3);
    SemaphoreP_destruct(&Gpio_SyncSem4);
    SemaphoreP_destruct(&Gpio_DoneSem);
    SemaphoreP_destruct(&Gpio_InstanceMutex);

    /* Verify all 4 tasks succeeded */
    DebugP_assert(SystemP_SUCCESS == res1);
    DebugP_assert(SystemP_SUCCESS == res2);
    DebugP_assert(SystemP_SUCCESS == res3);
    DebugP_assert(SystemP_SUCCESS == res4);

    DebugP_log("All tests have passed!!\r\n");
}

