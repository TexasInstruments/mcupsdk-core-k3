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
 * \file mcan_concurrent_smp.c
 *
 * \brief FreeRTOS SMP example for MCAN peripheral using the same driver/hardware instance.
 *
 * Demonstrates and validates concurrent CAN FD data transfers by 4 worker
 * tasks executing on different A53 SMP cores (Cores 0, 1, 2, and 3) accessing the SAME
 * MCAN instance with Mutex and Semaphore synchronization.
 */

/* ========================================================================== */
/*                             Include Files                                  */
/* ========================================================================== */
#include <stdio.h>
#include <drivers/mcan.h>
#include <kernel/dpl/AddrTranslateP.h>
#include "ti_drivers_config.h"
#include "ti_drivers_open_close.h"
#include "ti_board_open_close.h"
#include <kernel/dpl/DebugP.h>
#include <kernel/dpl/ClockP.h>
#include <kernel/dpl/TaskP.h>
#include <kernel/dpl/SemaphoreP.h>
#include "FreeRTOS.h"
#include "task.h"
#include "mcan_config.h"

/* Core ID query function for A53 SMP */
extern uint64_t Armv8_getCoreId(void);

/* ========================================================================== */
/*                           Macros & Defines                                 */
/* ========================================================================== */
#define MCAN_TEST_BASE_ADDR                      (CONFIG_MCAN0_BASE_ADDR)
#define MCAN_TEST_STD_ID_MASK                    (0x7FFU)
#define MCAN_TEST_STD_ID_SHIFT                   (18U)
#define MCAN_TEST_EXT_ID_MASK                    (0x1FFFFFFFU)
#define MCAN_TEST_DATA_SIZE_BYTES                (64U)

#define MCAN_TEST_TASK_STACK_SIZE                (8U * 1024U)
#define MCAN_TEST_TASK_PRIORITY                  (3U)
#define MCAN_TEST_JOIN_TIMEOUT_MS                (30000U)
#define MCAN_TEST_POLL_TIMEOUT_COUNT             (1000000U)

/* Allocate Message RAM memory section for 4 standard ID filter elements and 4 Tx/Rx buffers */
#define MCAN_TEST_STD_ID_FILTER_CNT              (4U)
#define MCAN_TEST_EXT_ID_FILTER_CNT              (0U)
#define MCAN_TEST_TX_BUFF_CNT                    (4U)
#define MCAN_TEST_TX_FIFO_CNT                    (0U)
#define MCAN_TEST_TX_EVENT_FIFO_CNT              (0U)
#define MCAN_TEST_FIFO_0_CNT                     (0U)
#define MCAN_TEST_FIFO_1_CNT                     (0U)

/* Standard CAN IDs for worker tasks */
#define MCAN_TEST_TASK1_STD_ID                   (0xC1U)
#define MCAN_TEST_TASK2_STD_ID                   (0xC2U)
#define MCAN_TEST_TASK3_STD_ID                   (0xC3U)
#define MCAN_TEST_TASK4_STD_ID                   (0xC4U)

/* Dedicated Buffer indices for worker tasks */
#define MCAN_TEST_TASK1_BUF_NUM                  (0U)
#define MCAN_TEST_TASK2_BUF_NUM                  (1U)
#define MCAN_TEST_TASK3_BUF_NUM                  (2U)
#define MCAN_TEST_TASK4_BUF_NUM                  (3U)

#define MCAN_TEST_CORE0_MASK                     (1U << 0)
#define MCAN_TEST_CORE1_MASK                     (1U << 1)
#define MCAN_TEST_CORE2_MASK                     (1U << 2)
#define MCAN_TEST_CORE3_MASK                     (1U << 3)

/* ========================================================================== */
/*                              Structures                                    */
/* ========================================================================== */

/**
 * \brief Parameters passed to each SMP MCAN worker task.
 */
typedef struct {
    uint32_t          baseAddr;       /**< Translated base address of shared MCAN instance */
    uint32_t          taskId;         /**< Unique task ID (1, 2, 3, or 4) */
    uint32_t          bufNum;         /**< Dedicated Buffer number (0, 1, 2, or 3) */
    uint32_t          stdId;          /**< 11-bit CAN standard message ID */
    uint8_t           patternSeed;    /**< Initial seed value for TX pattern */
    uint32_t          numTransfers;   /**< Number of transfer iterations */
    volatile int32_t  result;         /**< Execution result status */
} Mcan_TaskParams;

/* ========================================================================== */
/*                            Global Variables                                */
/* ========================================================================== */

/**
 * \brief Synchronization objects:
 * - Mcan_InstanceMutex: Mutex to serialize controller hardware access to the shared MCAN instance.
 * - Mcan_DoneSem: Counting semaphore to synchronize worker task completion.
 */
static SemaphoreP_Object Mcan_InstanceMutex;
static SemaphoreP_Object Mcan_DoneSem;

/* Task Stacks */
static uint8_t Mcan_Task1Stack[MCAN_TEST_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t Mcan_Task2Stack[MCAN_TEST_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t Mcan_Task3Stack[MCAN_TEST_TASK_STACK_SIZE] __attribute__((aligned(128)));
static uint8_t Mcan_Task4Stack[MCAN_TEST_TASK_STACK_SIZE] __attribute__((aligned(128)));

/* Task Objects */
static TaskP_Object Mcan_Task1Obj __attribute__((aligned(128)));
static TaskP_Object Mcan_Task2Obj __attribute__((aligned(128)));
static TaskP_Object Mcan_Task3Obj __attribute__((aligned(128)));
static TaskP_Object Mcan_Task4Obj __attribute__((aligned(128)));

/* Task Parameters */
static Mcan_TaskParams Mcan_Task1Params __attribute__((aligned(128)));
static Mcan_TaskParams Mcan_Task2Params __attribute__((aligned(128)));
static Mcan_TaskParams Mcan_Task3Params __attribute__((aligned(128)));
static Mcan_TaskParams Mcan_Task4Params __attribute__((aligned(128)));

/* Cached translated MCAN base address */
static uint32_t Mcan_BaseAddr;

/* ========================================================================== */
/*                          Function Declarations                             */
/* ========================================================================== */
static int32_t Mcan_initInstance(uint32_t baseAddr);
static void Mcan_workerTask(void *args);
void mcan_concurrent_smp_main(void *args);

/* ========================================================================== */
/*                          Function Definitions                              */
/* ========================================================================== */

/**
 * \brief Configures the shared MCAN instance into CAN FD internal loopback mode
 *        with 4 dedicated standard ID filter elements and buffers.
 */
static int32_t Mcan_initInstance(uint32_t baseAddr)
{
    MCAN_StdMsgIDFilterElement stdFiltElem[MCAN_TEST_STD_ID_FILTER_CNT] = {0U};
    MCAN_InitParams            initParams = {0U};
    MCAN_ConfigParams          configParams = {0U};
    MCAN_MsgRAMConfigParams    msgRAMConfigParams = {0U};
    MCAN_BitTimingParams       bitTimes = {0U};
    uint32_t  i;
    int32_t   status = SystemP_SUCCESS;
    uint32_t  timeout;

    /* Wait for memory initialization to complete */
    timeout = 100000U;
    while ((FALSE == MCAN_isMemInitDone(baseAddr)) && (timeout > 0U))
    {
        timeout--;
    }
    if (timeout == 0U)
    {
        status = SystemP_TIMEOUT;
        DebugP_logError("[MCAN] Memory initialization timed out at base 0x%08X\r\n", baseAddr);
    }

    /* Put MCAN in SW initialization mode */
    if (SystemP_SUCCESS == status)
    {
        timeout = 100000U;
        MCAN_setOpMode(baseAddr, MCAN_OPERATION_MODE_SW_INIT);
        while ((MCAN_OPERATION_MODE_SW_INIT != MCAN_getOpMode(baseAddr)) && (timeout > 0U))
        {
            timeout--;
        }
        if (timeout == 0U)
        {
            status = SystemP_TIMEOUT;
            DebugP_logError("[MCAN] Failed to switch to SW_INIT mode: timeout!\r\n");
        }
    }

    /* Configure parameters and Message RAM */
    if (SystemP_SUCCESS == status)
    {
        /* Initialize MCAN module initParams */
        MCAN_initOperModeParams(&initParams);
        initParams.fdMode    = TRUE;
        initParams.brsEnable = TRUE;

        /* Initialize MCAN module Global Filter Params */
        MCAN_initGlobalFilterConfigParams(&configParams);

        /* Initialize MCAN module Bit Time Params (1 Mbps nominal, 5 Mbps data) */
        MCAN_initSetBitTimeParams(&bitTimes);

        /* Initialize Message RAM configuration */
        MCAN_initMsgRamConfigParams(&msgRAMConfigParams);
        msgRAMConfigParams.lss             = MCAN_TEST_STD_ID_FILTER_CNT;
        msgRAMConfigParams.lse             = MCAN_TEST_EXT_ID_FILTER_CNT;
        msgRAMConfigParams.txBufCnt        = MCAN_TEST_TX_BUFF_CNT;
        msgRAMConfigParams.txFIFOCnt       = MCAN_TEST_TX_FIFO_CNT;
        msgRAMConfigParams.txBufMode       = MCAN_TX_MEM_TYPE_BUF;
        msgRAMConfigParams.txEventFIFOCnt  = MCAN_TEST_TX_EVENT_FIFO_CNT;
        msgRAMConfigParams.rxFIFO0Cnt      = MCAN_TEST_FIFO_0_CNT;
        msgRAMConfigParams.rxFIFO1Cnt      = MCAN_TEST_FIFO_1_CNT;
        msgRAMConfigParams.rxFIFO0OpMode   = MCAN_RX_FIFO_OPERATION_MODE_BLOCKING;
        msgRAMConfigParams.rxFIFO1OpMode   = MCAN_RX_FIFO_OPERATION_MODE_BLOCKING;

        status = MCAN_calcMsgRamParamsStartAddr(&msgRAMConfigParams);
        if (status != CSL_PASS)
        {
            DebugP_logError("[MCAN SMP] Message RAM start address calculation failed: %d\r\n", status);
            status = SystemP_FAILURE;
        }
    }

    /* Configure hardware and filters */
    if (SystemP_SUCCESS == status)
    {
        /* Configure filter 0 to store message with MCAN_TEST_TASK1_STD_ID in Buffer 0 */
        stdFiltElem[0].sfid1 = MCAN_TEST_TASK1_STD_ID;
        stdFiltElem[0].sfid2 = MCAN_TEST_TASK1_BUF_NUM;
        stdFiltElem[0].sfec  = MCAN_STD_FILT_ELEM_BUFFER;
        stdFiltElem[0].sft   = MCAN_STD_FILT_TYPE_RANGE;

        /* Configure filter 1 to store message with MCAN_TEST_TASK2_STD_ID in Buffer 1 */
        stdFiltElem[1].sfid1 = MCAN_TEST_TASK2_STD_ID;
        stdFiltElem[1].sfid2 = MCAN_TEST_TASK2_BUF_NUM;
        stdFiltElem[1].sfec  = MCAN_STD_FILT_ELEM_BUFFER;
        stdFiltElem[1].sft   = MCAN_STD_FILT_TYPE_RANGE;

        /* Configure filter 2 to store message with MCAN_TEST_TASK3_STD_ID in Buffer 2 */
        stdFiltElem[2].sfid1 = MCAN_TEST_TASK3_STD_ID;
        stdFiltElem[2].sfid2 = MCAN_TEST_TASK3_BUF_NUM;
        stdFiltElem[2].sfec  = MCAN_STD_FILT_ELEM_BUFFER;
        stdFiltElem[2].sft   = MCAN_STD_FILT_TYPE_RANGE;

        /* Configure filter 3 to store message with MCAN_TEST_TASK4_STD_ID in Buffer 3 */
        stdFiltElem[3].sfid1 = MCAN_TEST_TASK4_STD_ID;
        stdFiltElem[3].sfid2 = MCAN_TEST_TASK4_BUF_NUM;
        stdFiltElem[3].sfec  = MCAN_STD_FILT_ELEM_BUFFER;
        stdFiltElem[3].sft   = MCAN_STD_FILT_TYPE_RANGE;

        /* Initialize MCAN core hardware */
        MCAN_init(baseAddr, &initParams);
        MCAN_config(baseAddr, &configParams);
        MCAN_setBitTime(baseAddr, &bitTimes);
        MCAN_msgRAMConfig(baseAddr, &msgRAMConfigParams);
        MCAN_setExtIDAndMask(baseAddr, MCAN_TEST_EXT_ID_MASK);

        for (i = 0U; i < MCAN_TEST_STD_ID_FILTER_CNT; i++)
        {
            MCAN_addStdMsgIDFilter(baseAddr, i, &stdFiltElem[i]);
        }

        /* Enable Internal Loopback mode for isolated multi-task data loopback */
        MCAN_lpbkModeEnable(baseAddr, MCAN_LPBK_MODE_INTERNAL, TRUE);

        /* Take MCAN out of SW initialization mode into normal operation */
        timeout = 100000U;
        MCAN_setOpMode(baseAddr, MCAN_OPERATION_MODE_NORMAL);
        while ((MCAN_OPERATION_MODE_NORMAL != MCAN_getOpMode(baseAddr)) && (timeout > 0U))
        {
            timeout--;
        }
        if (timeout == 0U)
        {
            status = SystemP_TIMEOUT;
            DebugP_logError("[MCAN] Failed to enter NORMAL mode (bus not synchronized/idle)!\r\n");
        }
    }

    return status;
}

/**
 * \brief Worker task function executing on an SMP core.
 *        Constructs a unique CAN FD payload, acquires the instance mutex,
 *        writes to Msg RAM, triggers transmission, polls for loopback reception,
 *        releases the mutex, and validates received payload.
 */
static void Mcan_workerTask(void *args)
{
    Mcan_TaskParams *p = (Mcan_TaskParams *)args;
    int32_t retVal = SystemP_SUCCESS;
    uint32_t iter, i;
    MCAN_TxBufElement txMsg;
    MCAN_RxBufElement rxMsg;
    MCAN_RxNewDataStatus newDataStatus;
    uint32_t pollTimeout;

    if ((p == NULL) || (p->baseAddr == 0U))
    {
        DebugP_logError("[MCAN SMP] Invalid task parameters passed\r\n");
        if (p != NULL)
        {
            p->result = SystemP_FAILURE;
        }
        SemaphoreP_post(&Mcan_DoneSem);
        while (1)
        {
            ClockP_usleep(100000U);
        }
    }

    DebugP_log("[MCAN SMP] Task %u starting on Core %u using shared MCAN instance\r\n",
               p->taskId, (uint32_t)Armv8_getCoreId());

    for (iter = 0U; iter < p->numTransfers; iter++)
    {
        /* Prepare CAN FD 64-byte payload with unique seed per task & iteration */
        MCAN_initTxBufElement(&txMsg);
        txMsg.id  = ((p->stdId & MCAN_TEST_STD_ID_MASK) << MCAN_TEST_STD_ID_SHIFT);
        txMsg.dlc = MCAN_DATA_SIZE_64BYTES;
        txMsg.fdf = TRUE;
        txMsg.brs = TRUE;
        txMsg.xtd = FALSE;
        for (i = 0U; i < MCAN_TEST_DATA_SIZE_BYTES; i++)
        {
            txMsg.data[i] = (uint8_t)(p->patternSeed + (uint8_t)iter + (uint8_t)i);
        }

        /* Acquire mutex to serialize hardware message RAM access and transmission on the shared instance */
        retVal = SemaphoreP_pend(&Mcan_InstanceMutex, SystemP_WAIT_FOREVER);
        if (retVal != SystemP_SUCCESS)
        {
            DebugP_logError("[MCAN SMP] Task %u: Failed to acquire instance mutex on Core %u\r\n",
                            p->taskId, (uint32_t)Armv8_getCoreId());
            retVal = SystemP_FAILURE;
            break;
        }

        /* Write message to dedicated Msg RAM Tx buffer */
        MCAN_writeMsgRam(p->baseAddr, MCAN_MEM_TYPE_BUF, p->bufNum, &txMsg);

        /* Add transmission request for dedicated buffer */
        retVal = MCAN_txBufAddReq(p->baseAddr, p->bufNum);
        if (retVal != CSL_PASS)
        {
            DebugP_logError("[MCAN SMP] Task %u: Tx request failed on iter %u\r\n", p->taskId, iter);
            SemaphoreP_post(&Mcan_InstanceMutex);
            retVal = SystemP_FAILURE;
            break;
        }

        /* Wait for transmission to complete */
        pollTimeout = MCAN_TEST_POLL_TIMEOUT_COUNT;
        while (((MCAN_getTxBufReqPend(p->baseAddr) & (1U << p->bufNum)) != 0U) && (pollTimeout > 0U))
        {
            pollTimeout--;
        }
        if (pollTimeout == 0U)
        {
            DebugP_logError("[MCAN SMP] Task %u: Tx buffer pending timeout on iter %u\r\n", p->taskId, iter);
            SemaphoreP_post(&Mcan_InstanceMutex);
            retVal = SystemP_FAILURE;
            break;
        }

        /* Wait for internal loopback message to arrive in dedicated Rx buffer */
        pollTimeout = MCAN_TEST_POLL_TIMEOUT_COUNT;
        do
        {
            MCAN_getNewDataStatus(p->baseAddr, &newDataStatus);
            pollTimeout--;
        } while (((newDataStatus.statusLow & (1U << p->bufNum)) == 0U) && (pollTimeout > 0U));

        if (pollTimeout == 0U)
        {
            DebugP_logError("[MCAN SMP] Task %u: Rx new data wait timeout on iter %u\r\n", p->taskId, iter);
            SemaphoreP_post(&Mcan_InstanceMutex);
            retVal = SystemP_FAILURE;
            break;
        }

        /* Clear new data flag for the buffer */
        MCAN_clearNewDataStatus(p->baseAddr, &newDataStatus);

        /* Read received CAN FD message from Msg RAM */
        MCAN_readMsgRam(p->baseAddr, MCAN_MEM_TYPE_BUF, p->bufNum, MCAN_RX_FIFO_NUM_0, &rxMsg);

        /* Release mutex following transaction completion */
        SemaphoreP_post(&Mcan_InstanceMutex);

        /* Validate message ID */
        if (((rxMsg.id >> MCAN_TEST_STD_ID_SHIFT) & MCAN_TEST_STD_ID_MASK) != p->stdId)
        {
            DebugP_logError("[MCAN SMP] Task %u: ID mismatch: expected 0x%03X, got 0x%03X on iter %u\r\n",
                            p->taskId, p->stdId,
                            (rxMsg.id >> MCAN_TEST_STD_ID_SHIFT) & MCAN_TEST_STD_ID_MASK, iter);
            retVal = SystemP_FAILURE;
            break;
        }

        /* Validate 64-byte payload */
        for (i = 0U; i < MCAN_TEST_DATA_SIZE_BYTES; i++)
        {
            if (txMsg.data[i] != rxMsg.data[i])
            {
                DebugP_logError("[MCAN SMP] Task %u: Data mismatch at byte %u: expected 0x%02X, got 0x%02X on iter %u\r\n",
                                p->taskId, i, txMsg.data[i], rxMsg.data[i], iter);
                retVal = SystemP_FAILURE;
                break;
            }
        }
        if (retVal != SystemP_SUCCESS)
        {
            break;
        }

        /* Yield briefly between iterations to allow other SMP cores and scheduler to service events */
        ClockP_usleep(500U);
    }

    if (retVal == SystemP_SUCCESS)
    {
        DebugP_log("[MCAN SMP] Task %u completed %u transfer successfully on Core %u\r\n",
                   p->taskId, p->numTransfers, (uint32_t)Armv8_getCoreId());
    }

    p->result = retVal;
    SemaphoreP_post(&Mcan_DoneSem);
    while (1)
    {
        ClockP_usleep(100000U);
    }
}

/* ========================================================================== */
/*                          Example Main                                      */
/* ========================================================================== */

/**
 * \brief Concurrent CAN FD loopback transfers initiated by 4 SMP tasks
 *        running across Cores 0, 1, 2, and 3 using the SAME MCAN instance.
 *        Mutex serializes hardware Msg RAM access; counting semaphore joins tasks.
 */
void mcan_concurrent_smp_main(void *args)
{
    int32_t status;
    int32_t res1, res2, res3, res4;
    TaskP_Params taskParams1, taskParams2, taskParams3, taskParams4;
    uint32_t i;

    (void)args;

    /* Translate physical MCAN instance base address to local core address */
    Mcan_BaseAddr = (uint32_t)(uintptr_t) AddrTranslateP_getLocalAddr(MCAN_TEST_BASE_ADDR);

    /* Initialize and configure shared MCAN instance for internal loopback */
    status = Mcan_initInstance(Mcan_BaseAddr);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Construct mutex for instance safety and counting semaphore for task join */
    status = SemaphoreP_constructMutex(&Mcan_InstanceMutex);
    DebugP_assert(SystemP_SUCCESS == status);

    status = SemaphoreP_constructCounting(&Mcan_DoneSem, 0U, 4U);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Configure Task 1 parameters */
    Mcan_Task1Params.baseAddr     = Mcan_BaseAddr;
    Mcan_Task1Params.taskId       = 1U;
    Mcan_Task1Params.bufNum       = MCAN_TEST_TASK1_BUF_NUM;
    Mcan_Task1Params.stdId        = MCAN_TEST_TASK1_STD_ID;
    Mcan_Task1Params.patternSeed  = 0x11U;
    Mcan_Task1Params.numTransfers = 1U;
    Mcan_Task1Params.result       = SystemP_FAILURE;

    /* Configure Task 2 parameters */
    Mcan_Task2Params.baseAddr     = Mcan_BaseAddr;
    Mcan_Task2Params.taskId       = 2U;
    Mcan_Task2Params.bufNum       = MCAN_TEST_TASK2_BUF_NUM;
    Mcan_Task2Params.stdId        = MCAN_TEST_TASK2_STD_ID;
    Mcan_Task2Params.patternSeed  = 0x77U;
    Mcan_Task2Params.numTransfers = 1U;
    Mcan_Task2Params.result       = SystemP_FAILURE;

    /* Configure Task 3 parameters */
    Mcan_Task3Params.baseAddr     = Mcan_BaseAddr;
    Mcan_Task3Params.taskId       = 3U;
    Mcan_Task3Params.bufNum       = MCAN_TEST_TASK3_BUF_NUM;
    Mcan_Task3Params.stdId        = MCAN_TEST_TASK3_STD_ID;
    Mcan_Task3Params.patternSeed  = 0x33U;
    Mcan_Task3Params.numTransfers = 1U;
    Mcan_Task3Params.result       = SystemP_FAILURE;

    /* Configure Task 4 parameters */
    Mcan_Task4Params.baseAddr     = Mcan_BaseAddr;
    Mcan_Task4Params.taskId       = 4U;
    Mcan_Task4Params.bufNum       = MCAN_TEST_TASK4_BUF_NUM;
    Mcan_Task4Params.stdId        = MCAN_TEST_TASK4_STD_ID;
    Mcan_Task4Params.patternSeed  = 0x55U;
    Mcan_Task4Params.numTransfers = 1U;
    Mcan_Task4Params.result       = SystemP_FAILURE;

    /* Create Task 1 pinned to Core 0 */
    TaskP_Params_init(&taskParams1);
    taskParams1.name         = "MCAN_SMP_T1";
    taskParams1.priority     = MCAN_TEST_TASK_PRIORITY;
    taskParams1.stack        = Mcan_Task1Stack;
    taskParams1.stackSize    = sizeof(Mcan_Task1Stack);
    taskParams1.taskMain     = Mcan_workerTask;
    taskParams1.args         = &Mcan_Task1Params;
    taskParams1.coreAffinity = MCAN_TEST_CORE0_MASK;
    status = TaskP_construct(&Mcan_Task1Obj, &taskParams1);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 2 pinned to Core 1 */
    TaskP_Params_init(&taskParams2);
    taskParams2.name         = "MCAN_SMP_T2";
    taskParams2.priority     = MCAN_TEST_TASK_PRIORITY;
    taskParams2.stack        = Mcan_Task2Stack;
    taskParams2.stackSize    = sizeof(Mcan_Task2Stack);
    taskParams2.taskMain     = Mcan_workerTask;
    taskParams2.args         = &Mcan_Task2Params;
    taskParams2.coreAffinity = MCAN_TEST_CORE1_MASK;
    status = TaskP_construct(&Mcan_Task2Obj, &taskParams2);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 3 pinned to Core 2 */
    TaskP_Params_init(&taskParams3);
    taskParams3.name         = "MCAN_SMP_T3";
    taskParams3.priority     = MCAN_TEST_TASK_PRIORITY;
    taskParams3.stack        = Mcan_Task3Stack;
    taskParams3.stackSize    = sizeof(Mcan_Task3Stack);
    taskParams3.taskMain     = Mcan_workerTask;
    taskParams3.args         = &Mcan_Task3Params;
    taskParams3.coreAffinity = MCAN_TEST_CORE2_MASK;
    status = TaskP_construct(&Mcan_Task3Obj, &taskParams3);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 4 pinned to Core 3 */
    TaskP_Params_init(&taskParams4);
    taskParams4.name         = "MCAN_SMP_T4";
    taskParams4.priority     = MCAN_TEST_TASK_PRIORITY;
    taskParams4.stack        = Mcan_Task4Stack;
    taskParams4.stackSize    = sizeof(Mcan_Task4Stack);
    taskParams4.taskMain     = Mcan_workerTask;
    taskParams4.args         = &Mcan_Task4Params;
    taskParams4.coreAffinity = MCAN_TEST_CORE3_MASK;
    status = TaskP_construct(&Mcan_Task4Obj, &taskParams4);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Wait for all 4 tasks to complete using join semaphore */
    for (i = 0U; i < 4U; i++)
    {
        status = SemaphoreP_pend(&Mcan_DoneSem, MCAN_TEST_JOIN_TIMEOUT_MS);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    /* Allow worker tasks on secondary cores to complete context switch and exit cleanly */
    ClockP_usleep(2000U);

    res1 = Mcan_Task1Params.result;
    res2 = Mcan_Task2Params.result;
    res3 = Mcan_Task3Params.result;
    res4 = Mcan_Task4Params.result;

    /* Teardown */
    TaskP_destruct(&Mcan_Task1Obj);
    TaskP_destruct(&Mcan_Task2Obj);
    TaskP_destruct(&Mcan_Task3Obj);
    TaskP_destruct(&Mcan_Task4Obj);
    SemaphoreP_destruct(&Mcan_InstanceMutex);
    SemaphoreP_destruct(&Mcan_DoneSem);

    /* Validate results for all 4 tasks */
    DebugP_assert(SystemP_SUCCESS == res1);
    DebugP_assert(SystemP_SUCCESS == res2);
    DebugP_assert(SystemP_SUCCESS == res3);
    DebugP_assert(SystemP_SUCCESS == res4);

    DebugP_log("All tests have passed!!\r\n");
}

