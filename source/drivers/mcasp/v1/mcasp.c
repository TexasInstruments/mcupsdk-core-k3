/*
 *  Copyright (C) 2023-2026 Texas Instruments Incorporated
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
 *  \file mcasp.c
 *
 *  \brief File containing MCASP Driver APIs implementation.
 *
 */

/* ========================================================================== */
/*                             Include Files                                  */
/* ========================================================================== */

/* This is needed for memset/memcpy */
#include <string.h>
#include <drivers/mcasp.h>
#include <drivers/mcasp/v1/mcasp_priv.h>
#include <drivers/mcasp/v1/mcasp_drv_configs/mcasp_drv_config.h>
#include <kernel/dpl/SemaphoreP.h>
#include <kernel/dpl/HwiP.h>
#include <kernel/dpl/CacheP.h>
#include <kernel/dpl/QueueP.h>
#include <kernel/dpl/CycleCounterP.h>
#include <drivers/hw_include/cslr.h>
#include <drivers/hw_include/hw_types.h>
#include <drivers/udma.h>
#ifdef BUILD_C7X
#include <drivers/soc.h>
#endif

/* SOC specific headers */
#if defined (SOC_AM62AX)
#include <drivers/mcasp/v1/soc/am62ax/mcasp_soc.h>
#endif
#if defined (SOC_AM62X)
#include <drivers/mcasp/v1/soc/am62x/mcasp_soc.h>
#endif

/* ========================================================================== */
/*                             Macro Definitions                              */
/* ========================================================================== */

#define UDMA_DMA_MAX_L0_XFER_SIZE           (65536U)
#define UDMA_DMA_XFER_SIZE                  (64512U)

#define WORD_BYTE_COUNT                     (4U)
#define USEC_PER_SEC                        (1000000ULL)

/* ========================================================================== */
/*                         Structure Declarations                             */
/* ========================================================================== */

typedef struct
{
    void *openLock;
    /**<  Lock to protect MCASP open*/
    SemaphoreP_Object openLockObj;
    /**< Lock object */
} MCASP_DrvObj;

/* ========================================================================== */
/*                          Function Declarations                             */
/* ========================================================================== */

/* Internal functions */
static void MCASP_tx_isr(void *args);
static void MCASP_rx_isr(void *args);
static int32_t MCASP_programInstance(MCASP_Config *config, uint32_t transferMode);
static int32_t MCASP_bitClearGblCtl(const MCASP_Handle handle, uint32_t bitMask);
static int32_t MCASP_bitSetGblCtl(const MCASP_Handle handle, uint32_t bitMask);
static void MCASP_syncStartRollback(const MCASP_SyncStartEntry_t *entry);
static int32_t MCASP_bitSetGblCtlMulti(MCASP_Handle *handles,
                                        const uint32_t *bitMasks,
                                        uint32_t count);
static int32_t MCASP_validateTransaction (MCASP_Handle handle, MCASP_Transaction *txn, uint8_t isTx);
static int32_t MCASP_getBufferOffset(MCASP_TransferObj *xfrObj, uint8_t serIdx, uint32_t* pOffset);
static uint32_t MCASP_getQueueBytes(QueueP_Handle queueHandle, uint32_t wordByteCount);

#ifdef ENABLE_MCASP_FAULT_INJECTION
void Test_Mcasp_FaultInjectStubHandler(uint32_t side, uint32_t *statusReg);
#endif


/* ========================================================================== */
/*                            Global Variables                                */
/* ========================================================================== */

/** \brief Driver object */
static MCASP_DrvObj gMcaspDrvObj =
{
    .openLock      = NULL,
};

/* ========================================================================== */
/*                          Function Definitions                              */
/* ========================================================================== */

void MCASP_init(void)
{
    int32_t status;
    uint32_t count;
    MCASP_Object *obj;

    /* Init each driver instance object */
    for(count = 0U; count < gMcaspConfigNum; count++)
    {
        /* Init object variables */
        obj = gMcaspConfig[count].object;
        DebugP_assert(NULL != obj);
        memset(obj, 0, sizeof(MCASP_Object));
    }

    /* Create the driver lock */
    status = SemaphoreP_constructMutex(&gMcaspDrvObj.openLockObj);
    if(SystemP_SUCCESS == status)
    {
        gMcaspDrvObj.openLock = &gMcaspDrvObj.openLockObj;
    }

    return;
}

void MCASP_deinit(void)
{
    /* Delete driver lock */
    if(NULL != gMcaspDrvObj.openLock)
    {
        SemaphoreP_destruct(&gMcaspDrvObj.openLockObj);
        gMcaspDrvObj.openLock = NULL;
    }

    return;
}

MCASP_Handle MCASP_open(uint32_t index, const MCASP_OpenParams *openParams)
{
    int32_t status = SystemP_SUCCESS;
    MCASP_Handle handle = NULL;
    MCASP_Config *config = NULL;
    MCASP_Object *obj = NULL;
    HwiP_Params hwiPrms;
    const MCASP_Attrs *attrs;

    /* Check for valid index */
    if(index >= gMcaspConfigNum)
    {
        status = SystemP_FAILURE;
    }
    else
    {
        config = &gMcaspConfig[index];
    }

    /* Validate input param */
    if (NULL == openParams)
    {
        status = SystemP_FAILURE;
    }

    /* Protect this region from a concurrent MCASP_open */
    DebugP_assert(NULL != gMcaspDrvObj.openLock);
    SemaphoreP_pend(&gMcaspDrvObj.openLockObj, SystemP_WAIT_FOREVER);

    if(SystemP_SUCCESS == status)
    {
        obj = config->object;
        DebugP_assert(NULL != obj);
        DebugP_assert(NULL != config->attrs);
        attrs = config->attrs;
        if(TRUE == obj->isOpen)
        {
            /* Handle already opened */
            status = SystemP_FAILURE;
        }
        else if(((0U != openParams->txSerUsedCount) && (0U == MCASP_getTxWordByteCount(attrs))) ||
                ((0U != openParams->rxSerUsedCount) && (0U == MCASP_getRxWordByteCount(attrs))))
        {
            /* Packed data needs a non-zero data mask for each direction in use */
            status = SystemP_FAILURE;
        }
    }

    if(SystemP_SUCCESS == status)
    {
        obj->handle = (MCASP_Handle)config;

        /* Create Queues to hold the application buffers. */
        obj->reqQueueHandleTx = QueueP_create(&obj->reqQueueObjTx);
        obj->curentQueueHandleTx = QueueP_create(&obj->curentQueueObjTx);
        obj->reqQueueHandleRx = QueueP_create(&obj->reqQueueObjRx);
        obj->curentQueueHandleRx = QueueP_create(&obj->curentQueueObjRx);

        /* Queue to hold completed transactions */
        obj->completedQueueHandleRx = QueueP_create(&obj->completedQueueObjRx);

        /* Program MCASP instance according the user config */
        status += MCASP_programInstance(config, openParams->transferMode);

        /* Create instance lock */
        status += SemaphoreP_constructMutex(&obj->lockObj);

        /* Create transfer sync semaphore */
        status += SemaphoreP_constructBinary(&obj->transferSemObj, 0U);

        /* Load driver transfer mode */
        obj->transferMode = openParams->transferMode;

        /* Load transfer configurations */
        obj->XmtObj.serCount = openParams->txSerUsedCount;
        obj->RcvObj.serCount = openParams->rxSerUsedCount;
        obj->XmtObj.serArray = openParams->txSerUsedArray;
        obj->RcvObj.serArray = openParams->rxSerUsedArray;
        obj->XmtObj.slotCount = openParams->txSlotCount;
        obj->RcvObj.slotCount = openParams->rxSlotCount;
        obj->XmtObj.bufferFormat = openParams->txBufferFormat;
        obj->RcvObj.bufferFormat = openParams->rxBufferFormat;
        obj->XmtObj.cbFxn = openParams->txCallbackFxn;
        obj->RcvObj.cbFxn = openParams->rxCallbackFxn;
        obj->XmtObj.loopjobEnable = openParams->txLoopjobEnable;
        obj->XmtObj.txnLoopjob.buf = openParams->txLoopjobBuf;
        obj->XmtObj.txnLoopjob.count = openParams->txLoopjobBufLength;
        obj->RcvObj.loopjobEnable = openParams->rxLoopjobEnable;
        obj->RcvObj.txnLoopjob.buf = openParams->rxLoopjobBuf;
        obj->RcvObj.txnLoopjob.count = openParams->rxLoopjobBufLength;

        obj->dmaChCfg = openParams->dmaChCfg;

        if(attrs->hwCfg.tx.fifoCfg.fifoCtl & 0x10000)
        {
            obj->txFifoEnable = 1;
        }
        else
        {
            obj->txFifoEnable = 0;
        }

        if(attrs->hwCfg.rx.fifoCfg.fifoCtl & 0x10000)
        {
            obj->rxFifoEnable = 1;
        }
        else
        {
            obj->rxFifoEnable = 0;
        }

        /* Register interrupt */
        if(obj->transferMode != MCASP_TRANSFER_MODE_POLLING)
        {
            if(attrs->intCfgTx.intrNum != UINT32_MAX)
            {
                /* Transmit section */
                HwiP_Params_init(&hwiPrms);
                hwiPrms.intNum      = attrs->intCfgTx.intrNum;
                hwiPrms.callback    = &MCASP_tx_isr;
                hwiPrms.priority    = attrs->intCfgTx.intrPriority;
                hwiPrms.args        = (void *) config;
#ifdef BUILD_C7X
                hwiPrms.eventId = attrs->intCfgTx.evntNum + MCASP_IRQ_CLEC_OFFSET;
#endif

                status += HwiP_construct(&obj->hwiObjTx, &hwiPrms);
            }

            if(attrs->intCfgRx.intrNum != UINT32_MAX)
            {
                /* Receive section */
                HwiP_Params_init(&hwiPrms);
                hwiPrms.intNum      = attrs->intCfgRx.intrNum;
                hwiPrms.callback    = &MCASP_rx_isr;
                hwiPrms.priority    = attrs->intCfgRx.intrPriority;
                hwiPrms.args        = (void *) config;
#ifdef BUILD_C7X
                hwiPrms.eventId = attrs->intCfgRx.evntNum + MCASP_IRQ_CLEC_OFFSET;
#endif
                status += HwiP_construct(&obj->hwiObjRx, &hwiPrms);
            }
        }

        if(obj->transferMode == MCASP_TRANSFER_MODE_DMA)
        {
            obj->mcaspDmaHandle = openParams->mcaspDmaDrvObj;
            MCASP_openDma(config, obj->dmaChCfg);
        }

        /* Sample rates from SysConfig-calculated FSX frequency */
        obj->txSampleRate = attrs->txFsRate;
        obj->rxSampleRate = attrs->rxFsRate;
    }

    if(SystemP_SUCCESS == status)
    {
        obj->isOpen = 1;
        handle = (MCASP_Handle) config;
    }

    SemaphoreP_post(&gMcaspDrvObj.openLockObj);

    /* Free up resources in case of error */
    if(SystemP_SUCCESS != status)
    {
        if(NULL != config)
        {
            MCASP_close((MCASP_Handle) config);
        }
    }
    return handle;
}

void MCASP_close(MCASP_Handle handle)
{
    if(handle != NULL)
    {
        MCASP_Object *obj = ((MCASP_Config *)handle)->object;

        /* Protect this region from a concurrent MCASP_close */
        DebugP_assert(NULL != gMcaspDrvObj.openLock);
        SemaphoreP_pend(&gMcaspDrvObj.openLockObj, SystemP_WAIT_FOREVER);

        /* Destruct all locks and Hwi objects */
        SemaphoreP_destruct(&obj->lockObj);
        SemaphoreP_destruct(&obj->transferSemObj);
        if(MCASP_TRANSFER_MODE_POLLING != obj->transferMode)
        {
            HwiP_destruct(&obj->hwiObjTx);
            HwiP_destruct(&obj->hwiObjRx);
        }

        if(obj->transferMode == MCASP_TRANSFER_MODE_DMA)
        {
            MCASP_closeDma((MCASP_Config *)handle, obj->dmaChCfg);
        }

        obj->isOpen = 0;
        SemaphoreP_post(&gMcaspDrvObj.openLockObj);
    }

    return;
}

MCASP_Handle MCASP_getHandle(uint32_t index)
{
    MCASP_Handle handle = NULL;
    /* Check index */
    if(index < gMcaspConfigNum)
    {
        MCASP_Object *obj;
        obj = gMcaspConfig[index].object;

        if(obj && (TRUE == obj->isOpen))
        {
            /* valid handle */
            handle = obj->handle;
        }
    }
    return handle;
}

static int32_t MCASP_programInstance(MCASP_Config *config, uint32_t transferMode)
{
    int32_t status = SystemP_SUCCESS;
    const MCASP_Attrs *attrs = config->attrs;
    MCASP_Handle handle = (MCASP_Handle) config;
    int16_t serNum = 0;

    const CSL_McaspRegs *pReg = (const CSL_McaspRegs *)attrs->baseAddr;

    /* Reset McASP to default values by setting GBLCTL = 0 */
    status += MCASP_bitClearGblCtl(handle, (uint32_t) 0xFFFFU);

    /* Set the idle mode value */
    CSL_REG32_FINS(&pReg->PWRIDLESYSCONFIG, MCASP_PWRIDLESYSCONFIG_IDLEMODE,
                   CSL_MCASP_PWRIDLESYSCONFIG_IDLEMODE_NOIDLE);

    /* FIFO settings */
    CSL_REG32_WR(&pReg->WFIFOCTL, (attrs->hwCfg.tx.fifoCfg.fifoCtl & 0xFFFF));
    CSL_REG32_WR(&pReg->RFIFOCTL, (attrs->hwCfg.rx.fifoCfg.fifoCtl & 0xFFFF));

    if(MCASP_TRANSFER_MODE_DMA != transferMode)
    {
        /* FIFO enable */
        CSL_REG32_FINS(&pReg->WFIFOCTL, MCASP_WFIFOCTL_WENA, 1);
        CSL_REG32_FINS(&pReg->RFIFOCTL, MCASP_RFIFOCTL_RENA, 1);
    }

    /* ----- Receive settings ----- */
    /* Configure the Receive format mask */
    CSL_REG32_WR(&pReg->RMASK, attrs->hwCfg.rx.mask);

    /* Configure Receive format */
    CSL_REG32_WR(&pReg->RFMT, attrs->hwCfg.rx.fmt);

    /* Configure frame sync */
    CSL_REG32_WR(&pReg->AFSRCTL, attrs->hwCfg.rx.frSyncCtl);

    /* Configure receive clock settings */
    CSL_REG32_WR(&pReg->AHCLKRCTL, attrs->hwCfg.rx.clk.hiClk);
    CSL_REG32_WR(&pReg->ACLKRCTL, attrs->hwCfg.rx.clk.aClk);

    /* Configure receive TDM time slot */
    CSL_REG32_WR(&pReg->RTDM, attrs->hwCfg.rx.tdm);

    /* Configure clock check */
    CSL_REG32_WR(&pReg->RCLKCHK, attrs->hwCfg.rx.clk.clkChk);

    /* ----- Transmit settings ----- */
    /* Configure the Transmit format mask */
    CSL_REG32_WR(&pReg->XMASK, attrs->hwCfg.tx.mask);

    /* Configure Transmit format */
    CSL_REG32_WR(&pReg->XFMT, attrs->hwCfg.tx.fmt);

    /* Configure frame sync */
    CSL_REG32_WR(&pReg->AFSXCTL, attrs->hwCfg.tx.frSyncCtl);

    /* Configure transmit clock settings */
    CSL_REG32_WR(&pReg->AHCLKXCTL, attrs->hwCfg.tx.clk.hiClk);
    CSL_REG32_WR(&pReg->ACLKXCTL, attrs->hwCfg.tx.clk.aClk);

    /* Configure Transmit TDM time slot */
    CSL_REG32_WR(&pReg->XTDM, attrs->hwCfg.tx.tdm);

    /* Configure clock check */
    CSL_REG32_WR(&pReg->XCLKCHK, attrs->hwCfg.tx.clk.clkChk);

    /* Configure serializers */
    while (serNum < attrs->numOfSerializers)
    {
        CSL_REG32_WR(&pReg->SRCTL0 + (serNum),
                     attrs->hwCfg.gbl.serSetup[serNum]);
        serNum++;
    }

    /* Configure pin function register */
    CSL_REG32_WR(&pReg->PFUNC, attrs->hwCfg.gbl.pfunc);

    /* Configure pin direction register */
    CSL_REG32_WR(&pReg->PDIR, attrs->hwCfg.gbl.pdir);

    /* Configure TDM mode (disable DIT) */
    CSL_REG32_WR(&pReg->DITCTL, attrs->hwCfg.gbl.ditCtl);

    /* Configure loopback */
    CSL_REG32_WR(&pReg->DLBCTL, attrs->hwCfg.gbl.dlbCtl);

    /* Configure amute */
    CSL_REG32_WR(&pReg->AMUTE, attrs->hwCfg.gbl.amute);

    /* Configure external hclk source for tx */
    if(attrs->hwCfg.tx.clk.isHClkExt)
    {
        status += MCASP_extHclkSrcConfig(attrs->instNum, attrs->hwCfg.tx.clk.hClkExt, MCASP_DIR_OUT);
    }

    /* Configure external hclk source for rx */
    if(attrs->hwCfg.rx.clk.isHClkExt)
    {
        status += MCASP_extHclkSrcConfig(attrs->instNum, attrs->hwCfg.rx.clk.hClkExt, MCASP_DIR_IN);
    }

    /* Initialize the global control register */
    /* start high speed clocks first */
    status += MCASP_bitSetGblCtl(handle, (uint32_t) 0x202U);
    /* start serial clocks next */
    status += MCASP_bitSetGblCtl(handle, (uint32_t) 0x101U);

    /* Configure trasnmit and receive status */
    CSL_REG32_WR(&pReg->RSTAT, attrs->hwCfg.rx.stat);
    CSL_REG32_WR(&pReg->XSTAT, attrs->hwCfg.tx.stat);

    /* Configure REVTCTL and XEVTCTL */
    CSL_REG32_WR(&pReg->REVTCTL, attrs->hwCfg.rx.evtCtl);
    CSL_REG32_WR(&pReg->XEVTCTL, attrs->hwCfg.tx.evtCtl);

    /* clear the clk fail bit in status reg*/
    CSL_REG32_FINS(&pReg->XSTAT, MCASP_XSTAT_XCKFAIL,
                            CSL_MCASP_XSTAT_XCKFAIL_YES);
    CSL_REG32_FINS(&pReg->RSTAT, MCASP_RSTAT_RCKFAIL,
                            CSL_MCASP_RSTAT_RCKFAIL_YES);

    return status;
}

static int32_t MCASP_validateTransaction (MCASP_Handle handle, MCASP_Transaction *txn, uint8_t isTx)
{
    int32_t status = SystemP_SUCCESS;

    if ((NULL == handle) || (txn->buf == NULL) || (txn->count == 0))
    {
        status = SystemP_FAILURE;
    }
    if(status  == SystemP_SUCCESS)
    {
        MCASP_Object *object = ((MCASP_Config *)handle)->object;

        if(object->transferMode == MCASP_TRANSFER_MODE_DMA)
        {
            const MCASP_Attrs *attrs = ((MCASP_Config *)handle)->attrs;
            uint32_t wbc = isTx ? MCASP_getTxWordByteCount(attrs)
                                : MCASP_getRxWordByteCount(attrs);
            status = MCASP_prepareDmaIcnts(handle, (uint64_t)(txn->count) * (uint64_t)wbc, isTx);
        }
    }
    return status;
}

int32_t MCASP_submitTx(MCASP_Handle handle, MCASP_Transaction *txn)
{
    int32_t status = SystemP_SUCCESS;
    if ((NULL == handle) || (NULL == txn))
    {
        status = SystemP_FAILURE;
    }
    if (SystemP_SUCCESS == status)
    {
        status = MCASP_validateTransaction(handle, txn, 1U);
    }
    if (SystemP_SUCCESS == status)
    {
        MCASP_Object *object = ((MCASP_Config *)handle)->object;
        QueueP_put(object->reqQueueHandleTx, txn);
    }
    return status;
}

int32_t MCASP_submitRx(MCASP_Handle handle, MCASP_Transaction *txn)
{
    int32_t status = SystemP_SUCCESS;
    if ((NULL == handle) || (NULL == txn))
    {
        status = SystemP_FAILURE;
    }
    if (SystemP_SUCCESS == status)
    {
        status = MCASP_validateTransaction(handle, txn, 0U);
    }
    if (SystemP_SUCCESS == status)
    {
        MCASP_Object *object = ((MCASP_Config *)handle)->object;
        QueueP_put(object->reqQueueHandleRx, txn);
    }
    return status;
}

MCASP_Transaction* MCASP_withdrawTx(MCASP_Handle handle)
{

    int32_t status = SystemP_SUCCESS;
    MCASP_Object *object;
    MCASP_Transaction *txn = NULL;
    if (NULL == handle)
    {
        status = SystemP_FAILURE;
    }
    if (SystemP_SUCCESS == status)
    {
        object = ((MCASP_Config *)handle)->object;
        if (NULL == object)
        {
            status = SystemP_FAILURE;
        }
    }
    if ((SystemP_SUCCESS == status) && (object->isTxStarted == 0))
    {
        if (QueueP_isEmpty(object->curentQueueHandleTx) == QueueP_NOTEMPTY)
        {
            txn = QueueP_get(object->curentQueueHandleTx);
        }
        else if (QueueP_isEmpty(object->reqQueueHandleTx) == QueueP_NOTEMPTY)
        {
            txn = QueueP_get(object->reqQueueHandleTx);
        }
        else
        {
            /* Both Queues are empty. return NULL. */
            txn = NULL;
        }
    }
    return txn;
}

MCASP_Transaction* MCASP_withdrawRx(MCASP_Handle handle)
{

    int32_t status = SystemP_SUCCESS;
    MCASP_Object *object;
    MCASP_Transaction *txn = NULL;
    if (NULL == handle)
    {
        status = SystemP_FAILURE;
    }
    if (SystemP_SUCCESS == status)
    {
        object = ((MCASP_Config *)handle)->object;
        if (NULL == object)
        {
            status = SystemP_FAILURE;
        }
    }
    if ((SystemP_SUCCESS == status) && (object->isRxStarted == 0))
    {
        if (QueueP_isEmpty(object->curentQueueHandleRx) == QueueP_NOTEMPTY)
        {
            txn = QueueP_get(object->curentQueueHandleRx);
        }
        else if (QueueP_isEmpty(object->reqQueueHandleRx) == QueueP_NOTEMPTY)
        {
            txn = QueueP_get(object->reqQueueHandleRx);
        }
        else
        {
            /* Both Queues are empty. return NULL. */
            txn = NULL;
        }
    }
    return txn;
}

int32_t MCASP_startTransferTx(MCASP_Handle handle)
{
    int32_t status = SystemP_SUCCESS;
    const MCASP_Attrs *attrs = NULL;
    const CSL_McaspRegs *pReg = NULL;
    MCASP_Object *object = NULL;
    uint32_t regVal;
    int32_t timeout = MCASP_DATA_TIMEOUT;

    if (NULL == handle)
    {
        status = SystemP_FAILURE;
    }
    if (SystemP_SUCCESS == status)
    {
        attrs = ((MCASP_Config *)handle)->attrs;
        if (NULL != attrs)
        {
            pReg = (const CSL_McaspRegs *)attrs->baseAddr;
            object = ((MCASP_Config *)handle)->object;
        }
        if ((NULL == pReg) || (NULL == object))
        {
            status = SystemP_FAILURE;
        }
    }
    if (SystemP_SUCCESS == status)
    {
        object->isTxStarted = 1;

        /* Initialize the global control register */
        /* Start high speed clocks Tx first */
        status += MCASP_bitSetGblCtl(handle, (uint32_t) 0x200U);
        /* Start serial Tx clocks next */
        status += MCASP_bitSetGblCtl(handle, (uint32_t) 0x100U);

        /* Configure pin direction register */
        if(attrs->hwCfg.gbl.pdir & 0xFFFF)
        {
            uint32_t regVal = CSL_REG32_RD(&pReg->PDIR);
            regVal = regVal | attrs->hwCfg.gbl.pdir;
            CSL_REG32_WR(&pReg->PDIR, regVal);
        }

        if(object->transferMode == MCASP_TRANSFER_MODE_DMA)
        {
            /* Disable DMA requests generation */
            CSL_REG32_FINS(&pReg->XEVTCTL, MCASP_XEVTCTL_XDATDMA,
                    CSL_MCASP_XEVTCTL_XDATDMA_RSV);
            status = MCASP_enableDmaTx((MCASP_Config *)handle);

            /* Disable the data ready event transmit interrupt */
            CSL_REG32_FINS(&pReg->XINTCTL, MCASP_XINTCTL_XDATA,
                CSL_MCASP_XINTCTL_XDATA_DISABLE);
        }
        else if(object->transferMode == MCASP_TRANSFER_MODE_INTERRUPT)
        {
            /* Get the first buffer queued and store in XmtObj to transfer from ISR. */
            MCASP_Transaction *txn = QueueP_get(object->reqQueueHandleTx);
            if (txn == object->reqQueueHandleTx)
            {
                /* No buffers are queued. */
                if (object->XmtObj.loopjobEnable == true)
                {
                    txn = &object->XmtObj.txnLoopjob;
                }
                else
                {
                    status = SystemP_FAILURE;
                }
            }
            if (SystemP_SUCCESS == status)
            {
                object->XmtObj.transaction = txn;
                object->XmtObj.count = 0;
                object->XmtObj.frameCount = (uint8_t)(object->XmtObj.transaction->count) /
                                (object->XmtObj.slotCount * object->XmtObj.serCount);
                object->XmtObj.frameIndex = 0;
                object->XmtObj.slotIndex = 0;
                /* Enable the data ready event transmit interrupt */
                CSL_REG32_FINS(&pReg->XINTCTL, MCASP_XINTCTL_XDATA,
                    CSL_MCASP_XINTCTL_XDATA_ENABLE);
                /* Disable DMA requests generation */
                CSL_REG32_FINS(&pReg->XEVTCTL, MCASP_XEVTCTL_XDATDMA,
                    CSL_MCASP_XEVTCTL_XDATDMA_RSV);
            }
        }
    }
    if (SystemP_SUCCESS == status)
    {
        /* Clear the transmitter status logic */
        CSL_REG32_WR(&pReg->XSTAT, (uint32_t)0x1FFU);

        if(attrs->hwCfg.tx.fifoCfg.fifoCtl & 0x10000)
        {
            CSL_REG32_FINS(&pReg->WFIFOCTL, MCASP_WFIFOCTL_WENA, 1);
        }
        if(MCASP_TRANSFER_MODE_DMA == object->transferMode)
        {
            /* Enable DMA requests generation */
            CSL_REG32_FINS(&pReg->XEVTCTL, MCASP_XEVTCTL_XDATDMA,
                CSL_MCASP_XEVTCTL_XDATDMA_ENABLE);
        }

        /* Flush transmitters buffers to an empty state */
        status += MCASP_bitSetGblCtl(handle, CSL_MCASP_GBLCTL_XSRCLR_MASK);

        status += MCASP_bitSetGblCtl(handle, CSL_MCASP_GBLCTL_XSRCLR_MASK);
    }
    if (SystemP_SUCCESS == status)
    {
        if (MCASP_TRANSFER_MODE_INTERRUPT == object->transferMode)
        {
            /* Verify that transmitters buffers are already written in ISR */
            regVal = CSL_REG32_RD(&pReg->XSTAT);
            /* wait for opeartion */
            while ((0U != (regVal & CSL_MCASP_XSTAT_XDATA_MASK)) && (timeout > 0))
            {
                /* update read value */
                regVal = CSL_REG32_RD(&pReg->XSTAT);
                timeout--;
            }
            if (0U == timeout)
            {
                status = SystemP_FAILURE;
            }
        }
    }
    /* When syncDeferTrigger is set the caller (MCASP_syncStart /
     * MCASP_syncStartStaggered) will release SM and FS across all instances
     * simultaneously after all prepare phases have completed.  In the normal
     * (non-sync) path the flag is 0 and the release happens here as before. */
    if ((SystemP_SUCCESS == status) && (0U == object->syncDeferTrigger))
    {
        /* Release transmit state-machine(TSM) from RESET */
        status += MCASP_bitSetGblCtl(handle, CSL_MCASP_GBLCTL_XSMRST_MASK);

        /* Release frame sync generator from RESET */
        status += MCASP_bitSetGblCtl(handle, CSL_MCASP_GBLCTL_XFRST_MASK);
    }
    return status;
}

int32_t MCASP_startTransferRx(MCASP_Handle handle)
{
    int32_t status = SystemP_SUCCESS;
    const MCASP_Attrs *attrs = NULL;
    const CSL_McaspRegs *pReg = NULL;
    MCASP_Object *object = NULL;
    uint32_t regVal;
    int32_t timeout = MCASP_DATA_TIMEOUT;

    if (NULL == handle)
    {
        status = SystemP_FAILURE;
    }
    if (SystemP_SUCCESS == status)
    {
        attrs = ((MCASP_Config *)handle)->attrs;
        if (NULL != attrs)
        {
            pReg = (const CSL_McaspRegs *)attrs->baseAddr;
            object = ((MCASP_Config *)handle)->object;
        }
        if ((NULL == pReg) || (NULL == object))
        {
            status = SystemP_FAILURE;
        }
    }
    if (SystemP_SUCCESS == status)
    {
        object->isRxStarted = 1;

        /* Initialize the global control register */
        /* start high speed clocks first */
        status += MCASP_bitSetGblCtl(handle, (uint32_t) 0x002U);
        /* start serial clocks next */
        status += MCASP_bitSetGblCtl(handle, (uint32_t) 0x001U);

        if(attrs->isSynchronous)
        {
            /* Initialize the global control register */
            /* start high speed clocks first */
            status += MCASP_bitSetGblCtl(handle, (uint32_t) 0x200U);
            /* start serial clocks next */
            status += MCASP_bitSetGblCtl(handle, (uint32_t) 0x100U);

            /* Configure pin direction register */
            if(attrs->hwCfg.gbl.pdir & 0xFFFF)
            {
                uint32_t regVal = CSL_REG32_RD(&pReg->PDIR);
                regVal = regVal | attrs->hwCfg.gbl.pdir;
                CSL_REG32_WR(&pReg->PDIR, regVal);
            }
        }

        if(MCASP_TRANSFER_MODE_DMA == object->transferMode)
        {
            /* Disable DMA requests generation */
            CSL_REG32_FINS(&pReg->REVTCTL, MCASP_REVTCTL_RDATDMA,
                    CSL_MCASP_REVTCTL_RDATDMA_RSV);
            status = MCASP_enableDmaRx((MCASP_Config *)handle);

            /* Disable the data ready event transmit interrupt */
            CSL_REG32_FINS(&pReg->RINTCTL, MCASP_RINTCTL_RDATA,
                CSL_MCASP_RINTCTL_RDATA_DISABLE);
        }
        else if(MCASP_TRANSFER_MODE_INTERRUPT == object->transferMode)
        {
            /* Get the first buffer queued and store in RcvObj to transfer from ISR. */
            MCASP_Transaction *txn = QueueP_get(object->reqQueueHandleRx);
            if (txn == object->reqQueueHandleRx)
            {
                /* No buffers are queued. */
                if (object->RcvObj.loopjobEnable == true)
                {
                    txn = &object->RcvObj.txnLoopjob;
                }
                else
                {
                    status = SystemP_FAILURE;
                }
            }
            if (SystemP_SUCCESS == status)
            {
                object->RcvObj.transaction = txn;
                object->RcvObj.count = 0;
                object->RcvObj.frameCount = (uint8_t)(object->RcvObj.transaction->count) /
                                (object->RcvObj.slotCount * object->RcvObj.serCount);
                object->RcvObj.frameIndex = 0;
                object->RcvObj.slotIndex = 0;
                /* Enable the data ready event transmit interrupt */
                CSL_REG32_FINS(&pReg->RINTCTL, MCASP_RINTCTL_RDATA,
                    CSL_MCASP_RINTCTL_RDATA_ENABLE);
                /* Disable DMA requests generation */
                CSL_REG32_FINS(&pReg->REVTCTL, MCASP_REVTCTL_RDATDMA,
                    CSL_MCASP_REVTCTL_RDATDMA_RSV);
            }
        }
        if (SystemP_SUCCESS == status)
        {
            /* Clear the receivers status logic */
            CSL_REG32_WR(&pReg->RSTAT, (uint32_t)0x1FFU);

            if(attrs->hwCfg.rx.fifoCfg.fifoCtl & 0x10000)
            {
                CSL_REG32_FINS(&pReg->RFIFOCTL, MCASP_RFIFOCTL_RENA, 1);
            }

            if(MCASP_TRANSFER_MODE_DMA == object->transferMode)
            {
                /* Enable DMA requests generation */
                CSL_REG32_FINS(&pReg->REVTCTL, MCASP_REVTCTL_RDATDMA,
                        CSL_MCASP_REVTCTL_RDATDMA_ENABLE);
            }

            /* Flush receivers buffers to an empty state */
            status += MCASP_bitSetGblCtl(handle, CSL_MCASP_GBLCTL_RSRCLR_MASK);
        }
    }
    if (SystemP_SUCCESS == status)
    {
        if (MCASP_TRANSFER_MODE_INTERRUPT == object->transferMode)
        {
            /* Verify that the receiver buffers are already read in ISR */
            regVal = CSL_REG32_RD(&pReg->RSTAT);
            /* wait for opeartion */
            while ((0U != (regVal & CSL_MCASP_RSTAT_RDATA_MASK)) && (timeout > 0))
            {
                /* update read value */
                regVal = CSL_REG32_RD(&pReg->RSTAT);
                timeout--;
            }
            if (0U == timeout)
            {
                status = SystemP_FAILURE;
            }
        }
    }
    if ((SystemP_SUCCESS == status) && (0U == object->syncDeferTrigger))
    {
        /* Release receive state-machine(TSM) from RESET */
        status += MCASP_bitSetGblCtl(handle, CSL_MCASP_GBLCTL_RSMRST_MASK);
        /* Release frame sync generator from RESET */
        status += MCASP_bitSetGblCtl(handle, CSL_MCASP_GBLCTL_RFRST_MASK);
    }
    return status;
}

int32_t MCASP_stopTransferTx(MCASP_Handle handle)
{
    int32_t status = SystemP_SUCCESS;
    const MCASP_Attrs *attrs = NULL;
    const CSL_McaspRegs *pReg = NULL;
    MCASP_Object *object = NULL;
    uint32_t regVal = 0;

    if (NULL == handle)
    {
        status = SystemP_FAILURE;
    }
    if (SystemP_SUCCESS == status)
    {
        attrs = ((MCASP_Config *)handle)->attrs;
        if (NULL != attrs)
        {
            pReg = (const CSL_McaspRegs *)attrs->baseAddr;
            object = ((MCASP_Config *)handle)->object;
        }
        if ((NULL == pReg) || (NULL == object))
        {
            status = SystemP_FAILURE;
        }
    }
    if (SystemP_SUCCESS == status)
    {
        object->isTxStarted = 0;

        /* Disable the data ready event transmit interrupt */
        CSL_REG32_FINS(&pReg->XINTCTL, MCASP_XINTCTL_XDATA,
            CSL_MCASP_XINTCTL_XDATA_DISABLE);

        if(attrs->isSynchronous && object->isRxStarted)
        {
            status += MCASP_bitSetGblCtl(handle, (uint32_t) (CSL_MCASP_XGBLCTL_XCLKRST_MASK |
                        CSL_MCASP_XGBLCTL_XHCLKRST_MASK | CSL_MCASP_XGBLCTL_XFRST_MASK));
        }
        else
        {
            CSL_REG32_WR(&pReg->XGBLCTL, 0x0);
        }

        CSL_REG32_WR(&pReg->XSTAT, 0xFFFFFFFF);

        /* Disable Tx FIFO if enabled */
        if((CSL_REG32_RD(&pReg->WFIFOCTL) & CSL_MCASP_WFIFOCTL_WENA_MASK))
        {
            CSL_REG32_FINS(&pReg->WFIFOCTL, MCASP_WFIFOCTL_WENA, CSL_MCASP_WFIFOCTL_WENA_EN_1_0X0);
        }

        if(object->transferMode == MCASP_TRANSFER_MODE_DMA)
        {
            /* Disable DMA requests generation */
            CSL_REG32_FINS(&pReg->XEVTCTL, MCASP_XEVTCTL_XDATDMA,
                CSL_MCASP_XEVTCTL_XDATDMA_RSV);
            MCASP_disableDmaTx((MCASP_Config *)handle);
        }
        else if(object->transferMode == MCASP_TRANSFER_MODE_INTERRUPT)
        {
            /* Disable the data ready event transmit interrupt */
            CSL_REG32_FINS(&pReg->XINTCTL, MCASP_XINTCTL_XDATA,
                CSL_MCASP_XINTCTL_XDATA_DISABLE);
        }

        /* Reset PDIR register */
        {
            regVal = CSL_REG32_RD(&pReg->PDIR);

            regVal = regVal & 0xFFFF0000;

            CSL_REG32_WR(&pReg->PDIR, regVal);
        }
    }
    return status;
}

int32_t MCASP_stopTransferRx(MCASP_Handle handle)
{
    int32_t status = SystemP_SUCCESS;
    const MCASP_Attrs *attrs = NULL;
    const CSL_McaspRegs *pReg = NULL;
    MCASP_Object *object = NULL;
    uint32_t regVal = 0u;

    if (NULL == handle)
    {
        status = SystemP_FAILURE;
    }
    if (SystemP_SUCCESS == status)
    {
        attrs = ((MCASP_Config *)handle)->attrs;
        if (NULL != attrs)
        {
            pReg = (const CSL_McaspRegs *)attrs->baseAddr;
            object = ((MCASP_Config *)handle)->object;
        }
        if ((NULL == pReg) || (NULL == object))
        {
            status = SystemP_FAILURE;
        }
    }
    if (SystemP_SUCCESS == status)
    {
        object->isRxStarted = 0;
        {
            CSL_REG32_FINS(&pReg->RINTCTL, MCASP_RINTCTL_RDATA,
                CSL_MCASP_RINTCTL_RDATA_DISABLE);

            if(attrs->isSynchronous && !object->isTxStarted)
            {
                regVal = CSL_REG32_RD(&pReg->PDIR);
                regVal = regVal & 0xFFFF0000;

                CSL_REG32_WR(&pReg->PDIR, regVal);

                CSL_REG32_WR(&pReg->XGBLCTL, 0);
            }

            CSL_REG32_WR(&pReg->RGBLCTL, 0);

            CSL_REG32_WR(&pReg->RSTAT, 0xFFFFFFFF);

            if((CSL_REG32_RD(&pReg->RFIFOCTL) & CSL_MCASP_RFIFOCTL_RENA_MASK))
            {
                CSL_REG32_FINS(&pReg->RFIFOCTL, MCASP_RFIFOCTL_RENA, CSL_MCASP_RFIFOCTL_RENA_EN_1_0X0);
            }
        }
        if(object->transferMode == MCASP_TRANSFER_MODE_DMA)
        {
            /* Disable DMA requests generation */
            CSL_REG32_FINS(&pReg->REVTCTL, MCASP_REVTCTL_RDATDMA,
                CSL_MCASP_REVTCTL_RDATDMA_RSV);
            MCASP_disableDmaRx((MCASP_Config *)handle);
        }
        else if(object->transferMode == MCASP_TRANSFER_MODE_INTERRUPT)
        {
            /* Disable the data ready event receive interrupt */
            CSL_REG32_FINS(&pReg->RINTCTL, MCASP_RINTCTL_RDATA,
                CSL_MCASP_RINTCTL_RDATA_DISABLE);
        }
    }
    return status;
}

static int32_t MCASP_bitClearGblCtl(const MCASP_Handle handle, uint32_t bitMask)
{
    int32_t status = SystemP_SUCCESS;
    int32_t timeout = MCASP_GBLCTL_TIMEOUT;

    if(handle != NULL)
    {
        uint32_t regVal;
        const MCASP_Attrs *attrs = ((MCASP_Config *)handle)->attrs;
        const CSL_McaspRegs *pReg = (const CSL_McaspRegs *)attrs->baseAddr;

        regVal = CSL_REG32_RD(&pReg->GBLCTL);

        /* Check if requested bit(s) are already cleared */
        if (0U != (regVal & bitMask))
        {
            regVal &= ~bitMask;
            CSL_REG32_WR(&pReg->GBLCTL, regVal);

            /* Confirm the clear operation */
            regVal = CSL_REG32_RD(&pReg->GBLCTL);

            /* wait for opeartion */
            while ((0U != (regVal & bitMask)) && (timeout > 0))
            {
                /* update read value */
                regVal = CSL_REG32_RD(&pReg->GBLCTL);
                timeout--;
            }

            if (0U == timeout)
            {
                status = SystemP_FAILURE;
            }
        }
    }
    else
    {
        status = SystemP_FAILURE;
    }

    return status;
}

static int32_t MCASP_bitSetGblCtl(const MCASP_Handle handle, uint32_t bitMask)
{
    int32_t status = SystemP_SUCCESS;
    int32_t timeout = MCASP_GBLCTL_TIMEOUT;

    if(handle != NULL)
    {
        uint32_t regVal;
        const MCASP_Attrs *attrs = ((MCASP_Config *)handle)->attrs;
        const CSL_McaspRegs *pReg = (const CSL_McaspRegs *)attrs->baseAddr;

        regVal = CSL_REG32_RD(&pReg->GBLCTL);

        /* Check if requested bit(s) are already set */
        if (bitMask != (regVal & bitMask))
        {
            regVal |= bitMask;
            CSL_REG32_WR(&pReg->GBLCTL, regVal);

            /* Confirm the clear operation */
            regVal = CSL_REG32_RD(&pReg->GBLCTL);

            /* wait for opeartion */
            while ((bitMask != (regVal & bitMask)) && (timeout > 0))
            {
                /* update read value */
                regVal = CSL_REG32_RD(&pReg->GBLCTL);
                timeout--;
            }

            if (0U == timeout)
            {
                status = SystemP_FAILURE;
            }
        }
    }
    else
    {
        status = SystemP_FAILURE;
    }

    return status;
}

/*
 * Writes GBLCTL for `count` MCASP instances back to back, then confirms all
 * of them afterward, instead of write+confirm one instance at a time. This
 * keeps the register writes as close together in time as possible, which
 * matters when the caller needs the resulting clock domains (e.g. the
 * instances' frame sync / bit clock) to start in close synchronization.
 *
 * An entry with a zero mask is left untouched. The confirmation polls every
 * instance in the same loop, each with its own timeout, and the result is
 * decided by whether the requested bits are actually set at the end.
 */
static int32_t MCASP_bitSetGblCtlMulti(MCASP_Handle *handles,
                                        const uint32_t *bitMasks,
                                        uint32_t count)
{
    int32_t  status = SystemP_SUCCESS;
    uint32_t i;
    uint32_t pending;
    const CSL_McaspRegs *pRegs[MCASP_SYNC_MAX_INSTANCES];
    uint32_t regVals[MCASP_SYNC_MAX_INSTANCES];
    int32_t  timeouts[MCASP_SYNC_MAX_INSTANCES];

    if ((NULL == handles) || (NULL == bitMasks) ||
        (0U == count) || (count > MCASP_SYNC_MAX_INSTANCES))
    {
        return SystemP_FAILURE;
    }

    for (i = 0U; i < count; i++)
    {
        if (NULL == handles[i])
        {
            return SystemP_FAILURE;
        }
        pRegs[i]    = (const CSL_McaspRegs *)
                      ((MCASP_Config *)handles[i])->attrs->baseAddr;
        regVals[i]  = CSL_REG32_RD(&pRegs[i]->GBLCTL) | bitMasks[i];
        timeouts[i] = MCASP_GBLCTL_TIMEOUT;
    }

    /* Issue all writes back to back, with no confirmation polling in
     * between, so the trigger lands on every peripheral as close together
     * as possible. */
    for (i = 0U; i < count; i++)
    {
        if (0U != bitMasks[i])
        {
            CSL_REG32_WR(&pRegs[i]->GBLCTL, regVals[i]);
        }
    }

    /* Confirm all operations afterward */
    for (i = 0U; i < count; i++)
    {
        regVals[i] = CSL_REG32_RD(&pRegs[i]->GBLCTL);
    }

    do
    {
        pending = 0U;
        for (i = 0U; i < count; i++)
        {
            if ((bitMasks[i] != (regVals[i] & bitMasks[i])) && (timeouts[i] > 0))
            {
                regVals[i] = CSL_REG32_RD(&pRegs[i]->GBLCTL);
                timeouts[i]--;
                pending = 1U;
            }
        }
    } while (0U != pending);

    for (i = 0U; i < count; i++)
    {
        if (bitMasks[i] != (regVals[i] & bitMasks[i]))
        {
            status = SystemP_FAILURE;
        }
    }

    return status;
}

/*
 * Undo a failed synchronized start for one entry: stop every requested
 * direction so the dividers, state machines, DMA and FIFOs are returned to
 * the stopped state. Stopping a direction that did not get as far as being
 * started is harmless. TX is stopped before RX so that a synchronous
 * instance, whose receiver uses the transmitter clocks, is fully reset.
 */
static void MCASP_syncStartRollback(const MCASP_SyncStartEntry_t *entry)
{
    if (1U == entry->startTx)
    {
        (void)MCASP_stopTransferTx(entry->handle);
    }
    if (1U == entry->startRx)
    {
        (void)MCASP_stopTransferRx(entry->handle);
    }
}

int32_t MCASP_syncStart(MCASP_SyncStartEntry_t *entries, uint32_t numInstances)
{
    int32_t       status = SystemP_SUCCESS;
    uint32_t      i;
    MCASP_Handle  handles[MCASP_SYNC_MAX_INSTANCES];
    uint32_t      hclkMasks[MCASP_SYNC_MAX_INSTANCES];
    uint32_t      clkMasks[MCASP_SYNC_MAX_INSTANCES];
    uint32_t      txTrigMasks[MCASP_SYNC_MAX_INSTANCES];
    uint32_t      rxTrigMasks[MCASP_SYNC_MAX_INSTANCES];
    MCASP_Object *objects[MCASP_SYNC_MAX_INSTANCES];
    uint32_t      deferSet = 0U;

    if ((NULL == entries) || (0U == numInstances) ||
        (numInstances > MCASP_SYNC_MAX_INSTANCES))
    {
        status = SystemP_FAILURE;
    }

    /* Validate every handle before touching any instance state, so a failure
     * can never leave syncDeferTrigger set on some instances. */
    for (i = 0U; (i < numInstances) && (SystemP_SUCCESS == status); i++)
    {
        if (NULL == entries[i].handle)
        {
            status = SystemP_FAILURE;
        }
    }

    for (i = 0U; (i < numInstances) && (SystemP_SUCCESS == status); i++)
    {
        handles[i]   = entries[i].handle;
        objects[i]   = ((MCASP_Config *)entries[i].handle)->object;
        hclkMasks[i] = 0U;
        clkMasks[i]  = 0U;
        txTrigMasks[i] = 0U;
        rxTrigMasks[i] = 0U;

        if (1U == entries[i].startTx)
        {
            /* TX clock dividers — released in Phase 1 (HCLK first, then BCLK). */
            hclkMasks[i] |= CSL_MCASP_GBLCTL_XHCLKRST_MASK;
            clkMasks[i]  |= CSL_MCASP_GBLCTL_XCLKRST_MASK;
            txTrigMasks[i] |= (CSL_MCASP_GBLCTL_XSMRST_MASK |
                                CSL_MCASP_GBLCTL_XFRST_MASK);
        }
        /* RX clock dividers are released in Phase 1 together with TX; only
         * SM/FS is deferred to the synchronized trigger burst. */
        if (1U == entries[i].startRx)
        {
            hclkMasks[i] |= CSL_MCASP_GBLCTL_RHCLKRST_MASK;
            clkMasks[i]  |= CSL_MCASP_GBLCTL_RCLKRST_MASK;
            rxTrigMasks[i] |= (CSL_MCASP_GBLCTL_RSMRST_MASK |
                                CSL_MCASP_GBLCTL_RFRST_MASK);
        }
        /* Suppress the per-instance SM/FS release inside startTransferTx/Rx */
        objects[i]->syncDeferTrigger = 1U;
    }

    if (SystemP_SUCCESS == status)
    {
        deferSet = 1U;
    }

    /* Phase 1 – simultaneous clock-divider release (TX, and RX where started).
     * Both BCLK domains start counting from the same instant, making the
     * relative phase between instances deterministic.  The high-speed clock
     * divider is released first and confirmed before the bit-clock divider,
     * as in MCASP_startTransferTx(); an external HCLK needs to be running
     * before the bit-clock divider is released. */
    if (SystemP_SUCCESS == status)
    {
        status = MCASP_bitSetGblCtlMulti(handles, hclkMasks, numInstances);
    }
    if (SystemP_SUCCESS == status)
    {
        status = MCASP_bitSetGblCtlMulti(handles, clkMasks, numInstances);
    }

    /* Phase 2 – prepare each direction independently (DMA, FIFO, XSRCLR …).
     * The clock dividers are already released; no SM/FS is fired yet. */
    for (i = 0U; (i < numInstances) && (SystemP_SUCCESS == status); i++)
    {
        if (1U == entries[i].startTx)
        {
            status = MCASP_startTransferTx(entries[i].handle);
        }
    }
    for (i = 0U; (i < numInstances) && (SystemP_SUCCESS == status); i++)
    {
        if (1U == entries[i].startRx)
        {
            status = MCASP_startTransferRx(entries[i].handle);
        }
    }

    /* Phase 3 – simultaneous SM + FS trigger across all instances.
     * With a synchronous receiver the first frame sync comes from the
     * transmitter, and a receiver released together with (or after) it
     * misses the first frame, so the receivers are released before the
     * transmitters.  An asynchronous instance has independent RX clocks and
     * frame sync, so RX and TX are released in a single write. */
    if (SystemP_SUCCESS == status)
    {
        for (i = 0U; i < numInstances; i++)
        {
            if (0U == ((MCASP_Config *)handles[i])->attrs->isSynchronous)
            {
                rxTrigMasks[i] |= txTrigMasks[i];
                txTrigMasks[i]  = 0U;
            }
        }
        status = MCASP_bitSetGblCtlMulti(handles, rxTrigMasks, numInstances);
    }
    if (SystemP_SUCCESS == status)
    {
        status = MCASP_bitSetGblCtlMulti(handles, txTrigMasks, numInstances);
    }

    /* A failure after the dividers were released can leave some instances
     * started and others not. Stop every requested direction so no instance
     * is left running or half started. The defer flag is only set once all
     * handles were validated, so a validation failure touched no hardware. */
    if ((1U == deferSet) && (SystemP_SUCCESS != status))
    {
        for (i = 0U; i < numInstances; i++)
        {
            MCASP_syncStartRollback(&entries[i]);
        }
    }

    /* Clear the defer flag so instances remain usable individually.  The
     * flag is only set once all handles were validated, so on a validation
     * failure there is nothing to clear. */
    if (1U == deferSet)
    {
        for (i = 0U; i < numInstances; i++)
        {
            objects[i]->syncDeferTrigger = 0U;
        }
    }

    return status;
}

#ifdef BUILD_C7X
/* The C7x DPL has no CycleCounterP_nsToTicks(); its TSC counts at the CPU clock. */
static uint32_t MCASP_nsToTicks(uint32_t nanosecs)
{
    return (uint32_t)(((uint64_t)nanosecs * SOC_getSelfCpuClk()) / 1000000000ULL);
}
#else
static uint32_t MCASP_nsToTicks(uint32_t nanosecs)
{
    return (uint32_t)CycleCounterP_nsToTicks((uint64_t)nanosecs);
}
#endif

int32_t MCASP_syncStartStaggered(MCASP_SyncStartEntry_t *leadEntry,
                                  MCASP_SyncStartEntry_t *lagEntry,
                                  uint32_t leadTimeNs)
{
    int32_t  status = SystemP_SUCCESS;
    MCASP_Handle  handles[2];
    uint32_t      hclkMasks[2];
    uint32_t      clkMasks[2];
    uint32_t      trigMaskLead = 0U;
    uint32_t      trigMaskLag  = 0U;
    MCASP_Object *objLead, *objLag;
    const CSL_McaspRegs *pRegLead, *pRegLag;
    uint32_t regVal;
    const uint32_t rxMask = (CSL_MCASP_GBLCTL_RSMRST_MASK | CSL_MCASP_GBLCTL_RFRST_MASK);
    uint32_t startTick, ticksToWait;
    int32_t  timeoutLead, timeoutLag;

    if ((NULL == leadEntry) || (NULL == lagEntry) ||
        (NULL == leadEntry->handle) || (NULL == lagEntry->handle))
    {
        status = SystemP_FAILURE;
    }

    if (SystemP_SUCCESS == status)
    {
        objLead  = ((MCASP_Config *)leadEntry->handle)->object;
        objLag   = ((MCASP_Config *)lagEntry->handle)->object;
        pRegLead = (const CSL_McaspRegs *)
                   ((MCASP_Config *)leadEntry->handle)->attrs->baseAddr;
        pRegLag  = (const CSL_McaspRegs *)
                   ((MCASP_Config *)lagEntry->handle)->attrs->baseAddr;

        handles[0] = leadEntry->handle;
        handles[1] = lagEntry->handle;
        hclkMasks[0] = 0U;
        hclkMasks[1] = 0U;
        clkMasks[0] = 0U;
        clkMasks[1] = 0U;

        if (1U == leadEntry->startTx)
        {
            hclkMasks[0] |= CSL_MCASP_GBLCTL_XHCLKRST_MASK;
            clkMasks[0]  |= CSL_MCASP_GBLCTL_XCLKRST_MASK;
            trigMaskLead |= (CSL_MCASP_GBLCTL_XSMRST_MASK | CSL_MCASP_GBLCTL_XFRST_MASK);
        }
        if (1U == leadEntry->startRx)
        {
            hclkMasks[0] |= CSL_MCASP_GBLCTL_RHCLKRST_MASK;
            clkMasks[0]  |= CSL_MCASP_GBLCTL_RCLKRST_MASK;
            trigMaskLead |= (CSL_MCASP_GBLCTL_RSMRST_MASK | CSL_MCASP_GBLCTL_RFRST_MASK);
        }
        if (1U == lagEntry->startTx)
        {
            hclkMasks[1] |= CSL_MCASP_GBLCTL_XHCLKRST_MASK;
            clkMasks[1]  |= CSL_MCASP_GBLCTL_XCLKRST_MASK;
            trigMaskLag  |= (CSL_MCASP_GBLCTL_XSMRST_MASK | CSL_MCASP_GBLCTL_XFRST_MASK);
        }
        if (1U == lagEntry->startRx)
        {
            hclkMasks[1] |= CSL_MCASP_GBLCTL_RHCLKRST_MASK;
            clkMasks[1]  |= CSL_MCASP_GBLCTL_RCLKRST_MASK;
            trigMaskLag |= (CSL_MCASP_GBLCTL_RSMRST_MASK | CSL_MCASP_GBLCTL_RFRST_MASK);
        }

        objLead->syncDeferTrigger = 1U;
        objLag->syncDeferTrigger  = 1U;

        /* Phase 1 – simultaneous clock-divider release: HCLK dividers first,
         * then the bit-clock dividers once the HCLK is confirmed running. */
        status = MCASP_bitSetGblCtlMulti(handles, hclkMasks, 2U);
        if (SystemP_SUCCESS == status)
        {
            status = MCASP_bitSetGblCtlMulti(handles, clkMasks, 2U);
        }

        /* Phase 2 – prepare. */
        if ((SystemP_SUCCESS == status) && (1U == leadEntry->startTx))
        {
            status = MCASP_startTransferTx(leadEntry->handle);
        }
        if ((SystemP_SUCCESS == status) && (1U == lagEntry->startTx))
        {
            status = MCASP_startTransferTx(lagEntry->handle);
        }
        if ((SystemP_SUCCESS == status) && (1U == leadEntry->startRx))
        {
            status = MCASP_startTransferRx(leadEntry->handle);
        }
        if ((SystemP_SUCCESS == status) && (1U == lagEntry->startRx))
        {
            status = MCASP_startTransferRx(lagEntry->handle);
        }

        /* Phase 3 – staggered trigger.
         * Lead (larger CLK product → longer latency) fires first.  After the
         * calibrated delay the lag instance fires, so both first FS edges land
         * at the same wall-clock time despite the different internal latencies. */
        if (SystemP_SUCCESS == status)
        {
            timeoutLead = MCASP_GBLCTL_TIMEOUT;
            timeoutLag  = MCASP_GBLCTL_TIMEOUT;

            ticksToWait = MCASP_nsToTicks(leadTimeNs);

            /* Trigger lead.  Synchronous instance: receiver first, then
             * transmitter (the receiver takes its frame sync from the
             * transmitter and must be running before the first frame sync,
             * otherwise it misses the first frame).  Asynchronous instance:
             * RX has its own clocks and frame sync, so RX and TX are released
             * together in the single write below. */
            if ((0U != (trigMaskLead & rxMask)) &&
                (0U != ((MCASP_Config *)leadEntry->handle)->attrs->isSynchronous))
            {
                regVal = CSL_REG32_RD(&pRegLead->GBLCTL) | (trigMaskLead & rxMask);
                CSL_REG32_WR(&pRegLead->GBLCTL, regVal);
            }
            regVal = CSL_REG32_RD(&pRegLead->GBLCTL) | trigMaskLead;
            CSL_REG32_WR(&pRegLead->GBLCTL, regVal);

            /* Busy-wait for calibrated inter-trigger gap. */
            startTick   = CycleCounterP_getCount32();
            while ((CycleCounterP_getCount32() - startTick) < ticksToWait) { ; }

            /* Trigger lag: same ordering rule as the lead above */
            if ((0U != (trigMaskLag & rxMask)) &&
                (0U != ((MCASP_Config *)lagEntry->handle)->attrs->isSynchronous))
            {
                regVal = CSL_REG32_RD(&pRegLag->GBLCTL) | (trigMaskLag & rxMask);
                CSL_REG32_WR(&pRegLag->GBLCTL, regVal);
            }
            regVal = CSL_REG32_RD(&pRegLag->GBLCTL) | trigMaskLag;
            CSL_REG32_WR(&pRegLag->GBLCTL, regVal);

            /* Confirm lead */
            regVal = CSL_REG32_RD(&pRegLead->GBLCTL);
            while ((trigMaskLead != (regVal & trigMaskLead)) && (timeoutLead > 0))
            {
                regVal = CSL_REG32_RD(&pRegLead->GBLCTL);
                timeoutLead--;
            }
            if (0 == timeoutLead)
            {
                status = SystemP_FAILURE;
            }

            /* Confirm lag */
            regVal = CSL_REG32_RD(&pRegLag->GBLCTL);
            while ((trigMaskLag != (regVal & trigMaskLag)) && (timeoutLag > 0))
            {
                regVal = CSL_REG32_RD(&pRegLag->GBLCTL);
                timeoutLag--;
            }
            if (0 == timeoutLag)
            {
                status = SystemP_FAILURE;
            }
        }

        /* Stop both instances if any step after the divider release failed,
         * so neither is left running or half started. */
        if (SystemP_SUCCESS != status)
        {
            MCASP_syncStartRollback(leadEntry);
            MCASP_syncStartRollback(lagEntry);
        }

        objLead->syncDeferTrigger = 0U;
        objLag->syncDeferTrigger  = 0U;
    }

    return status;
}

static int32_t MCASP_getBufferOffset(MCASP_TransferObj *xfrObj, uint8_t serIdx,
                                                             uint32_t* pOffset)
{
    int32_t status = SystemP_SUCCESS;

    switch(xfrObj->bufferFormat)
    {
        case MCASP_AUDBUFF_FORMAT_1SER_MULTISLOT_INTERLEAVED:
        case MCASP_AUDBUFF_FORMAT_MULTISER_MULTISLOT_SEMI_INTERLEAVED_1:
        {
            *pOffset = xfrObj->count;
            break;
        }
        case MCASP_AUDBUFF_FORMAT_1SER_MULTISLOT_NON_INTERLEAVED:
        {
            *pOffset = (xfrObj->frameIndex * xfrObj->frameCount) + xfrObj->slotIndex;
            xfrObj->frameIndex++;
            if (xfrObj->frameIndex == xfrObj->slotCount)
            {
                xfrObj->slotIndex++;
                xfrObj->frameIndex = 0;
            }
            break;
        }
        case MCASP_AUDBUFF_FORMAT_MULTISER_MULTISLOT_SEMI_INTERLEAVED_2:
        {
            *pOffset = (serIdx * xfrObj->frameCount * xfrObj->slotCount) +
                     (xfrObj->frameIndex * xfrObj->slotCount) +
                      xfrObj->slotIndex;
            if (serIdx == xfrObj->serCount - 1)
            {
                xfrObj->slotIndex++;
                if (xfrObj->slotIndex == xfrObj->slotCount)
                {
                    xfrObj->slotIndex = 0;
                    xfrObj->frameIndex++;
                }
            }
            break;
        }
        default:
        {
            status = SystemP_FAILURE;
            break;
        }
    }

    return status;
}

static void MCASP_tx_isr(void *args)
{
    const MCASP_Attrs *attrs = ((MCASP_Config *)args)->attrs;
    const CSL_McaspRegs *pReg = (const CSL_McaspRegs *)attrs->baseAddr;
    MCASP_Object *object = ((MCASP_Config *)args)->object;
    MCASP_TransferObj *xfrObj = &(object->XmtObj);
    MCASP_Transaction *txn = xfrObj->transaction;
    uint32_t regVal, tmpVal, offset;
    int32_t status = SystemP_SUCCESS;
    uint8_t serIdx;

    /* Check if there is a transmitter buffer empty event */
    regVal = CSL_REG32_RD(&pReg->XSTAT);

#ifdef ENABLE_MCASP_FAULT_INJECTION
    /* Inject fault by calling the stub handler */
    Test_Mcasp_FaultInjectStubHandler(0, &regVal); /* 0 = TX side */
#endif

    if ((CSL_MCASP_XSTAT_XDATA_MASK == (regVal & CSL_MCASP_XSTAT_XDATA_MASK)))
    {
        /* Check if CPU transfer is through the DATA port */
        regVal = CSL_REG32_RD(&pReg->XFMT);
        if ((CSL_MCASP_XFMT_XBUSEL_VBUSP == (regVal & CSL_MCASP_XFMT_XBUSEL_MASK)))
        {
            /* TODO: Write active slot data for transmit channels subsequently
                     using only MCASP_TXBUF0 DATA port physical address */
        }
        else
        {
            /* Explicitly write active slot data to different Tx buffers CFG
               port addresses */
            for (serIdx = 0; serIdx < xfrObj->serCount; serIdx++)
            {
                /* Check if Transmit buffer ready */
                regVal = CSL_REG32_RD(&pReg->SRCTL0 + xfrObj->serArray[serIdx]);
                if (CSL_MCASP_SRCTL0_XRDY_MASK == (regVal & CSL_MCASP_SRCTL0_XRDY_MASK))
                {
                    /* get audio buffer offset based on buffer format */
                    status = MCASP_getBufferOffset(xfrObj, serIdx, &offset);

                    /* Write active slot data */
                    if (SystemP_SUCCESS == status)
                    {
                        tmpVal = *((uint32_t *)txn->buf + offset);
                        CSL_REG32_WR(&pReg->XBUF0 + xfrObj->serArray[serIdx], tmpVal);
                        xfrObj->count++;

                        if (xfrObj->count >= txn->count)
                        {
                            uint32_t callCbFxn = true;
                            if (txn == &object->XmtObj.txnLoopjob)
                            {
                                /* current transaction is from loopjob. */
                                callCbFxn = false;
                            }
                            /* transfer from current buffer is complete. */
                            /* get next buffer and program. */
                            MCASP_Transaction *newTxn = QueueP_get(object->reqQueueHandleTx);
                            if (newTxn == object->reqQueueHandleTx)
                            {
                                /* No new buffers are loaded. */
                                if (object->XmtObj.loopjobEnable == true)
                                {
                                    newTxn = &object->XmtObj.txnLoopjob;
                                }
                                else
                                {
                                    /* repeate the current txn. */
                                    newTxn = txn;
                                    callCbFxn = false;
                                }
                            }
                            if (callCbFxn == true)
                            {
                                /* Give callback to the current transaction. */
                                txn->status = SystemP_SUCCESS;
                                xfrObj->cbFxn((MCASP_Handle *)args, txn);
                            }
                            xfrObj->transaction = newTxn;
                            xfrObj->count = 0;
                            xfrObj->frameCount = (uint8_t)(newTxn->count) / (xfrObj->slotCount * xfrObj->serCount);
                            xfrObj->frameIndex = 0;
                            xfrObj->slotIndex = 0;
                        }
                    }
                }
            }
        }

        if (SystemP_SUCCESS == status)
        {
            /* Check if there is LAST SLOT request event */
            regVal = CSL_REG32_RD(&pReg->XSTAT);
            if (CSL_MCASP_XSTAT_XLAST_MASK == (regVal & CSL_MCASP_XSTAT_XLAST_MASK))
            {
                /* Last slot */
                /* Clear the XLAST bit */
                CSL_REG32_FINS(&pReg->XSTAT, MCASP_XSTAT_XLAST,
                            CSL_MCASP_XSTAT_XLAST_YES);
            }
        }
    }
    else
    {
        if ((CSL_MCASP_XSTAT_XERR_MASK == (regVal & CSL_MCASP_XSTAT_XERR_MASK)))
        {
            /* TODO: Tx Error Handelling */
        }
        else
        {
            /* TODO: Tx Start of frame and odd/even slot processing */
        }
    }
}

static void MCASP_rx_isr(void *args)
{
    const MCASP_Attrs *attrs = ((MCASP_Config *)args)->attrs;
    const CSL_McaspRegs *pReg = (const CSL_McaspRegs *)attrs->baseAddr;
    MCASP_Object *object = ((MCASP_Config *)args)->object;
    MCASP_TransferObj *xfrObj = &(object->RcvObj);
    MCASP_Transaction *txn = xfrObj->transaction;
    uint32_t regVal, offset;
    int32_t status = SystemP_SUCCESS;
    uint8_t serIdx;

    /* Check if there is a receiver buffer full event */
    regVal = CSL_REG32_RD(&pReg->RSTAT);

#ifdef ENABLE_MCASP_FAULT_INJECTION
    /* Inject fault by calling the stub handler */
    Test_Mcasp_FaultInjectStubHandler(1, &regVal); /* 1 = RX side */
#endif

    if ((CSL_MCASP_RSTAT_RDATA_MASK == (regVal & CSL_MCASP_RSTAT_RDATA_MASK)))
    {
        /* Check if CPU transfer is through the DATA port */
        regVal = CSL_REG32_RD(&pReg->RFMT);
        if ((CSL_MCASP_RFMT_RBUSEL_VBUSP == (regVal & CSL_MCASP_RFMT_RBUSEL_MASK)))
        {
            /* TODO: Read active slot data for receive channels subsequently
                     using only MCASP_RXBUF0 DATA port physical address */
        }
        else
        {
            /* Explicitly read active slot data from different Rx buffers CFG
               port addresses */
            for (serIdx = 0; serIdx < xfrObj->serCount; serIdx++)
            {
                /* Check if Receive buffer ready */
                regVal = CSL_REG32_RD(&pReg->SRCTL0 + xfrObj->serArray[serIdx]);
                if (CSL_MCASP_SRCTL0_RRDY_MASK == (regVal & CSL_MCASP_SRCTL0_RRDY_MASK))
                {
                    /* get audio buffer offset based on buffer format */
                    status = MCASP_getBufferOffset(xfrObj, serIdx, &offset);

                    /* Read active slot data */
                    if (SystemP_SUCCESS == status)
                    {
                        *((uint32_t *)txn->buf + offset) =
                                CSL_REG32_RD(&pReg->RBUF0 + xfrObj->serArray[serIdx]);
                        xfrObj->count++;
                        if (xfrObj->count >= txn->count)
                        {
                            uint32_t callCbFxn = true;
                            if (txn == &object->RcvObj.txnLoopjob)
                            {
                                /* current transaction is from loopjob. */
                                callCbFxn = false;
                            }
                            /* transfer from current buffer is complete. */
                            /* get next buffer and program. */
                            MCASP_Transaction *newTxn = QueueP_get(object->reqQueueHandleRx);
                            if (newTxn == object->reqQueueHandleRx)
                            {
                                /* No new buffers are loaded. */
                                if (object->RcvObj.loopjobEnable == true)
                                {
                                    newTxn = &object->RcvObj.txnLoopjob;
                                }
                                else
                                {
                                    /* repeate the current txn. */
                                    newTxn = txn;
                                    callCbFxn = false;
                                }
                            }
                            if (callCbFxn == true)
                            {
                                /* Give callback to the current transaction. */
                                txn->status = SystemP_SUCCESS;
                                xfrObj->cbFxn((MCASP_Handle *)args, txn);
                            }
                            xfrObj->transaction = newTxn;
                            xfrObj->count = 0;
                            xfrObj->frameCount = (uint8_t)(newTxn->count) / (xfrObj->slotCount * xfrObj->serCount);
                            xfrObj->frameIndex = 0;
                            xfrObj->slotIndex = 0;
                        }
                    }
                }
            }
        }

        if (SystemP_SUCCESS == status)
        {
            /* Check if there is LAST SLOT request event */
            regVal = CSL_REG32_RD(&pReg->RSTAT);
            if (CSL_MCASP_RSTAT_RLAST_MASK == (regVal & CSL_MCASP_RSTAT_RLAST_MASK))
            {
                /* Last slot */
                /* Clear the XLAST bit */
                CSL_REG32_FINS(&pReg->RSTAT, MCASP_RSTAT_RLAST,
                            CSL_MCASP_RSTAT_RLAST_YES);
            }
        }
    }
    else
    {
        if ((CSL_MCASP_RSTAT_RERR_MASK == (regVal & CSL_MCASP_RSTAT_RERR_MASK)))
        {
            /* TODO: Rx Error Handeling */
        }
        else
        {
            /* TODO: Rx Start of frame and odd/even slot processing */
        }
    }
}

int32_t MCASP_setTxTxnCount(MCASP_Handle handle, uint32_t txnCount)
{
    int32_t status = SystemP_SUCCESS;
    MCASP_Object *object = NULL;

    if ((NULL == handle) || (0U == txnCount))
    {
        status = SystemP_FAILURE;
    }

    if(status == SystemP_SUCCESS)
    {
        object = ((MCASP_Config *)handle)->object;

        object->txDmaIcnt.initDone = MCASP_TXN_COUNT_OVERRIDE;

        {
            const MCASP_Attrs *attrs = ((MCASP_Config *)handle)->attrs;
            uint32_t wbc = MCASP_getTxWordByteCount(attrs);
            status = MCASP_prepareDmaIcnts(handle, (uint64_t)txnCount * (uint64_t)wbc, 1U);
        }
    }

    return status;
}

int32_t MCASP_setRxTxnCount(MCASP_Handle handle, uint32_t txnCount)
{
    int32_t status = SystemP_SUCCESS;
    MCASP_Object *object = NULL;

    if ((NULL == handle) || (0U == txnCount))
    {
        status = SystemP_FAILURE;
    }

    if(status == SystemP_SUCCESS)
    {
        object = ((MCASP_Config *)handle)->object;

        object->rxDmaIcnt.initDone = MCASP_TXN_COUNT_OVERRIDE;

        {
            const MCASP_Attrs *attrs = ((MCASP_Config *)handle)->attrs;
            uint32_t wbc = MCASP_getRxWordByteCount(attrs);
            status = MCASP_prepareDmaIcnts(handle, (uint64_t)txnCount * (uint64_t)wbc, 0U);
        }
    }

    return status;
}

/**
 * Returns total bytes pending in a queue.
 * All MCASP buffers in a queue are the same size, so:
 * total = QueueP_getSize() * head->count * wordByteCount
 */
static uint32_t MCASP_getQueueBytes(QueueP_Handle queueHandle, uint32_t wordByteCount)
{
    MCASP_Transaction *head = (MCASP_Transaction *)QueueP_peekHead(queueHandle);

    if (head == NULL)
    {
        return 0U;
    }

    return (QueueP_getSize(queueHandle) * head->count) * wordByteCount;
}

int32_t MCASP_getTxQueueStatus(MCASP_Handle handle, MCASP_QueueStatus *qStatus)
{
    int32_t status = SystemP_SUCCESS;
    MCASP_Object *object = NULL;

    if ((NULL == handle) || (NULL == qStatus))
    {
        status = SystemP_FAILURE;
    }

    if (SystemP_SUCCESS == status)
    {
        object = ((MCASP_Config *)handle)->object;
        if (NULL == object)
        {
            status = SystemP_FAILURE;
        }
    }

    if (SystemP_SUCCESS == status)
    {
        const MCASP_Attrs *attrs = ((MCASP_Config *)handle)->attrs;
        uint32_t totalBytes = MCASP_getQueueBytes(object->reqQueueHandleTx,
                                                  MCASP_getTxWordByteCount(attrs));

        qStatus->numPendingBufs = QueueP_getSize(object->reqQueueHandleTx);

        qStatus->totalPendingSamples = (qStatus->sampleSize > 0U) ?
                                       (totalBytes / qStatus->sampleSize) : totalBytes;
    }

    return status;
}

int32_t MCASP_getTxPresentationTime(MCASP_Handle handle,
                                           MCASP_PresentationTime *pTime)
{
    int32_t status = SystemP_SUCCESS;
    MCASP_Object *object = NULL;
    uint32_t queueBytes = 0U;
    uint32_t txWbc = WORD_BYTE_COUNT;

    if ((NULL == handle) || (NULL == pTime))
    {
        status = SystemP_FAILURE;
    }

    if (SystemP_SUCCESS == status)
    {
        object = ((MCASP_Config *)handle)->object;
        if (NULL == object)
        {
            status = SystemP_FAILURE;
        }
    }

    if (SystemP_SUCCESS == status)
    {
        /*
         * Take an atomic snapshot of the queue, TRPD byte counters, and DMA
         * channel stats to ensure all three reads are consistent with each
         * other. Without this critical section, a concurrent TX DMA ISR could
         * modify these values between reads, causing the same buffer to be
         * counted in multiple sources and producing an over-estimate.
         */
        uint32_t dmaProcessed    = 0U;
        uint32_t dmaInFlight     = 0U;
        uint32_t dmaPacketCnt    = 0U;
        uint32_t trpdUserPending = 0U;

        const MCASP_Attrs *ptAttrs = ((MCASP_Config *)handle)->attrs;
        txWbc = MCASP_getTxWordByteCount(ptAttrs);

        uintptr_t key = HwiP_disable();

        queueBytes = MCASP_getQueueBytes(object->reqQueueHandleTx, txWbc);

        if (object->lastFilled != MCASP_INVALID_TXN_IDX && object->dmaChCfg != NULL)
        {
            MCASP_Transaction **cbParams  = (MCASP_Transaction **)object->dmaChCfg->txCbParams;
            uint32_t loopjobBytes = (uint32_t)object->XmtObj.txnLoopjob.count * txWbc;
            uint32_t slot = (object->lastPlayed + 1U) % MCASP_TX_DMA_TR_COUNT;
            uint32_t end  = (object->lastFilled + 1U) % MCASP_TX_DMA_TR_COUNT;
            while (slot != end)
            {
                if (cbParams[slot] != NULL)
                {
                    trpdUserPending += (uint32_t)cbParams[slot]->count * txWbc;
                }
                else
                {
                    trpdUserPending += loopjobBytes;
                }
                slot = (slot + 1U) % MCASP_TX_DMA_TR_COUNT;
            }
        }

        if (object->isTxStarted != 0U && object->dmaChCfg != NULL)
        {
            MCASP_getTxDmaProgress((MCASP_Config *)handle,
                                   &dmaProcessed,
                                   &dmaInFlight,
                                   &dmaPacketCnt);
        }

        HwiP_restore(key);

        if (trpdUserPending >= dmaProcessed)
        {
            trpdUserPending -= dmaProcessed;
        }
        else
        {
            trpdUserPending = 0U;
        }

        if (object->txSampleRate > 0U)
        {
            uint32_t totalBytes;
            uint32_t bytesPerSec = (object->txSampleRate * object->XmtObj.slotCount * txWbc);

            if ((queueBytes > 0U) || (trpdUserPending > 0U))
            {
                /* Either the queue has user bytes pending or TRPD slots are
                 * still carrying user data (or both). Sum them to get the
                 * total uncommitted user bytes, then subtract the bytes
                 * already in-flight in the current DMA transfer to arrive
                 * at the true remaining latency. */
                totalBytes = queueBytes + trpdUserPending;
                if (totalBytes >= dmaInFlight)
                {
                    totalBytes -= dmaInFlight;
                }
                else
                {
                    totalBytes = 0U;
                }
            }
            else if (object->isTxStarted != 0U)
            {
                /* No user bytes anywhere — full ring is cycling loopjob.
                 * Estimate latency as remaining bytes in the current loopjob
                 * slot plus the full loopjob slots DMA must complete before
                 * the next user buffer can be loaded.
                 */
                {
                    uint32_t loopjobBytes = (uint32_t)object->XmtObj.txnLoopjob.count *
                                            txWbc;
                    uint32_t currentSlot  = (object->lastPlayed + 1U) %
                                            MCASP_TX_DMA_TR_COUNT;
                    uint32_t nextCandidate;

                    if (object->lastFilled != MCASP_INVALID_TXN_IDX)
                    {
                        uint32_t P    = object->lastPlayed;
                        uint32_t diff = (P < object->lastFilled) ?
                                        (object->lastFilled - P) :
                                        (MCASP_TX_DMA_TR_COUNT - P + object->lastFilled);
                        /*
                         * Determine nextCandidate based on whether enough
                         * slots remain between lastPlayed and lastFilled for
                         * the ISR to advance using lastFilled, or whether it
                         * must fall back to a lastPlayed-relative slot.
                         */
                        if (diff >= (dmaPacketCnt + 1U + 2U))
                        {
                            nextCandidate = (object->lastFilled + 1U) % MCASP_TX_DMA_TR_COUNT;
                        }
                        else
                        {
                            nextCandidate = (currentSlot + 2U) % MCASP_TX_DMA_TR_COUNT;
                        }
                    }
                    else
                    {
                        nextCandidate = (currentSlot + 2U) % MCASP_TX_DMA_TR_COUNT;
                    }

                    uint32_t slotsToFF = (nextCandidate + MCASP_TX_DMA_TR_COUNT -
                                          currentSlot - 1U) % MCASP_TX_DMA_TR_COUNT;
                    uint32_t remaining = (loopjobBytes >= dmaInFlight) ?
                                         (loopjobBytes - dmaInFlight) : 0U;
                    totalBytes = remaining + slotsToFF * loopjobBytes;
                }
            }
            else
            {
                totalBytes = 0U;
            }

            if (bytesPerSec > 0U)
            {
                pTime->offsetUs = (uint32_t)((uint64_t)totalBytes * USEC_PER_SEC / bytesPerSec);
            }
        }
        else
        {
            pTime->offsetUs = 0U;
        }
        pTime->samplesRemaining = queueBytes / txWbc;
    }

    return status;
}

int32_t MCASP_clkAdjEnable(MCASP_Handle handle)
{
    int32_t status = SystemP_SUCCESS;
    const MCASP_Attrs *attrs = NULL;
    const CSL_McaspRegs *pReg = NULL;

    if (NULL == handle)
    {
        status = SystemP_FAILURE;
    }
    else
    {
        attrs = ((MCASP_Config *)handle)->attrs;
        if(NULL != attrs)
        {
            pReg = (const CSL_McaspRegs *)attrs->baseAddr;
            if(NULL != pReg)
            {
                CSL_REG32_FINS(&pReg->CLKADJEN, MCASP_CLKADJEN_ENABLE,
                        CSL_MCASP_CLKADJEN_ENABLE_ENABLE);
            }
            else
            {
                status = SystemP_FAILURE;
            }            
        }
        else
        {
            status = SystemP_FAILURE;
        }
    }

    return status;
}

int32_t MCASP_clkAdjDisable(MCASP_Handle handle)
{
    int32_t status = SystemP_SUCCESS;
    const MCASP_Attrs *attrs = NULL;
    const CSL_McaspRegs *pReg = NULL;

    if (NULL == handle)
    {
        status = SystemP_FAILURE;
    }
    else
    {
        attrs = ((MCASP_Config *)handle)->attrs;
        if(NULL != attrs)
        {
            pReg = (const CSL_McaspRegs *)attrs->baseAddr;
            if(NULL != pReg)
            {
                CSL_REG32_FINS(&pReg->CLKADJEN, MCASP_CLKADJEN_ENABLE,
                            CSL_MCASP_CLKADJEN_ENABLE_DISABLE);
            }
            else
            {
                status = SystemP_FAILURE;
            }            
        }
        else
        {
            status = SystemP_FAILURE;
        }
    }

    return status;
}

int32_t MCASP_clkAdjSet(MCASP_Handle handle, uint32_t dir, uint32_t sel, uint32_t adj)
{
    int32_t status = SystemP_SUCCESS;
    const volatile uint32_t *pCtl = NULL;
    uint32_t busyMask, adjMask, adjShift;
    uint32_t timeout = MCASP_CLK_ADJ_BUSY_TIMEOUT;
    uint32_t regVal;
    const MCASP_Attrs *attrs = NULL;
    const CSL_McaspRegs *pReg = NULL;
    uintptr_t key;

    if ((NULL == handle) ||
        ((MCASP_CLK_ADJ_DIR_TX != dir) && (MCASP_CLK_ADJ_DIR_RX != dir)) ||
        ((MCASP_CLK_ADJ_SEL_HCLK != sel) && (MCASP_CLK_ADJ_SEL_ACLK != sel)) ||
        ((MCASP_CLK_ADJ_NONE != adj) && (MCASP_CLK_ADJ_MINUS_ONE != adj) &&
         (MCASP_CLK_ADJ_PLUS_ONE != adj)) ||
        (TRUE != ((MCASP_Config *)handle)->object->isOpen))
    {
        status = SystemP_FAILURE;
    }
    else
    {
        attrs = ((MCASP_Config *)handle)->attrs;
        if(NULL != attrs)
        {
            pReg = (const CSL_McaspRegs *)attrs->baseAddr;
            if(NULL == pReg)
            {
                status = SystemP_FAILURE;
            }            
        }
        else
        {
            status = SystemP_FAILURE;
        }
    }

    if (SystemP_SUCCESS == status)
    {
        attrs = ((MCASP_Config *)handle)->attrs;
        pReg = (const CSL_McaspRegs *)attrs->baseAddr;

        /* ADJBUSY and ADJ field position is the same in all 4 control registers */
        busyMask = CSL_MCASP_ACLKXCTL_ADJBUSY_MASK;
        adjMask  = CSL_MCASP_ACLKXCTL_CLKXADJ_MASK;
        adjShift = CSL_MCASP_ACLKXCTL_CLKXADJ_SHIFT;

        if (MCASP_CLK_ADJ_DIR_TX == dir)
        {
            pCtl = (MCASP_CLK_ADJ_SEL_HCLK == sel) ? &pReg->AHCLKXCTL : &pReg->ACLKXCTL;
        }
        else
        {
            pCtl = (MCASP_CLK_ADJ_SEL_HCLK == sel) ? &pReg->AHCLKRCTL : &pReg->ACLKRCTL;
        }

        key = HwiP_disable();

        /* Wait for the previous one-shot adjust to complete */
        regVal = CSL_REG32_RD(pCtl);
        while ((0U != (regVal & busyMask)) && (timeout > 0U))
        {
            regVal = CSL_REG32_RD(pCtl);
            timeout--;
        }

        if (0U == timeout)
        {
            status = SystemP_FAILURE;
        }
        else
        {
            regVal &= ~(adjMask | busyMask);
            regVal |= ((adj << adjShift) & adjMask);
            CSL_REG32_WR(pCtl, regVal);
        }

        HwiP_restore(key);
    }

    return status;
}
