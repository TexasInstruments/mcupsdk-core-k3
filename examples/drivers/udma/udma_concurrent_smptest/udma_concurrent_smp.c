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
 *  \file udma_concurrent_smp.c
 *
 *  \brief FreeRTOS SMP example for the UDMA driver demonstrating concurrent
 *         block-copy channels configured and executed across 4 SMP cores
 *         using the SAME UDMA driver instance with semaphore/mutex synchronization.
 */

/* ========================================================================== */
/*                             Include Files                                  */
/* ========================================================================== */
#include <stdint.h>
#include <string.h>
#include <inttypes.h>
#include <drivers/udma.h>
#include "ti_drivers_config.h"
#include "ti_drivers_open_close.h"
#include "ti_board_open_close.h"
#include <kernel/dpl/DebugP.h>
#include <kernel/dpl/ClockP.h>
#include <kernel/dpl/TaskP.h>
#include <kernel/dpl/SemaphoreP.h>
#include <kernel/dpl/CacheP.h>
#include "FreeRTOS.h"
#include "task.h"

/* Core ID query function for A53 SMP */
extern uint64_t Armv8_getCoreId(void);

/* ========================================================================== */
/*                           Macros & Defines                                 */
/* ========================================================================== */
#define UDMA_TEST_NUM_BYTES                     (1024U)
#define UDMA_TEST_TRPD_SIZE                     (UDMA_GET_TRPD_TR15_SIZE(1U))
#define UDMA_TEST_TASK_STACK_SIZE               (8U * 1024U)
#define UDMA_TEST_TRANSFER_TIMEOUT_US           (1000000U) /* 1 second timeout */
#define UDMA_TEST_NUM_TASKS                     (4U)
#define UDMA_TEST_JOIN_TIMEOUT_MS               (30000U)
#define UDMA_TEST_CORE0_MASK                    (1U << 0)
#define UDMA_TEST_CORE1_MASK                    (1U << 1)
#define UDMA_TEST_CORE2_MASK                    (1U << 2)
#define UDMA_TEST_CORE3_MASK                    (1U << 3)

/* ========================================================================== */
/*                              Structures                                    */
/* ========================================================================== */
typedef struct {
    Udma_DrvHandle drvHandle;   /**< Pointer to the SAME UDMA driver instance */
    uint32_t       taskId;      /**< Identifier for the task (1 to 4) */
    uint8_t        patternSeed; /**< Seed value for pattern generation */
    uint8_t       *src;         /**< Source buffer */
    uint8_t       *dst;         /**< Destination buffer */
    uint8_t       *trpd;        /**< TRPD memory buffer */
    uint8_t       *fqRingMem;   /**< Free Queue ring memory buffer */
    uint8_t       *cqRingMem;   /**< Completion Queue ring memory buffer */
    volatile int32_t result;    /**< Task execution status result */
} Udma_TaskParams;

/* ========================================================================== */
/*                            Global Variables                                */
/* ========================================================================== */

/* Synchronization objects:
 * - Udma_InstanceMutex: Mutex to protect shared UDMA instance channel open/close operations
 * - Udma_DoneSem: Counting semaphore to synchronize task completion
 */
static SemaphoreP_Object Udma_InstanceMutex;
static SemaphoreP_Object Udma_DoneSem;

/* Task 1 DMA Buffers placed in DDR UDMA section */
static uint8_t Udma_Task1Src[UDMA_TEST_NUM_BYTES]
    __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT), section(".udma_buffer_ddr")));
static uint8_t Udma_Task1Dst[UDMA_TEST_NUM_BYTES]
    __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT), section(".udma_buffer_ddr")));
static uint8_t Udma_Task1Trpd[UDMA_TEST_TRPD_SIZE]
    __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT), section(".udma_buffer_ddr")));
static uint8_t Udma_Task1FqRingMem[UDMA_CACHELINE_ALIGNMENT]
    __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT), section(".udma_buffer_ddr")));
static uint8_t Udma_Task1CqRingMem[UDMA_CACHELINE_ALIGNMENT]
    __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT), section(".udma_buffer_ddr")));

/* Task 2 DMA Buffers placed in DDR UDMA section */
static uint8_t Udma_Task2Src[UDMA_TEST_NUM_BYTES]
    __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT), section(".udma_buffer_ddr")));
static uint8_t Udma_Task2Dst[UDMA_TEST_NUM_BYTES]
    __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT), section(".udma_buffer_ddr")));
static uint8_t Udma_Task2Trpd[UDMA_TEST_TRPD_SIZE]
    __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT), section(".udma_buffer_ddr")));
static uint8_t Udma_Task2FqRingMem[UDMA_CACHELINE_ALIGNMENT]
    __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT), section(".udma_buffer_ddr")));
static uint8_t Udma_Task2CqRingMem[UDMA_CACHELINE_ALIGNMENT]
    __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT), section(".udma_buffer_ddr")));

/* Task 3 DMA Buffers placed in DDR UDMA section */
static uint8_t Udma_Task3Src[UDMA_TEST_NUM_BYTES]
    __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT), section(".udma_buffer_ddr")));
static uint8_t Udma_Task3Dst[UDMA_TEST_NUM_BYTES]
    __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT), section(".udma_buffer_ddr")));
static uint8_t Udma_Task3Trpd[UDMA_TEST_TRPD_SIZE]
    __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT), section(".udma_buffer_ddr")));
static uint8_t Udma_Task3FqRingMem[UDMA_CACHELINE_ALIGNMENT]
    __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT), section(".udma_buffer_ddr")));
static uint8_t Udma_Task3CqRingMem[UDMA_CACHELINE_ALIGNMENT]
    __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT), section(".udma_buffer_ddr")));

/* Task 4 DMA Buffers placed in DDR UDMA section */
static uint8_t Udma_Task4Src[UDMA_TEST_NUM_BYTES]
    __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT), section(".udma_buffer_ddr")));
static uint8_t Udma_Task4Dst[UDMA_TEST_NUM_BYTES]
    __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT), section(".udma_buffer_ddr")));
static uint8_t Udma_Task4Trpd[UDMA_TEST_TRPD_SIZE]
    __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT), section(".udma_buffer_ddr")));
static uint8_t Udma_Task4FqRingMem[UDMA_CACHELINE_ALIGNMENT]
    __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT), section(".udma_buffer_ddr")));
static uint8_t Udma_Task4CqRingMem[UDMA_CACHELINE_ALIGNMENT]
    __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT), section(".udma_buffer_ddr")));

/* Task Stacks */
static uint8_t Udma_Task1Stack[UDMA_TEST_TASK_STACK_SIZE]
    __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT)));
static uint8_t Udma_Task2Stack[UDMA_TEST_TASK_STACK_SIZE]
    __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT)));
static uint8_t Udma_Task3Stack[UDMA_TEST_TASK_STACK_SIZE]
    __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT)));
static uint8_t Udma_Task4Stack[UDMA_TEST_TASK_STACK_SIZE]
    __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT)));

/* Task Objects */
static TaskP_Object Udma_Task1Obj __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT)));
static TaskP_Object Udma_Task2Obj __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT)));
static TaskP_Object Udma_Task3Obj __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT)));
static TaskP_Object Udma_Task4Obj __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT)));

/* Parameters for test tasks */
static Udma_TaskParams Udma_Task1Params __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT)));
static Udma_TaskParams Udma_Task2Params __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT)));
static Udma_TaskParams Udma_Task3Params __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT)));
static Udma_TaskParams Udma_Task4Params __attribute__((aligned(UDMA_CACHELINE_ALIGNMENT)));

/* ========================================================================== */
/*                     Internal Function Declarations                         */
/* ========================================================================== */
static void Udma_initBuffer(uint8_t *srcBuf, uint8_t *destBuf, uint32_t length, uint8_t seed);
static int32_t Udma_compareBuffer(const uint8_t *srcBuf, const uint8_t *destBuf, uint32_t length);
static void Udma_trpdInit(Udma_ChHandle chHandle,
                          uint8_t *trpdMem,
                          const void *destBuf,
                          const void *srcBuf,
                          uint32_t length);
static void Udma_concurrentChannelsTask(void *args);
void udma_concurrent_smp_main(void *args);

/* ========================================================================== */
/*                      Internal Function Definitions                         */
/* ========================================================================== */

/**
 * \brief Initialize source and destination buffers.
 *        Src is filled with pattern derived from seed; Dst is poisoned with 0xA5.
 */
static void Udma_initBuffer(uint8_t *srcBuf, uint8_t *destBuf, uint32_t length, uint8_t seed)
{
    uint32_t i;

    for (i = 0U; i < length; i++)
    {
        srcBuf[i] = (uint8_t)(seed + (uint8_t)i);
        destBuf[i] = 0xA5U;
    }

    CacheP_wb(srcBuf, length, CacheP_TYPE_ALLD);
    CacheP_wb(destBuf, length, CacheP_TYPE_ALLD);
}

/**
 * \brief Invalidate destination buffer and verify against source buffer.
 *
 * \return UDMA_SOK on match, UDMA_EFAIL on mismatch, UDMA_EBADARGS on invalid argument
 */
static int32_t Udma_compareBuffer(const uint8_t *srcBuf, const uint8_t *destBuf, uint32_t length)
{
    int32_t status = UDMA_SOK;
    uint32_t i;

    if ((srcBuf == NULL) || (destBuf == NULL))
    {
        status = UDMA_EBADARGS;
    }
    else
    {
        CacheP_inv((void *)destBuf, length, CacheP_TYPE_ALLD);

        for (i = 0U; i < length; i++)
        {
            if (srcBuf[i] != destBuf[i])
            {
                DebugP_logError("[UDMA SMP] Data mismatch at index %u: expected 0x%02X, got 0x%02X\r\n",
                                i, srcBuf[i], destBuf[i]);
                status = UDMA_EFAIL;
                break;
            }
        }
    }

    return status;
}

/**
 * \brief Build a TR15 TRPD for block-copy on the given channel and write back cache.
 */
static void Udma_trpdInit(Udma_ChHandle chHandle,
                          uint8_t *trpdMem,
                          const void *destBuf,
                          const void *srcBuf,
                          uint32_t length)
{
    CSL_UdmapTR15 *pTr;
    uint32_t cqRingNum = Udma_chGetCqRingNum(chHandle);

    /* Build TRPD with TR15 type */
    UdmaUtils_makeTrpdTr15(trpdMem, 1U, cqRingNum);

    pTr = UdmaUtils_getTrpdTr15Pointer(trpdMem, 0U);
    pTr->flags    = CSL_FMK(UDMAP_TR_FLAGS_TYPE, CSL_UDMAP_TR_FLAGS_TYPE_4D_BLOCK_MOVE_REPACKING_INDIRECTION);
    pTr->flags   |= CSL_FMK(UDMAP_TR_FLAGS_STATIC, 0U);
    pTr->flags   |= CSL_FMK(UDMAP_TR_FLAGS_EOL, CSL_UDMAP_TR_FLAGS_EOL_MATCH_SOL_EOL);
    pTr->flags   |= CSL_FMK(UDMAP_TR_FLAGS_EVENT_SIZE, CSL_UDMAP_TR_FLAGS_EVENT_SIZE_COMPLETION);
    pTr->flags   |= CSL_FMK(UDMAP_TR_FLAGS_TRIGGER0, CSL_UDMAP_TR_FLAGS_TRIGGER_NONE);
    pTr->flags   |= CSL_FMK(UDMAP_TR_FLAGS_TRIGGER0_TYPE, CSL_UDMAP_TR_FLAGS_TRIGGER_TYPE_ALL);
    pTr->flags   |= CSL_FMK(UDMAP_TR_FLAGS_TRIGGER1, CSL_UDMAP_TR_FLAGS_TRIGGER_NONE);
    pTr->flags   |= CSL_FMK(UDMAP_TR_FLAGS_TRIGGER1_TYPE, CSL_UDMAP_TR_FLAGS_TRIGGER_TYPE_ALL);
    pTr->flags   |= CSL_FMK(UDMAP_TR_FLAGS_CMD_ID, 0x25U);
    pTr->flags   |= CSL_FMK(UDMAP_TR_FLAGS_SA_INDIRECT, 0U);
    pTr->flags   |= CSL_FMK(UDMAP_TR_FLAGS_DA_INDIRECT, 0U);
    pTr->flags   |= CSL_FMK(UDMAP_TR_FLAGS_EOP, 1U);
    pTr->icnt0    = length;
    pTr->icnt1    = 1U;
    pTr->icnt2    = 1U;
    pTr->icnt3    = 1U;
    pTr->dim1     = pTr->icnt0;
    pTr->dim2     = (pTr->icnt0 * pTr->icnt1);
    pTr->dim3     = (pTr->icnt0 * pTr->icnt1 * pTr->icnt2);
    pTr->addr     = (uint64_t)Udma_defaultVirtToPhyFxn(srcBuf, 0U, NULL);
    pTr->fmtflags = 0x00000000U;
    pTr->dicnt0   = length;
    pTr->dicnt1   = 1U;
    pTr->dicnt2   = 1U;
    pTr->dicnt3   = 1U;
    pTr->ddim1    = pTr->dicnt0;
    pTr->ddim2    = (pTr->dicnt0 * pTr->dicnt1);
    pTr->ddim3    = (pTr->dicnt0 * pTr->dicnt1 * pTr->dicnt2);
    pTr->daddr    = (uint64_t)Udma_defaultVirtToPhyFxn(destBuf, 0U, NULL);

    /* Writeback cache for TRPD */
    CacheP_wb(trpdMem, UDMA_TEST_TRPD_SIZE, CacheP_TYPE_ALLD);
}

/**
 * \brief Worker task for concurrent channel execution:
 *        Opens and configures its channel on the SAME UDMA driver instance,
 *        protected by a mutex for thread-safe channel management.
 *        Executes block copy DMA transfer, checks completion, verifies data.
 */
static void Udma_concurrentChannelsTask(void *args)
{
    Udma_TaskParams *p = (Udma_TaskParams *)args;
    Udma_ChObject chObj;
    Udma_ChHandle chHandle = &chObj;
    Udma_ChPrms chPrms;
    Udma_ChTxPrms txPrms;
    Udma_ChRxPrms rxPrms;
    uint64_t trpdMemPhy;
    uint64_t pDesc;
    uint32_t trRespStatus;
    uint32_t timeoutUs;
    int32_t deqRet;
    int32_t retVal = UDMA_SOK;
    int32_t status = UDMA_SOK;

    if (p == NULL)
    {
        DebugP_logError("[UDMA SMP] Task arguments pointer is NULL\r\n");
        while (1)
        {
            ClockP_usleep(100000U);
        }
    }

    DebugP_log("[UDMA SMP] Task %u starting on Core %u using shared UDMA instance\r\n",
               p->taskId, (uint32_t)Armv8_getCoreId());

    /* Initialize channel parameters */
    UdmaChPrms_init(&chPrms, UDMA_CH_TYPE_TR_BLK_COPY);
    chPrms.fqRingPrms.ringMem     = p->fqRingMem;
    chPrms.fqRingPrms.ringMemSize = UDMA_CACHELINE_ALIGNMENT;
    chPrms.fqRingPrms.elemCnt     = 1U;
    chPrms.cqRingPrms.ringMem     = p->cqRingMem;
    chPrms.cqRingPrms.ringMemSize = UDMA_CACHELINE_ALIGNMENT;
    chPrms.cqRingPrms.elemCnt     = 1U;

    /* Safe Channel Open on the SAME UDMA instance protected by mutex */
    SemaphoreP_pend(&Udma_InstanceMutex, SystemP_WAIT_FOREVER);
    retVal = Udma_chOpen(p->drvHandle, chHandle, UDMA_CH_TYPE_TR_BLK_COPY, &chPrms);
    SemaphoreP_post(&Udma_InstanceMutex);

    if (retVal != UDMA_SOK)
    {
        DebugP_logError("[UDMA SMP] Task %u: Udma_chOpen failed with %d\r\n", p->taskId, retVal);
        p->result = retVal;
        SemaphoreP_post(&Udma_DoneSem);
        while (1)
        {
            ClockP_usleep(100000U);
        }
    }

    /* Configure TX and RX for Block Copy */
    UdmaChTxPrms_init(&txPrms, UDMA_CH_TYPE_TR_BLK_COPY);
    UdmaChRxPrms_init(&rxPrms, UDMA_CH_TYPE_TR_BLK_COPY);
    retVal = Udma_chConfigTx(chHandle, &txPrms);
    if (retVal == UDMA_SOK)
    {
        retVal = Udma_chConfigRx(chHandle, &rxPrms);
    }

    if (retVal != UDMA_SOK)
    {
        DebugP_logError("[UDMA SMP] Task %u: Udma_chConfig failed with %d\r\n", p->taskId, retVal);
        SemaphoreP_pend(&Udma_InstanceMutex, SystemP_WAIT_FOREVER);
        status = Udma_chClose(chHandle);
        SemaphoreP_post(&Udma_InstanceMutex);
        if (status != UDMA_SOK)
        {
            DebugP_logError("[UDMA SMP] Task %u: Udma_chClose failed with %d\r\n", p->taskId, status);
        }
        p->result = retVal;
        SemaphoreP_post(&Udma_DoneSem);
        while (1)
        {
            ClockP_usleep(100000U);
        }
    }

    /* Enable channel */
    retVal = Udma_chEnable(chHandle);
    if (retVal != UDMA_SOK)
    {
        DebugP_logError("[UDMA SMP] Task %u: Udma_chEnable failed with %d\r\n", p->taskId, retVal);
    }
    else
    {
        /* Initialize buffers */
        Udma_initBuffer(p->src, p->dst, UDMA_TEST_NUM_BYTES, p->patternSeed);

        /* Initialize TRPD */
        Udma_trpdInit(chHandle, p->trpd, p->dst, p->src, UDMA_TEST_NUM_BYTES);
        trpdMemPhy = (uint64_t)Udma_defaultVirtToPhyFxn(p->trpd, 0U, NULL);

        /* Submit TRPD to FQ ring */
        retVal = Udma_ringQueueRaw(Udma_chGetFqRingHandle(chHandle), trpdMemPhy);
        if (retVal != UDMA_SOK)
        {
            DebugP_logError("[UDMA SMP] Task %u: Udma_ringQueueRaw failed with %d\r\n", p->taskId, retVal);
        }
        else
        {
            /* Poll CQ for completion */
            timeoutUs = UDMA_TEST_TRANSFER_TIMEOUT_US;
            while (timeoutUs > 0U)
            {
                deqRet = Udma_ringDequeueRaw(Udma_chGetCqRingHandle(chHandle), &pDesc);
                if (deqRet == UDMA_SOK)
                {
                    CacheP_inv(p->trpd, UDMA_TEST_TRPD_SIZE, CacheP_TYPE_ALLD);
                    trRespStatus = UdmaUtils_getTrpdTr15Response(p->trpd, 1U, 0U);
                    if (trRespStatus != CSL_UDMAP_TR_RESPONSE_STATUS_COMPLETE)
                    {
                        DebugP_logError("[UDMA SMP] Task %u: TR response status error: 0x%x\r\n",
                                        p->taskId, trRespStatus);
                        retVal = UDMA_EFAIL;
                    }
                    break;
                }
                ClockP_usleep(10);
                timeoutUs -= 10U;
            }

            if (timeoutUs == 0U)
            {
                DebugP_logError("[UDMA SMP] Task %u: Completion timeout\r\n", p->taskId);
                retVal = UDMA_EFAIL;
            }
            else if (retVal == UDMA_SOK)
            {
                /* Verify transferred data */
                retVal = Udma_compareBuffer(p->src, p->dst, UDMA_TEST_NUM_BYTES);
                if (retVal == UDMA_SOK)
                {
                    DebugP_log("[UDMA SMP] Task %u: Data transfer verified successfully\r\n", p->taskId);
                }
                else
                {
                    DebugP_logError("[UDMA SMP] Task %u: Data verification failed with %d\r\n", p->taskId, retVal);
                }
            }
            else
            {
                /* Do nothing */
            }
        }
    }

    /* Disable and close channel safely under mutex */
    SemaphoreP_pend(&Udma_InstanceMutex, SystemP_WAIT_FOREVER);
    status = Udma_chDisable(chHandle, UDMA_DEFAULT_CH_DISABLE_TIMEOUT);
    if (status != UDMA_SOK)
    {
        DebugP_logError("[UDMA SMP] Task %u: Udma_chDisable failed with %d\r\n", p->taskId, status);
        if (retVal == UDMA_SOK)
        {
            retVal = status;
        }
    }

    status = Udma_chClose(chHandle);
    SemaphoreP_post(&Udma_InstanceMutex);
    if (status != UDMA_SOK)
    {
        DebugP_logError("[UDMA SMP] Task %u: Udma_chClose failed with %d\r\n", p->taskId, status);
        if (retVal == UDMA_SOK)
        {
            retVal = status;
        }
    }

    p->result = retVal;
    SemaphoreP_post(&Udma_DoneSem);
    /* Remain dormant until parent task deletes this task via TaskP_destruct() */
    while (1)
    {
        ClockP_usleep(100000U);
    }
}

/* ========================================================================== */
/*                            Main Entry Point                                */
/* ========================================================================== */

/**
 * \brief Main entry point: Concurrent block-copy channels configured and run by
 *        4 SMP tasks on the SAME UDMA driver instance.
 *        Mutex is used to serialize channel open/close operations.
 *        Join semaphore synchronizes task completion.
 */
void udma_concurrent_smp_main(void *args)
{
    int32_t status;
    Udma_DrvHandle drvHandle;
    TaskP_Params taskParams1, taskParams2, taskParams3, taskParams4;
    uint32_t i;

    DebugP_log("\r\n[UDMA SMP] Starting Example: Concurrent Channels on Same UDMA Instance\r\n");

    /* Obtain the shared UDMA driver instance initialized by Drivers_open() */
    drvHandle = &gUdmaDrvObj[CONFIG_UDMA0];
    DebugP_assert(drvHandle != NULL);

    /* Clean ring memories before channel allocation */
    memset(Udma_Task1FqRingMem, 0, sizeof(Udma_Task1FqRingMem));
    memset(Udma_Task1CqRingMem, 0, sizeof(Udma_Task1CqRingMem));
    memset(Udma_Task2FqRingMem, 0, sizeof(Udma_Task2FqRingMem));
    memset(Udma_Task2CqRingMem, 0, sizeof(Udma_Task2CqRingMem));
    memset(Udma_Task3FqRingMem, 0, sizeof(Udma_Task3FqRingMem));
    memset(Udma_Task3CqRingMem, 0, sizeof(Udma_Task3CqRingMem));
    memset(Udma_Task4FqRingMem, 0, sizeof(Udma_Task4FqRingMem));
    memset(Udma_Task4CqRingMem, 0, sizeof(Udma_Task4CqRingMem));
    CacheP_wb(Udma_Task1FqRingMem, sizeof(Udma_Task1FqRingMem), CacheP_TYPE_ALLD);
    CacheP_wb(Udma_Task1CqRingMem, sizeof(Udma_Task1CqRingMem), CacheP_TYPE_ALLD);
    CacheP_wb(Udma_Task2FqRingMem, sizeof(Udma_Task2FqRingMem), CacheP_TYPE_ALLD);
    CacheP_wb(Udma_Task2CqRingMem, sizeof(Udma_Task2CqRingMem), CacheP_TYPE_ALLD);
    CacheP_wb(Udma_Task3FqRingMem, sizeof(Udma_Task3FqRingMem), CacheP_TYPE_ALLD);
    CacheP_wb(Udma_Task3CqRingMem, sizeof(Udma_Task3CqRingMem), CacheP_TYPE_ALLD);
    CacheP_wb(Udma_Task4FqRingMem, sizeof(Udma_Task4FqRingMem), CacheP_TYPE_ALLD);
    CacheP_wb(Udma_Task4CqRingMem, sizeof(Udma_Task4CqRingMem), CacheP_TYPE_ALLD);

    /* Construct mutex for instance safety and counting semaphore for task join */
    status = SemaphoreP_constructMutex(&Udma_InstanceMutex);
    DebugP_assert(SystemP_SUCCESS == status);

    status = SemaphoreP_constructCounting(&Udma_DoneSem, 0U, UDMA_TEST_NUM_TASKS);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Setup Task 1 parameters */
    Udma_Task1Params.drvHandle   = drvHandle; /* Same UDMA instance */
    Udma_Task1Params.taskId      = 1U;
    Udma_Task1Params.patternSeed = 0x10U;
    Udma_Task1Params.src         = Udma_Task1Src;
    Udma_Task1Params.dst         = Udma_Task1Dst;
    Udma_Task1Params.trpd        = Udma_Task1Trpd;
    Udma_Task1Params.fqRingMem   = Udma_Task1FqRingMem;
    Udma_Task1Params.cqRingMem   = Udma_Task1CqRingMem;
    Udma_Task1Params.result      = -1;

    /* Setup Task 2 parameters */
    Udma_Task2Params.drvHandle   = drvHandle; /* Same UDMA instance */
    Udma_Task2Params.taskId      = 2U;
    Udma_Task2Params.patternSeed = 0x50U;
    Udma_Task2Params.src         = Udma_Task2Src;
    Udma_Task2Params.dst         = Udma_Task2Dst;
    Udma_Task2Params.trpd        = Udma_Task2Trpd;
    Udma_Task2Params.fqRingMem   = Udma_Task2FqRingMem;
    Udma_Task2Params.cqRingMem   = Udma_Task2CqRingMem;
    Udma_Task2Params.result      = -1;

    /* Setup Task 3 parameters */
    Udma_Task3Params.drvHandle   = drvHandle; /* Same UDMA instance */
    Udma_Task3Params.taskId      = 3U;
    Udma_Task3Params.patternSeed = 0x30U;
    Udma_Task3Params.src         = Udma_Task3Src;
    Udma_Task3Params.dst         = Udma_Task3Dst;
    Udma_Task3Params.trpd        = Udma_Task3Trpd;
    Udma_Task3Params.fqRingMem   = Udma_Task3FqRingMem;
    Udma_Task3Params.cqRingMem   = Udma_Task3CqRingMem;
    Udma_Task3Params.result      = -1;

    /* Setup Task 4 parameters */
    Udma_Task4Params.drvHandle   = drvHandle; /* Same UDMA instance */
    Udma_Task4Params.taskId      = 4U;
    Udma_Task4Params.patternSeed = 0x70U;
    Udma_Task4Params.src         = Udma_Task4Src;
    Udma_Task4Params.dst         = Udma_Task4Dst;
    Udma_Task4Params.trpd        = Udma_Task4Trpd;
    Udma_Task4Params.fqRingMem   = Udma_Task4FqRingMem;
    Udma_Task4Params.cqRingMem   = Udma_Task4CqRingMem;
    Udma_Task4Params.result      = -1;

    CacheP_wb(&Udma_Task1Params, sizeof(Udma_Task1Params), CacheP_TYPE_ALLD);
    CacheP_wb(&Udma_Task2Params, sizeof(Udma_Task2Params), CacheP_TYPE_ALLD);
    CacheP_wb(&Udma_Task3Params, sizeof(Udma_Task3Params), CacheP_TYPE_ALLD);
    CacheP_wb(&Udma_Task4Params, sizeof(Udma_Task4Params), CacheP_TYPE_ALLD);

    /* Create Task 1 pinned to Core 0 */
    TaskP_Params_init(&taskParams1);
    taskParams1.name         = "UDMA_SMP_T1";
    taskParams1.priority     = 3U;
    taskParams1.stack        = Udma_Task1Stack;
    taskParams1.stackSize    = sizeof(Udma_Task1Stack);
    taskParams1.taskMain     = Udma_concurrentChannelsTask;
    taskParams1.args         = &Udma_Task1Params;
    taskParams1.coreAffinity = UDMA_TEST_CORE0_MASK;
    status = TaskP_construct(&Udma_Task1Obj, &taskParams1);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 2 pinned to Core 1 */
    TaskP_Params_init(&taskParams2);
    taskParams2.name         = "UDMA_SMP_T2";
    taskParams2.priority     = 3U;
    taskParams2.stack        = Udma_Task2Stack;
    taskParams2.stackSize    = sizeof(Udma_Task2Stack);
    taskParams2.taskMain     = Udma_concurrentChannelsTask;
    taskParams2.args         = &Udma_Task2Params;
    taskParams2.coreAffinity = UDMA_TEST_CORE1_MASK;
    status = TaskP_construct(&Udma_Task2Obj, &taskParams2);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 3 pinned to Core 2 */
    TaskP_Params_init(&taskParams3);
    taskParams3.name         = "UDMA_SMP_T3";
    taskParams3.priority     = 3U;
    taskParams3.stack        = Udma_Task3Stack;
    taskParams3.stackSize    = sizeof(Udma_Task3Stack);
    taskParams3.taskMain     = Udma_concurrentChannelsTask;
    taskParams3.args         = &Udma_Task3Params;
    taskParams3.coreAffinity = UDMA_TEST_CORE2_MASK;
    status = TaskP_construct(&Udma_Task3Obj, &taskParams3);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Create Task 4 pinned to Core 3 */
    TaskP_Params_init(&taskParams4);
    taskParams4.name         = "UDMA_SMP_T4";
    taskParams4.priority     = 3U;
    taskParams4.stack        = Udma_Task4Stack;
    taskParams4.stackSize    = sizeof(Udma_Task4Stack);
    taskParams4.taskMain     = Udma_concurrentChannelsTask;
    taskParams4.args         = &Udma_Task4Params;
    taskParams4.coreAffinity = UDMA_TEST_CORE3_MASK;
    status = TaskP_construct(&Udma_Task4Obj, &taskParams4);
    DebugP_assert(SystemP_SUCCESS == status);

    /* Wait for all 4 tasks to complete using join semaphore */
    for (i = 0U; i < UDMA_TEST_NUM_TASKS; i++)
    {
        status = SemaphoreP_pend(&Udma_DoneSem, UDMA_TEST_JOIN_TIMEOUT_MS);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    /* Allow worker tasks to complete context switch and settle */
    ClockP_usleep(2000U);

    /* Assert all tasks succeeded */
    DebugP_assert(UDMA_SOK == Udma_Task1Params.result);
    DebugP_assert(UDMA_SOK == Udma_Task2Params.result);
    DebugP_assert(UDMA_SOK == Udma_Task3Params.result);
    DebugP_assert(UDMA_SOK == Udma_Task4Params.result);

    /* Cleanup */
    TaskP_destruct(&Udma_Task1Obj);
    TaskP_destruct(&Udma_Task2Obj);
    TaskP_destruct(&Udma_Task3Obj);
    TaskP_destruct(&Udma_Task4Obj);
    SemaphoreP_destruct(&Udma_InstanceMutex);
    SemaphoreP_destruct(&Udma_DoneSem);

    DebugP_log("All tests have passed!!\r\n");
}

