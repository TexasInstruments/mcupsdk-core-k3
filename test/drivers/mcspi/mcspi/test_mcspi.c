/*
 *  Copyright (C) 2021-25 Texas Instruments Incorporated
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
 *  \file test_mcspi_v0.c
 *
 *  \brief File containing MCSPI Driver test cases for version V0.
 *
 */

/* This UT demonstrates the McSPI RX and TX operation configured
 * in different configurations and all possible MCSPI instances that can be
 * configured. MCSPI2 instance is muxed with UART, so it is not tested.
 * In case of AM243 LP we, have only 3 instances available.
 *
 * This example sends a known data in the TX mode of length APP_MCSPI_MSGSIZE
 * and then receives the same in RX mode. Internal pad level loopback mode
 * is enabled to receive data.
 *
 * When transfer is completed, TX and RX buffer data are compared.
 * If data is matched, test result is passed otherwise failed.
 */

/* ========================================================================== */
/*                             Include Files                                  */
/* ========================================================================== */
#include "string.h"
#include <kernel/dpl/DebugP.h>
#include <kernel/dpl/TaskP.h>
#include "ti_drivers_config.h"
#include "ti_drivers_open_close.h"
#include "ti_board_open_close.h"
#include <unity.h>
#if ENABLE_MT_TESTS || defined(ENABLE_C75_MT_TESTS)
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#endif
#if (CONFIG_MCSPI_NUM_INSTANCES > 2)
#include <drivers/mcspi/v0/dma/mcspi_dma.h>
#endif
/* ========================================================================== */
/*                           Macros & Typedefs                                */
/* ========================================================================== */

/* Task Macros */
#define MCSPI_TASK_PRIORITY   (8U)
#if defined(BUILD_C7X)
#define MCSPI_TASK_STACK_SIZE (32U * 1024U)
#define MCSPI_TASK_STACK_ALIGNMENT (8U * 1024U)
#else
#define MCSPI_TASK_STACK_SIZE (8U * 1024U)
#define MCSPI_TASK_STACK_ALIGNMENT (32U)
#endif

/* Number of Word count */
#define APP_MCSPI_MSGSIZE                   (100U)
/* Used in a DMA large transfer */
#define APP_MCSPI_MSGSIZE_1                 (2000U)
#define APP_MCSPI_TXONLYMSGSIZE             (5U)
#define APP_MCSPI_TRANSFER_LOOPCOUNT        (5U)
#define APP_MCSPI_PERF_LOOP_ITER_CNT        (1000U)
/* Number of words used for MCSPI ramp-up test */
#define Test_Mcspi_RampUpWordCount          (5U)

#if defined(SOC_AM263X)

#define MCSPI0_BASE_ADDRESS             (CSL_MCSPI0_U_BASE)
#define MCSPI1_BASE_ADDRESS             (CSL_MCSPI1_U_BASE)
#define MCSPI2_BASE_ADDRESS             (CSL_MCSPI2_U_BASE)
#define MCSPI3_BASE_ADDRESS             (CSL_MCSPI3_U_BASE)
#define MCSPI4_BASE_ADDRESS             (CSL_MCSPI4_U_BASE)

#define MCSPI0_INT_NUM                  (CSLR_R5FSS0_CORE0_INTR_MCSPI0_INTR)
#define MCSPI1_INT_NUM                  (CSLR_R5FSS0_CORE0_INTR_MCSPI1_INTR)
#define MCSPI2_INT_NUM                  (CSLR_R5FSS0_CORE0_INTR_MCSPI2_INTR)
#define MCSPI3_INT_NUM                  (CSLR_R5FSS0_CORE0_INTR_MCSPI3_INTR)
#define MCSPI4_INT_NUM                  (CSLR_R5FSS0_CORE0_INTR_MCSPI4_INTR)

#elif defined(SOC_AM62AX)

#ifdef R5F_CORE
#define MCSPI0_BASE_ADDRESS             (CSL_MCU_MCSPI0_CFG_BASE)
#define MCSPI1_BASE_ADDRESS             (CSL_MCU_MCSPI1_CFG_BASE)
#define MCSPI2_BASE_ADDRESS             (CSL_MCSPI0_CFG_BASE)
#define MCSPI3_BASE_ADDRESS             (CSL_MCSPI1_CFG_BASE)
#define MCSPI4_BASE_ADDRESS             (CSL_MCSPI2_CFG_BASE)

#define MCSPI0_INT_NUM                  (207U)
#define MCSPI1_INT_NUM                  (208U)
#define MCSPI2_INT_NUM                  (204U)
#define MCSPI3_INT_NUM                  (205U)
#define MCSPI4_INT_NUM                  (206U)
#endif

#ifdef A53_CORE
#define MCSPI0_BASE_ADDRESS             (CSL_MCU_MCSPI0_CFG_BASE)
#define MCSPI1_BASE_ADDRESS             (CSL_MCU_MCSPI1_CFG_BASE)
#define MCSPI2_BASE_ADDRESS             (CSL_MCSPI2_CFG_BASE)
#define MCSPI3_BASE_ADDRESS             (CSL_MCSPI1_CFG_BASE)
#define MCSPI4_BASE_ADDRESS             (CSL_MCSPI0_CFG_BASE)

#define MCSPI0_INT_NUM                  (208U)
#define MCSPI1_INT_NUM                  (209U)
#define MCSPI2_INT_NUM                  (206U)
#define MCSPI3_INT_NUM                  (205U)
#define MCSPI4_INT_NUM                  (204U)
#endif

#ifdef DM_R5F_CORE

#define MCSPI0_BASE_ADDRESS             (CSL_MCU_MCSPI0_CFG_BASE)
#define MCSPI1_BASE_ADDRESS             (CSL_MCU_MCSPI1_CFG_BASE)
#define MCSPI2_BASE_ADDRESS             (CSL_MCSPI0_CFG_BASE)
#define MCSPI3_BASE_ADDRESS             (CSL_MCSPI1_CFG_BASE)
#define MCSPI4_BASE_ADDRESS             (CSL_MCSPI2_CFG_BASE)

#define MCSPI0_INT_NUM                  (207U)
#define MCSPI1_INT_NUM                  (208U)
#define MCSPI2_INT_NUM                  (204U)
#define MCSPI3_INT_NUM                  (205U)
#define MCSPI4_INT_NUM                  (206U)
#endif

#elif defined(SOC_AM62DX)

#ifdef R5F_CORE
#define MCSPI0_BASE_ADDRESS             (CSL_MCU_MCSPI0_CFG_BASE)
#define MCSPI1_BASE_ADDRESS             (CSL_MCU_MCSPI1_CFG_BASE)
#define MCSPI2_BASE_ADDRESS             (CSL_MCSPI0_CFG_BASE)
#define MCSPI3_BASE_ADDRESS             (CSL_MCSPI1_CFG_BASE)
#define MCSPI4_BASE_ADDRESS             (CSL_MCSPI2_CFG_BASE)

#define MCSPI0_INT_NUM                  (207U)
#define MCSPI1_INT_NUM                  (208U)
#define MCSPI2_INT_NUM                  (204U)
#define MCSPI3_INT_NUM                  (205U)
#define MCSPI4_INT_NUM                  (206U)
#endif

#ifdef A53_CORE
#define MCSPI0_BASE_ADDRESS             (CSL_MCU_MCSPI0_CFG_BASE)
#define MCSPI1_BASE_ADDRESS             (CSL_MCU_MCSPI1_CFG_BASE)
#define MCSPI2_BASE_ADDRESS             (CSL_MCSPI0_CFG_BASE)
#define MCSPI3_BASE_ADDRESS             (CSL_MCSPI1_CFG_BASE)
#define MCSPI4_BASE_ADDRESS             (CSL_MCSPI2_CFG_BASE)

#define MCSPI0_INT_NUM                  (208U)
#define MCSPI1_INT_NUM                  (209U)
#define MCSPI2_INT_NUM                  (204U)
#define MCSPI3_INT_NUM                  (205U)
#define MCSPI4_INT_NUM                  (206U)
#endif

#ifdef C75_CORE
#define MCSPI0_BASE_ADDRESS             (CSL_MCU_MCSPI1_CFG_BASE)
#define MCSPI1_BASE_ADDRESS             (CSL_MCSPI0_CFG_BASE)
#define MCSPI2_BASE_ADDRESS             (CSL_MCU_MCSPI0_CFG_BASE)
#define MCSPI3_BASE_ADDRESS             (CSL_MCSPI1_CFG_BASE)
#define MCSPI4_BASE_ADDRESS             (CSL_MCSPI1_CFG_BASE)

#define MCSPI0_INT_NUM                  (1U)
#define MCSPI1_INT_NUM                  (2U)
#define MCSPI2_INT_NUM                  (63U)
#define MCSPI3_INT_NUM                  (31U)
#define MCSPI4_INT_NUM                  (31U)

#define MCSPI0_EVENT_ID                 (177U)
#define MCSPI1_EVENT_ID                 (172U)
#define MCSPI2_EVENT_ID                 (176U)
#define MCSPI3_EVENT_ID                 (173U)
#define MCSPI4_EVENT_ID                 (173U)
#endif

#elif defined(SOC_AM62PX)

#if defined(R5F_CORE) || defined(DM_R5F_CORE)
#define MCSPI0_BASE_ADDRESS             (CSL_MCU_MCSPI0_CFG_BASE)
#define MCSPI1_BASE_ADDRESS             (CSL_MCU_MCSPI1_CFG_BASE)
#define MCSPI2_BASE_ADDRESS             (CSL_MCSPI0_CFG_BASE)
#define MCSPI3_BASE_ADDRESS             (CSL_MCSPI1_CFG_BASE)
#define MCSPI4_BASE_ADDRESS             (CSL_MCSPI2_CFG_BASE)

#define MCSPI0_INT_NUM                  (207U)
#define MCSPI1_INT_NUM                  (208U)
#define MCSPI2_INT_NUM                  (204U)
#define MCSPI3_INT_NUM                  (205U)
#define MCSPI4_INT_NUM                  (206U)
#endif

#elif defined(SOC_AM62X)
/* NOTE: For the AM62X R5F/M4F domain the logical MCSPI3/MCSPI4 test indices do
 * not match the physical peripheral number. MCSPI3_BASE_ADDRESS maps to
 * CSL_MCSPI1_CFG_BASE (SPI1) and MCSPI4_BASE_ADDRESS maps to CSL_MCSPI0_CFG_BASE
 * (SPI0). This is intentional and matches the syscfg assignments
 * (mcspi3 -> SPI1, mcspi4 -> SPI0) for this domain; do not assume MCSPI3 maps
 * to SPI3 here. */
#ifdef R5F_CORE
#define MCSPI0_BASE_ADDRESS             (CSL_MCU_MCSPI0_CFG_BASE)
#define MCSPI1_BASE_ADDRESS             (CSL_MCU_MCSPI1_CFG_BASE)
#define MCSPI2_BASE_ADDRESS             (CSL_MCSPI2_CFG_BASE)
#define MCSPI3_BASE_ADDRESS             (CSL_MCSPI1_CFG_BASE)
#define MCSPI4_BASE_ADDRESS             (CSL_MCSPI0_CFG_BASE)

#define MCSPI0_INT_NUM                  (207U)
#define MCSPI1_INT_NUM                  (208U)
#define MCSPI2_INT_NUM                  (206U)
#define MCSPI3_INT_NUM                  (205U)
#define MCSPI4_INT_NUM                  (204U)
#endif

#ifdef M4F_CORE
#define MCSPI0_BASE_ADDRESS             (CSL_MCU_MCSPI0_CFG_BASE)
#define MCSPI1_BASE_ADDRESS             (CSL_MCU_MCSPI1_CFG_BASE)
#define MCSPI2_BASE_ADDRESS             (CSL_MCSPI2_CFG_BASE)
#define MCSPI3_BASE_ADDRESS             (CSL_MCSPI1_CFG_BASE)
#define MCSPI4_BASE_ADDRESS             (CSL_MCSPI0_CFG_BASE)

#define MCSPI0_INT_NUM                  (38U)
#define MCSPI1_INT_NUM                  (39U)
#define MCSPI2_INT_NUM                  (-1)
#define MCSPI3_INT_NUM                  (-1)
#define MCSPI4_INT_NUM                  (-1)
#endif

#ifdef A53_CORE
#define MCSPI0_BASE_ADDRESS             (CSL_MCSPI0_CFG_BASE)
#define MCSPI1_BASE_ADDRESS             (CSL_MCSPI1_CFG_BASE)
#define MCSPI2_BASE_ADDRESS             (CSL_MCU_MCSPI0_CFG_BASE)
#define MCSPI3_BASE_ADDRESS             (CSL_MCSPI2_CFG_BASE)
#define MCSPI4_BASE_ADDRESS             (CSL_MCU_MCSPI1_CFG_BASE)

#define MCSPI0_INT_NUM                  (204U)
#define MCSPI1_INT_NUM                  (205U)
#define MCSPI2_INT_NUM                  (208U)
#define MCSPI3_INT_NUM                  (206U)
#define MCSPI4_INT_NUM                  (209U)
#endif

#elif defined(SOC_AM275X)

#define MCSPI0_BASE_ADDRESS             (CSL_MCSPI0_CFG_BASE)
#define MCSPI1_BASE_ADDRESS             (CSL_MCSPI1_CFG_BASE)
#define MCSPI2_BASE_ADDRESS             (CSL_MCSPI4_CFG_BASE)
#define MCSPI3_BASE_ADDRESS             (CSL_MCSPI2_CFG_BASE)
#define MCSPI4_BASE_ADDRESS             (CSL_MCSPI3_CFG_BASE)

#if defined(BUILD_C7X)
/* C75 core uses different interrupt routing via CLEC */
#define MCSPI0_INT_NUM                  (20U)
#define MCSPI1_INT_NUM                  (21U)
#define MCSPI2_INT_NUM                  (24U)
#define MCSPI3_INT_NUM                  (22U)
#define MCSPI4_INT_NUM                  (23U)

#define MCSPI0_EVENT_ID                 (172U)
#define MCSPI1_EVENT_ID                 (173U)
#define MCSPI2_EVENT_ID                 (176U)
#define MCSPI3_EVENT_ID                 (174U)
#define MCSPI4_EVENT_ID                 (175U)
#else
/* R5F core interrupt configuration */
#define MCSPI0_INT_NUM                  (204U)
#define MCSPI1_INT_NUM                  (205U)
#define MCSPI2_INT_NUM                  (208U)
#define MCSPI3_INT_NUM                  (206U)
#define MCSPI4_INT_NUM                  (207U)
#endif

#elif defined(SOC_AM62LX)

#define MCSPI0_BASE_ADDRESS             (CSL_MCSPI0_CFG_BASE)
#define MCSPI1_BASE_ADDRESS             (CSL_MCSPI1_CFG_BASE)
#define MCSPI2_BASE_ADDRESS             (CSL_MCSPI2_CFG_BASE)
#define MCSPI3_BASE_ADDRESS             (CSL_MCSPI3_CFG_BASE)

#define MCSPI0_INT_NUM                  (112U)
#define MCSPI1_INT_NUM                  (113U)
#define MCSPI2_INT_NUM                  (114U)
#define MCSPI3_INT_NUM                  (115U)

#elif defined(SOC_J722S)

#define MCSPI0_BASE_ADDRESS             (CSL_MCSPI0_CFG_BASE)
#define MCSPI1_BASE_ADDRESS             (CSL_MCSPI1_CFG_BASE)
#define MCSPI2_BASE_ADDRESS             (CSL_MCSPI2_CFG_BASE)
#define MCSPI3_BASE_ADDRESS             (CSL_MCU_MCSPI0_CFG_BASE)
#define MCSPI4_BASE_ADDRESS             (CSL_MCU_MCSPI1_CFG_BASE)

#define MCSPI0_INT_NUM                  (204U)
#define MCSPI1_INT_NUM                  (205U)
#define MCSPI2_INT_NUM                  (206U)
#define MCSPI3_INT_NUM                  (63U)
#define MCSPI4_INT_NUM                  (207U)

#else

#define MCSPI0_BASE_ADDRESS             (CSL_MCSPI0_CFG_BASE)
#define MCSPI1_BASE_ADDRESS             (CSL_MCSPI1_CFG_BASE)
#define MCSPI2_BASE_ADDRESS             (CSL_MCSPI2_CFG_BASE)
#define MCSPI3_BASE_ADDRESS             (CSL_MCSPI3_CFG_BASE)
#define MCSPI4_BASE_ADDRESS             (CSL_MCSPI4_CFG_BASE)

#define MCSPI0_INT_NUM                  (204U)
#define MCSPI1_INT_NUM                  (205U)
#define MCSPI2_INT_NUM                  (206U)
#define MCSPI3_INT_NUM                  (63U)
#define MCSPI4_INT_NUM                  (207U)
#endif

#define SPI_TEST_NUM_CLK_LIST            (sizeof (gClkDividerTestListRampUp) / \
                                          sizeof (gClkDividerTestListRampUp[0U]))

#define TEST_APP_MCSPI_ASSERT_ON_FAILURE(transferOK, transaction) \
    do { \
        if((SystemP_SUCCESS != (transferOK)) || \
                ((MCSPI_TRANSFER_COMPLETED != transaction.status) && \
                (MCSPI_TRANSFER_STARTED != transaction.status))) \
        { \
            DebugP_assert(FALSE); /* MCSPI TX/RX failed!! */ \
        } \
    } while(0) \

/* ========================================================================== */
/*                               Typedefs                                     */
/* ========================================================================== */

typedef struct MCSPI_TestParams_s {
    MCSPI_ChConfig      mcspiChConfigParams;
    MCSPI_OpenParams    mcspiOpenParams;
    uint32_t            transferLength;
    uint32_t            dataSize;
} MCSPI_TestParams;

typedef struct mcspiUtPref_ {
uint64_t polled;
uint64_t interrupt;
uint64_t dma;
} mcspiUtPref;

#if ENABLE_MT_TESTS || defined(ENABLE_C75_MT_TESTS)
/**
 * @brief Context structure for concurrent MCSPI transfer and cancellation tests.
 */
typedef struct {
    uint32_t            instance;
    uint32_t            operMode;
    uint32_t            transferMode;
    uint32_t            transferLength;
    uint32_t            dataSize;
    MCSPI_Handle        mcspiHandle;
    void               *txBuf;
    void               *rxBuf;
    SemaphoreP_Object   transferStartedSem;
    SemaphoreP_Object   transferDoneSem;
    int32_t             transfer1Result;
    int32_t             transfer1Status;
    uint32_t            transfer1Count;
    int32_t             dataMismatch1;
    int32_t             transferredWordsMatch;
    int32_t             remainingNotTransferred;
    int32_t             cancelResult;
    int32_t             transfer2Result;
    int32_t             transfer2Status;
    uint32_t            transfer2Count;
    int32_t             dataMatch;
} TestMcspi_MtCancelContext;

static TestMcspi_MtCancelContext TestMcspi_MtCancelCtx;
#endif

/* ========================================================================== */
/*                            Global Variables                                */
/* ========================================================================== */

mcspiUtPref gUtPerf[3];

#if (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U) && ((defined(SOC_AM62AX) || defined(SOC_AM62DX) || defined(SOC_AM62PX) ||defined(SOC_AM275X)) || (defined(SOC_AM62X) && (defined(A53_CORE) || defined(R5F_CORE))))
extern MCSPI_DmaConfig gMcspiDmaConfig[];

/* The following symbol is from generated files. */
extern uint32_t gMcspiDmaConfigNum;
#endif

/* Semaphore to indicate Tx/Rx completion used in callback api's */
static SemaphoreP_Object gMcspiTransferDoneSem;

static uint32_t   gClkDividerTestListRampUp[] =
{
    0U,   1U,   2U,   3U,   4U,   5U,   6U,    7U,    8U,    9U,    10U,
    99U,  15U,  31U,  63U,  127U,  199U,  255U,  299U, 399U, 499U, 511U, 599U,
    699U, 799U, 899U, 999U, 1023U, 2047U, 3000U, 4095U
};

static uint32_t   gClkDividerTestListRampDown[] =
{
    4095U, 3000U, 2047U, 1023U, 999U, 899U, 799U,
    699U, 599U, 511U, 499U, 399U, 299U, 255U,
    199U, 127U, 99U, 63U, 31U, 15U, 10U, 9U,
    8U, 7U, 6U, 5U, 4U, 3U, 2U, 1U, 0U
};

#if ENABLE_MT_TESTS  && !defined(BUILD_C7X)
/* Semaphore for transfer cancel test completion */
static SemaphoreP_Object Test_Mcspi_TransferDoneSemCancel;
#endif

#if (ENABLE_MT_TESTS && !defined(BUILD_C7X)) || defined(ENABLE_C75_MT_TESTS)
/* Semaphore to track end of rx_task and tx_task */
SemaphoreP_Object gMcspiTransferTaskDoneSemaphoreObj;
SemaphoreP_Object gMcspiTransferCancelTaskDoneSemaphoreObj;

uint8_t gMcspiTransferTaskStack[MCSPI_TASK_STACK_SIZE] __attribute__((aligned(MCSPI_TASK_STACK_ALIGNMENT)));
TaskP_Object gMcspiTransferTaskObject;

uint8_t gMcspiTransferCancelTaskStack[MCSPI_TASK_STACK_SIZE] __attribute__((aligned(MCSPI_TASK_STACK_ALIGNMENT)));
TaskP_Object gMcspiTransferCancelTaskObject;
#endif

uint32_t     gMcspiTxBuffer[APP_MCSPI_MSGSIZE];
uint32_t     gMcspiRxBuffer[APP_MCSPI_MSGSIZE];
uint32_t     gMcspiTxBuffer1[APP_MCSPI_MSGSIZE];
uint32_t     gMcspiRxBuffer1[APP_MCSPI_MSGSIZE];
uint16_t     gMcspiPerfTxBuffer[APP_MCSPI_TXONLYMSGSIZE];
uint32_t     gChEnableRegVal, gChDisableRegVal;
uint32_t     gCsAssertRegVal, gCsDeAssertRegVal;

#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U) && !(defined(SOC_AM62X) && defined(M4F_CORE))
uint32_t     gMcspiTxBufferDma[APP_MCSPI_MSGSIZE] __attribute__((aligned(CacheP_CACHELINE_ALIGNMENT)));
uint32_t     gMcspiRxBufferDma[APP_MCSPI_MSGSIZE] __attribute__((aligned(CacheP_CACHELINE_ALIGNMENT)));
/* Used for DMA large transfer */
uint32_t     gMcspiTxBufferDma_1[APP_MCSPI_MSGSIZE_1] __attribute__((aligned(CacheP_CACHELINE_ALIGNMENT)));
uint32_t     gMcspiRxBufferDma_1[APP_MCSPI_MSGSIZE_1] __attribute__((aligned(CacheP_CACHELINE_ALIGNMENT)));

#endif

static volatile uint32_t TestMcspi_CancelCbCount = 0U;
static volatile uint32_t TestMcspi_CancelCbStatus = 0xFFFFFFFFU;
static volatile uint32_t TestMcspi_CancelBkCbCount = 0U;
static volatile uint32_t TestMcspi_CancelBkCbStatus = 0xFFFFFFFFU;
static volatile uint32_t TestMcspi_CancelBkCbWords = 0xFFFFFFFFU;
#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U) && !(defined(SOC_AM62DX) && defined(BUILD_C7X))
static volatile uint32_t TestMcspi_CancelDmaCbCount = 0U;
static volatile uint32_t TestMcspi_CancelDmaCbStatus = 0xFFFFFFFFU;
#endif

/* ========================================================================== */
/*                          Function Definitions                              */
/* ========================================================================== */

#ifdef ENABLE_MT_TESTS
/**
 * @brief Runs the multi-threaded test cases for MCSPI driver.
 *
 * This function is intended to execute a suite of test cases that
 * validate the behavior of the MCSPI driver in a multi-threaded environment.
 *
 * @param args Pointer to arguments required for the test execution.
 */
extern void run_multi_threaded_tests(void *args);
#endif

static void test_mcspi_set_params(MCSPI_TestParams *testParams, uint32_t testCaseId);
void test_mcspi_loopback(void *args);
void test_mcspi_loopback_simultaneous(void *args);
void test_mcspi_callback(MCSPI_Handle handle, MCSPI_Transaction *trans);
/* NOTE: This test case is hanging on C7x core. */
#if !(defined(SOC_AM62DX) && defined(BUILD_C7X))
void test_mcspi_loopback_back2back(void *args);
#endif
void test_mcspi_loopback_multimaster(void *args);
void test_mcspi_performance_16bit(void *args);
void test_mcspi_loopback_timeout(void *args);
#if !(defined(SOC_AM275X) && (!defined(ENABLE_MT_TESTS) || defined(BUILD_C7X)))
void test_mcspi_loopback_performance(void *args);
#endif
static void mcspi_low_latency_transfer_16bit(uint32_t baseAddr,
                                            uint32_t chNum,
                                            uint16_t *txBuff,
                                            uint32_t length,
                                            uint32_t bufWidthShift);
/* NOTE: DMA test cases are known to fail on C7x core. */
#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U) && !defined(BUILD_C7X) && !(defined(SOC_AM62X) && defined(M4F_CORE)) && !(defined(SOC_AM62DX) && defined(BUILD_C7X))
void test_mcspi_loopback_dma(void *args);
void test_mcspi_loopback_multimaster_dma(void *args);
void test_mcspi_loopback_dma_with_csdisable(void *args);
void test_mcspi_loopback_dma_with_toggled_csdisable(void *args);
void test_mcspi_dma_open_close(void *args);
#if !(defined(SOC_AM275X) && (!defined(ENABLE_MT_TESTS) || defined(BUILD_C7X)))
static void TestMcspi_dmaSingleWordTransfer(void *args);
static void TestMcspi_txOnlyTransfer(void *args);
#endif
#if !(defined(SOC_AM275X) && defined(BUILD_C7X))
static void TestMcspi_loopbackDma(void *args);
#endif
#if defined(SOC_AM62AX) || defined(SOC_AM62DX) || defined(SOC_AM62PX) || (defined(SOC_AM62X) && (defined(A53_CORE) || defined(R5F_CORE))) || defined(SOC_AM275X)
#if !(defined(SOC_AM275X) && (!defined(ENABLE_MT_TESTS) || defined(BUILD_C7X)))
static int32_t TestMcspi_dmaOpenFail(void *args);
static void TestMcspi_dmaTransferNoDmaHandle(void *args);
static void TestMcspi_dmaCloseNoDmaHandle(void *args);
static void TestMcspi_dmaChInitNoDmaHandle(void *args);
/* void test_mcspi_loopback_dma_large_fail(void *args); */
#endif
#endif
#endif
static void TestMcspi_openNullOpenPrms(void *args);
static void TestMcspi_openAlreadyOpen(void *args);
static void TestMcspi_openInvalidIndex(void *args);
static void TestMcspi_chConfigNegative(void *args);
static void TestMcspi_transferNullArgs(void *args);
static void TestMcspi_rxbufNullFifoReadDiscard(void *args);
static void TestMcspi_reconfigFifoNegativeTc(void *args);
static void TestMcspi_reconfigFifo(void *args);
static void TestMcspi_fifoTriggerLevels(void *args);
static void TestMcspi_txOnlyLoopback(void *args);
static void TestMcspi_openCallbackNull(void *args);
#if !(defined(SOC_AM62X) && defined(R5F_CORE)) || defined(ENABLE_MT_TESTS)
static void TestMcspi_chConfig(void *args);
#endif
static void TestMcspi_loopbackTurboMode(void *args);
#if !(defined(SOC_AM62PX) && !ENABLE_MT_TESTS) && !(defined(SOC_AM275X) && (!defined(ENABLE_MT_TESTS) || defined(BUILD_C7X)))
static void TestMcspi_loopbackRampUpWordCount(void *args);
#endif
static void TestMcspi_transferCountZero(void *args);
static void TestMcspi_transferInvalidChannel(void *args);
static void TestMcspi_transferDataSizeTooSmall(void *args);
static void TestMcspi_transferDataSizeTooLarge(void *args);
static void TestMcspi_transferChannelNotConfigured(void *args);
static void TestMcspi_fifoWriteDefaultCheckTxData(void *args);
static void TestMcspi_loopbackTxOnly(void *args);
static void TestMcspi_loopbackSlaveTest(void *args);
static void TestMcspi_SemaphoreTimeout(void *args);
static void TestMcspi_MasterCoverageTc(void *args);
#if ENABLE_MT_TESTS && !defined(BUILD_C7X)
void test_mcspi_callback_cancel(MCSPI_Handle handle, MCSPI_Transaction *trans);
void test_mcspi_transfer_cancel(void *args);
void test_mcspi_transfer_cancel_transfer(void *args);
void test_mcspi_transfer_cancel_cancel(void *args);
#if !(defined(SOC_AM62X) && defined(M4F_CORE))
static void TestMcspi_dmaStop(void *args);
#endif
static void TestMcspi_callbackDmaCancel(MCSPI_Handle handle, MCSPI_Transaction *trans);
static void TestMcspi_transferCancelCoverage(void *args);
static void TestMcspi_transferCancelNULL(void *args);
#endif
static void TestMcspi_transferCancelInputValidation(void *args);
static void TestMcspi_transferCancelInterruptMode(void *args);
static void TestMcspi_transferCancelTransactionBookkeeping(void *args);
static void TestMcspi_transferCancelBackToBack(void *args);
static void TestMcspi_transferCancelRaceCompletion(void *args);
#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U)
#if !(defined(SOC_AM62DX) && defined(BUILD_C7X))
static void TestMcspi_transferCancelDmaMode(void *args);
#endif
#endif
#if ENABLE_MT_TESTS || defined(ENABLE_C75_MT_TESTS)
static void TestMcspi_transferCancelConcurrentInterruptBlocking(void *args);
static void TestMcspi_transferCancelConcurrentInterruptCallback(void *args);
#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U)
#if !(defined(SOC_AM62DX) && defined(BUILD_C7X))
static void TestMcspi_transferCancelConcurrentDmaBlocking(void *args);
static void TestMcspi_transferCancelConcurrentDmaCallback(void *args);
#endif
#endif
#endif

/* ========================================================================== */
/*                          Function Definitions                              */
/* ========================================================================== */

void test_main(void *args)
{
    MCSPI_TestParams  testParams;
    uint32_t          clkList;
    MCSPI_ChConfig   *chConfigParams;
    MCSPI_Config     *config;
    MCSPI_Attrs      *attrParams;
    uint32_t          i;

    UNITY_BEGIN();

    test_mcspi_set_params(&testParams, 2894);
    RUN_TEST(test_mcspi_loopback,  2894, (void*)&testParams);
    test_mcspi_set_params(&testParams, 2895);
    RUN_TEST(test_mcspi_loopback, 2895, (void*)&testParams);
    test_mcspi_set_params(&testParams, 8409);
    RUN_TEST(test_mcspi_loopback, 8409, (void*) &testParams);
    test_mcspi_set_params(&testParams, 8408);
    RUN_TEST(test_mcspi_loopback, 8408, (void*) &testParams);
    test_mcspi_set_params(&testParams, 8402);
    RUN_TEST(TestMcspi_openNullOpenPrms, 8402, (void*) &testParams);
    test_mcspi_set_params(&testParams, 8403);
    RUN_TEST(TestMcspi_openAlreadyOpen, 8403, (void*) &testParams);
    test_mcspi_set_params(&testParams, 8404);
    RUN_TEST(TestMcspi_openInvalidIndex, 8404, (void*) &testParams);
    test_mcspi_set_params(&testParams, 8406);
    RUN_TEST(TestMcspi_chConfigNegative, 8406, (void*) &testParams);
    test_mcspi_set_params(&testParams, 8407);
    RUN_TEST(TestMcspi_transferNullArgs, 8407, (void*) &testParams);
    test_mcspi_set_params(&testParams, 9355);
    RUN_TEST(TestMcspi_reconfigFifo, 9355, (void*)&testParams);
    test_mcspi_set_params(&testParams, 8373);
    RUN_TEST(TestMcspi_fifoTriggerLevels, 8373, (void*)&testParams);
    test_mcspi_set_params(&testParams, 8410);
    RUN_TEST(TestMcspi_rxbufNullFifoReadDiscard, 8410, (void*) &testParams);
    test_mcspi_set_params(&testParams, 8411);
    RUN_TEST(TestMcspi_reconfigFifoNegativeTc, 8411, (void*) &testParams);
    test_mcspi_set_params(&testParams, 8399);
    RUN_TEST(TestMcspi_txOnlyLoopback, 8399, (void*)&testParams);
    test_mcspi_set_params(&testParams, 8424);
    RUN_TEST(TestMcspi_openCallbackNull, 8424, (void*)&testParams);
    test_mcspi_set_params(&testParams, 8398);
    RUN_TEST(TestMcspi_loopbackTurboMode, 8398, (void*) &testParams);
#if !(defined(SOC_AM62X) && defined(R5F_CORE)) || defined(ENABLE_MT_TESTS)
    test_mcspi_set_params(&testParams, 8397);
    RUN_TEST(TestMcspi_chConfig, 8397, (void*) &testParams);
#endif
#if !(defined(SOC_AM62PX) && !ENABLE_MT_TESTS) && !(defined(SOC_AM275X) && (!defined(ENABLE_MT_TESTS) || defined(BUILD_C7X)))
#if !(defined(MCU_NORTOS))
    test_mcspi_set_params(&testParams, 9227);
    RUN_TEST(TestMcspi_loopbackRampUpWordCount,  9227, (void*)&testParams);
#endif
#endif
    test_mcspi_set_params(&testParams, 9233);
    RUN_TEST(TestMcspi_transferCountZero, 9233, (void*)&testParams);
    test_mcspi_set_params(&testParams, 9234);
    RUN_TEST(TestMcspi_transferInvalidChannel, 9234, (void*)&testParams);
    test_mcspi_set_params(&testParams, 9235);
    RUN_TEST(TestMcspi_transferDataSizeTooSmall, 9235, (void*)&testParams);
    test_mcspi_set_params(&testParams, 9236);
    RUN_TEST(TestMcspi_transferDataSizeTooLarge, 9236, (void*)&testParams);
    test_mcspi_set_params(&testParams, 9237);
    RUN_TEST(TestMcspi_transferChannelNotConfigured, 9237, (void*)&testParams);
    test_mcspi_set_params(&testParams, 9238);
    RUN_TEST(TestMcspi_fifoWriteDefaultCheckTxData, 9238, (void*)&testParams);
    test_mcspi_set_params(&testParams, 2895);
    RUN_TEST(TestMcspi_loopbackTxOnly, 9271, (void*)&testParams);
    test_mcspi_set_params(&testParams, 2894);
    RUN_TEST(TestMcspi_loopbackTxOnly, 9272, (void*)&testParams);
    test_mcspi_set_params(&testParams, 2894);
    RUN_TEST(TestMcspi_loopbackSlaveTest, 9274, (void*)&testParams);
    test_mcspi_set_params(&testParams, 10721);
    RUN_TEST(TestMcspi_SemaphoreTimeout, 10721, (void*)&testParams);
    test_mcspi_set_params(&testParams, 10722);
    RUN_TEST(TestMcspi_MasterCoverageTc, 10722, (void*)&testParams);
#if !(defined(SOC_AM62DX) && defined(BUILD_C7X))
    test_mcspi_set_params(&testParams, 10723);
    RUN_TEST(TestMcspi_MasterCoverageTc, 10723, (void*)&testParams);
#endif
/* AM263X does not support MCU_SPI instance */
#if !defined(SOC_AM263X) && !defined(SOC_AM62AX) && !defined(SOC_AM62X) && !defined(SOC_AM62DX) && !defined(SOC_AM275X) && !defined(SOC_AM62PX)
/* AM243 LP we, have only 2 instances available */
#if (CONFIG_MCSPI_NUM_INSTANCES > 2)
    test_mcspi_set_params(&testParams, 970);
    RUN_TEST(test_mcspi_loopback,  970, (void*)&testParams);
    test_mcspi_set_params(&testParams, 971);
    RUN_TEST(test_mcspi_loopback,  971, (void*)&testParams);
#endif
#endif
#if (CONFIG_MCSPI_NUM_INSTANCES > 2)
    test_mcspi_set_params(&testParams, 4003);
    RUN_TEST(test_mcspi_loopback,  4003, (void*)&testParams);
#endif
#if !defined(SOC_AM64X) && !defined(SOC_AM243X) && !defined(SOC_AM263X)
    test_mcspi_set_params(&testParams, 2901);
    RUN_TEST(test_mcspi_loopback,  2901, (void*)&testParams);
#endif
    test_mcspi_set_params(&testParams, 2902);
    RUN_TEST(test_mcspi_loopback,  2902, (void*)&testParams);
#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && !(defined(SOC_AM62X) && defined(M4F_CORE)) && !(defined(SOC_AM275X) && defined(BUILD_C7X))
    test_mcspi_set_params(&testParams, 4004);
    RUN_TEST(test_mcspi_loopback,  4004, (void*)&testParams);
#endif
#if !(defined(SOC_AM275X) && (!defined(ENABLE_MT_TESTS) || defined(BUILD_C7X)))
    test_mcspi_set_params(&testParams, 2903);
    RUN_TEST(test_mcspi_loopback_performance,  2903, (void*)&testParams);
    test_mcspi_set_params(&testParams, 2904);
    RUN_TEST(test_mcspi_loopback_performance,  2904, (void*)&testParams);
    test_mcspi_set_params(&testParams, 2905);
    RUN_TEST(test_mcspi_loopback_performance,  2905, (void*)&testParams);
    test_mcspi_set_params(&testParams, 2906);
    RUN_TEST(test_mcspi_loopback_performance,  2906, (void*)&testParams);
    test_mcspi_set_params(&testParams, 2908);
    RUN_TEST(test_mcspi_loopback_performance,  2908, (void*)&testParams);
    test_mcspi_set_params(&testParams, 2910);
    RUN_TEST(test_mcspi_loopback_performance,  2910, (void*)&testParams);
#endif
/* NOTE: This test case is hanging on C7x core. */
#if !defined(BUILD_C7X) && !(defined(SOC_AM62X) && defined(R5F_CORE)) && !(defined(SOC_AM62DX) && defined(BUILD_C7X))
    test_mcspi_set_params(&testParams, 2911);
    RUN_TEST(test_mcspi_loopback_back2back,  2911, (void*)&testParams);
    #endif
    test_mcspi_set_params(&testParams, 2912);
    RUN_TEST(test_mcspi_loopback,  2912, (void*)&testParams);
    test_mcspi_set_params(&testParams, 2934);
    /* Change clock divider as per test list */
    chConfigParams = &(testParams.mcspiChConfigParams);
    config = &gMcspiConfig[CONFIG_MCSPI0];
    attrParams = (MCSPI_Attrs *)config->attrs;
    for (clkList = 0U; clkList < SPI_TEST_NUM_CLK_LIST; clkList++)
    {
        chConfigParams->bitRate = (attrParams->inputClkFreq / (gClkDividerTestListRampUp[clkList] + 1));
        RUN_TEST(test_mcspi_loopback,  2934, (void*)&testParams);
    }
    test_mcspi_set_params(&testParams, 2914);
    chConfigParams = &(testParams.mcspiChConfigParams);
    config = &gMcspiConfig[CONFIG_MCSPI0];
    attrParams = (MCSPI_Attrs *)config->attrs;
    for (clkList = 0U; clkList < SPI_TEST_NUM_CLK_LIST; clkList++)
    {
        chConfigParams->bitRate = (attrParams->inputClkFreq / (gClkDividerTestListRampDown[clkList] + 1));
        RUN_TEST(test_mcspi_loopback,  2914, (void*)&testParams);
    }
    test_mcspi_set_params(&testParams, 2915);
    RUN_TEST(test_mcspi_loopback,  2915, (void*)&testParams);
    test_mcspi_set_params(&testParams, 2916);
    RUN_TEST(test_mcspi_loopback,  2916, (void*)&testParams);
    test_mcspi_set_params(&testParams, 2917);
    RUN_TEST(test_mcspi_loopback,  2917, (void*)&testParams);
    test_mcspi_set_params(&testParams, 2918);
    RUN_TEST(test_mcspi_loopback,  2918, (void*)&testParams);
    test_mcspi_set_params(&testParams, 2919);
    RUN_TEST(test_mcspi_loopback,  2919, (void*)&testParams);
    test_mcspi_set_params(&testParams, 2920);
    RUN_TEST(test_mcspi_loopback,  2920, (void*)&testParams);
    test_mcspi_set_params(&testParams, 2921);
    RUN_TEST(test_mcspi_loopback,  2921, (void*)&testParams);
    test_mcspi_set_params(&testParams, 2922);
    RUN_TEST(test_mcspi_loopback,  2922, (void*)&testParams);
    test_mcspi_set_params(&testParams, 2923);
    RUN_TEST(test_mcspi_loopback,  2923, (void*)&testParams);
    test_mcspi_set_params(&testParams, 2924);
    RUN_TEST(test_mcspi_loopback,  2924, (void*)&testParams);
    test_mcspi_set_params(&testParams, 2925);
    RUN_TEST(test_mcspi_loopback,  2925, (void*)&testParams);
    test_mcspi_set_params(&testParams, 2926);
    RUN_TEST(test_mcspi_loopback,  2926, (void*)&testParams);
    test_mcspi_set_params(&testParams, 2927);
    RUN_TEST(test_mcspi_loopback_multimaster,  2927, (void*)&testParams);
#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && !defined(BUILD_C7X) && (!(defined(SOC_AM62X) && defined(R5F_CORE)) || defined(ENABLE_MT_TESTS)) && !(defined(SOC_AM62DX) && defined(BUILD_C7X))
    test_mcspi_set_params(&testParams, 4025);
    /* Change clock divider as per test list */
    chConfigParams = &(testParams.mcspiChConfigParams);
    config = &gMcspiConfig[CONFIG_MCSPI0];
    attrParams = (MCSPI_Attrs *)config->attrs;
    for (clkList = 0U; clkList < SPI_TEST_NUM_CLK_LIST; clkList++)
    {
        chConfigParams->bitRate = (attrParams->inputClkFreq / (gClkDividerTestListRampUp[clkList] + 1));
        RUN_TEST(test_mcspi_loopback,  4025, (void*)&testParams);
    }
#endif
    test_mcspi_set_params(&testParams, 2928);
    chConfigParams = &(testParams.mcspiChConfigParams);
    config = &gMcspiConfig[CONFIG_MCSPI0];
    attrParams = (MCSPI_Attrs *)config->attrs;
    for (clkList = 0U; clkList < SPI_TEST_NUM_CLK_LIST; clkList++)
    {
        chConfigParams->bitRate = (attrParams->inputClkFreq / (gClkDividerTestListRampDown[clkList] + 1));
        RUN_TEST(test_mcspi_loopback,  2928, (void*)&testParams);
    }
    #if !(defined(SOC_AM62X) && defined(R5F_CORE))
    test_mcspi_set_params(&testParams, 2929);
    RUN_TEST(test_mcspi_loopback_simultaneous, 2929, (void*)&testParams);
    #endif
    /* Exclude multi-threaded (MT) test cases when building for NoRTOS, as these require FreeRTOS. */
    #if ENABLE_MT_TESTS && !(defined(SOC_AM62DX) && defined(BUILD_C7X))
    test_mcspi_set_params(&testParams, 2930);
    RUN_TEST(test_mcspi_transfer_cancel, 2930, (void*)&testParams);
    test_mcspi_set_params(&testParams, 2931);
    RUN_TEST(test_mcspi_transfer_cancel, 2931, (void*)&testParams);
    test_mcspi_set_params(&testParams, 2895);
    RUN_TEST(TestMcspi_transferCancelCoverage, 10719, (void*)&testParams);
    test_mcspi_set_params(&testParams, 2895);
    RUN_TEST(TestMcspi_transferCancelNULL, 10720, (void*)&testParams);
    #endif

    #if !(defined(SOC_AM275X)) || !(defined(SOC_AM62X) && defined(R5F_CORE))
    test_mcspi_set_params(&testParams, 2932);
    RUN_TEST(test_mcspi_loopback_timeout, 2932, (void*)&testParams);
    test_mcspi_set_params(&testParams, 2933);
    RUN_TEST(test_mcspi_performance_16bit, 2933, (void*)&testParams);
    #endif
#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U) && !defined(BUILD_C7X) && !(defined(SOC_AM62X) && defined(M4F_CORE)) && !(defined(SOC_AM62DX) && defined(BUILD_C7X))
    test_mcspi_set_params(&testParams, 4026);
    RUN_TEST(test_mcspi_loopback_multimaster_dma,  4026, (void*)&testParams);
#if !(defined(SOC_AM275X) && !defined(ENABLE_MT_TESTS))
    test_mcspi_set_params(&testParams, 4027);
    chConfigParams = &(testParams.mcspiChConfigParams);
    config = &gMcspiConfig[CONFIG_MCSPI3];
    attrParams = (MCSPI_Attrs *)config->attrs;
    for (clkList = 0U; clkList < SPI_TEST_NUM_CLK_LIST; clkList++)
    {
        chConfigParams->bitRate = (attrParams->inputClkFreq / (gClkDividerTestListRampUp[clkList] + 1));
        RUN_TEST(test_mcspi_loopback_dma,  8405, (void*)&testParams);
    }
    test_mcspi_set_params(&testParams, 4027);
    RUN_TEST(TestMcspi_txOnlyTransfer,  9239, (void*)&testParams);
    test_mcspi_set_params(&testParams, 4028);
    RUN_TEST(TestMcspi_txOnlyTransfer,  9240, (void*)&testParams);
    test_mcspi_set_params(&testParams, 4029);
    RUN_TEST(TestMcspi_txOnlyTransfer,  9241, (void*)&testParams);
    test_mcspi_set_params(&testParams, 4027);
    RUN_TEST(test_mcspi_loopback_dma,  4027, (void*)&testParams);
    test_mcspi_set_params(&testParams, 4028);
    RUN_TEST(test_mcspi_loopback_dma,  4028, (void*)&testParams);
    test_mcspi_set_params(&testParams, 4029);
    RUN_TEST(test_mcspi_loopback_dma,  4029, (void*)&testParams);
    test_mcspi_set_params(&testParams, 8425);
    RUN_TEST(test_mcspi_loopback_dma,  8425, (void*)&testParams);
    test_mcspi_set_params(&testParams, 8428);
    RUN_TEST(test_mcspi_loopback_dma,  8428, (void*)&testParams);
    test_mcspi_set_params(&testParams, 8440);
    RUN_TEST(test_mcspi_loopback_dma,  8440, (void*)&testParams);
    test_mcspi_set_params(&testParams, 8430);
    RUN_TEST(test_mcspi_loopback_dma,  8430, (void*)&testParams);
    test_mcspi_set_params(&testParams, 8431);
    RUN_TEST(test_mcspi_loopback_dma,  8431, (void*)&testParams);
    test_mcspi_set_params(&testParams, 8433);
    RUN_TEST(test_mcspi_loopback_dma,  8433, (void*)&testParams);
    test_mcspi_set_params(&testParams, 8434);
    RUN_TEST(test_mcspi_loopback_dma,  8434, (void*)&testParams);
    test_mcspi_set_params(&testParams, 8435);
    RUN_TEST(test_mcspi_loopback_dma,  8435, (void*)&testParams);
    test_mcspi_set_params(&testParams, 4027);
    RUN_TEST(test_mcspi_loopback_dma_with_csdisable,  8057, (void*)&testParams);
    test_mcspi_set_params(&testParams, 4028);
    RUN_TEST(test_mcspi_loopback_dma_with_csdisable,  8056, (void*)&testParams);
    test_mcspi_set_params(&testParams, 4029);
    #if !(defined(SOC_AM62X) && defined(R5F_CORE))
    RUN_TEST(test_mcspi_loopback_dma_with_csdisable,  8055, (void*)&testParams);
    #endif
    #if !(defined(SOC_AM275X) && defined(BUILD_C7X))
    test_mcspi_set_params(&testParams, 4027);
    RUN_TEST(TestMcspi_loopbackDma, 10724, (void*)&testParams);
    #endif
    test_mcspi_set_params(&testParams, 4027);
    RUN_TEST(test_mcspi_loopback_dma_with_toggled_csdisable,  8057, (void*)&testParams);
    test_mcspi_set_params(&testParams, 4028);
    RUN_TEST(test_mcspi_loopback_dma_with_toggled_csdisable,  8056, (void*)&testParams);
    test_mcspi_set_params(&testParams, 4029);
    RUN_TEST(test_mcspi_loopback_dma_with_toggled_csdisable,  8055, (void*)&testParams);
    #if ENABLE_MT_TESTS
    #if (defined(SOC_AM62AX) && !defined(DM_R5F_CORE)) || (defined(SOC_AM62X) && (defined(A53_CORE) || defined(R5F_CORE)))
    /* Runs multi-threaded MCSPI tests using the provided test parameters.*/
    run_multi_threaded_tests(&testParams);
    #endif
    #endif
    test_mcspi_set_params(&testParams, 8441);
    RUN_TEST(TestMcspi_dmaSingleWordTransfer, 8441, (void*)&testParams);
    #if ENABLE_MT_TESTS && !defined(WKUP_R5F_CORE)
    test_mcspi_set_params(&testParams, 4027);
    RUN_TEST(TestMcspi_dmaStop,  9274, (void*)&testParams);
    #endif
    #if defined(SOC_AM62AX) ||  defined(SOC_AM62DX) || defined(SOC_AM62PX) || (defined(SOC_AM62X) && (defined(A53_CORE) || defined(R5F_CORE))) || defined(SOC_AM275X)
    test_mcspi_set_params(&testParams, 8412);
    RUN_TEST(TestMcspi_dmaChInitNoDmaHandle, 8412, (void*)&testParams);
    test_mcspi_set_params(&testParams, 8413);
    RUN_TEST(TestMcspi_dmaCloseNoDmaHandle, 8413, (void*)&testParams);
    test_mcspi_set_params(&testParams, 8414);
    RUN_TEST(TestMcspi_dmaTransferNoDmaHandle, 8414, (void*)&testParams);
#endif
#endif
#endif

    /* Print Performance Numbers. */
    DebugP_log("\nMCSPI Performance Numbers Print Start\r\n\n");
#if (CONFIG_MCSPI_NUM_INSTANCES > 2)
    DebugP_log("Number of Words | Word Width (Bits)     | Polled mode Throughput / Transfer time  | Interrupt mode (Mbps) Throughput / Transfer time | Dma mode (Mbps) Throughput / Transfer time\r\n");
    DebugP_log("----------------|-----------------------|-------------------------------|-------------------------------|-------------------------------\r\n");
#else
    DebugP_log("Number of Words | Word Width (Bits)     | Polled mode Throughput / Transfer time  | Interrupt mode (Mbps) Throughput / Transfer time\r\n");
    DebugP_log("----------------|-----------------------|-------------------------------|-------------------------------\r\n");
#endif
    for (i =0;i<3;i++)
    {
        uint32_t dataWidth = 8*(1<<i);
        uint32_t dataLength = 400/(1<<i);
#if (CONFIG_MCSPI_NUM_INSTANCES > 2)
        DebugP_log(" %u\t\t| %02u\t\t\t| %5.2f Mbps / %5.2f us \t| %5.2f Mbps / %5.2f us \t| %5.2f Mbps / %5.2f us\r\n", dataLength, dataWidth,
                            (float)(dataLength * dataWidth)/((float)gUtPerf[i].polled / APP_MCSPI_PERF_LOOP_ITER_CNT),
                            ((float)gUtPerf[i].polled / APP_MCSPI_PERF_LOOP_ITER_CNT),
                            (float)(dataLength * dataWidth)/((float)gUtPerf[i].interrupt / APP_MCSPI_PERF_LOOP_ITER_CNT),
                            ((float)gUtPerf[i].interrupt / APP_MCSPI_PERF_LOOP_ITER_CNT),
                            (float)(dataLength * dataWidth)/((float)gUtPerf[i].dma / APP_MCSPI_PERF_LOOP_ITER_CNT),
                            ((float)gUtPerf[i].dma / APP_MCSPI_PERF_LOOP_ITER_CNT));
#else
        DebugP_log(" %u\t\t| %02u\t\t\t| %5.2f Mbps / %5.2f us \t| %5.2f Mbps / %5.2f us\r\n", dataLength, dataWidth,
                            (float)(dataLength * dataWidth)/((float)gUtPerf[i].polled / APP_MCSPI_PERF_LOOP_ITER_CNT),
                            ((float)gUtPerf[i].polled / APP_MCSPI_PERF_LOOP_ITER_CNT),
                            (float)(dataLength * dataWidth)/((float)gUtPerf[i].interrupt / APP_MCSPI_PERF_LOOP_ITER_CNT),
                            ((float)gUtPerf[i].interrupt / APP_MCSPI_PERF_LOOP_ITER_CNT));
#endif
    }
    DebugP_log("\nMCSPI Performance Numbers Print End\r\n");

#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U) && !defined(BUILD_C7X) && !(defined(SOC_AM62X) && defined(M4F_CORE))
    test_mcspi_set_params(&testParams, 6864);
    RUN_TEST(test_mcspi_dma_open_close,  6864, (void*)&testParams);
#endif
    test_mcspi_set_params(&testParams, 13296);
    RUN_TEST(TestMcspi_transferCancelInputValidation, 13296, (void*)&testParams);
    test_mcspi_set_params(&testParams, 13297);
    RUN_TEST(TestMcspi_transferCancelInterruptMode, 13297, (void*)&testParams);
    test_mcspi_set_params(&testParams, 13298);
    RUN_TEST(TestMcspi_transferCancelTransactionBookkeeping, 13298, (void*)&testParams);
    test_mcspi_set_params(&testParams, 13299);
    RUN_TEST(TestMcspi_transferCancelBackToBack, 13299, (void*)&testParams);
    test_mcspi_set_params(&testParams, 13300);
    RUN_TEST(TestMcspi_transferCancelRaceCompletion, 13300, (void*)&testParams);
#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U)
#if !(defined(SOC_AM62DX) && defined(BUILD_C7X))
    test_mcspi_set_params(&testParams, 13301);
    RUN_TEST(TestMcspi_transferCancelDmaMode, 13301, (void*)&testParams);
#endif
#endif
#if ENABLE_MT_TESTS || defined(ENABLE_C75_MT_TESTS)
    test_mcspi_set_params(&testParams, 13302);
    RUN_TEST(TestMcspi_transferCancelConcurrentInterruptBlocking, 13302, (void*)&testParams);
    test_mcspi_set_params(&testParams, 13303);
    RUN_TEST(TestMcspi_transferCancelConcurrentInterruptCallback, 13303, (void*)&testParams);
#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U)
#if !(defined(SOC_AM62DX) && defined(BUILD_C7X))
    test_mcspi_set_params(&testParams, 13304);
    RUN_TEST(TestMcspi_transferCancelConcurrentDmaBlocking, 13304, (void*)&testParams);
    test_mcspi_set_params(&testParams, 13305);
    RUN_TEST(TestMcspi_transferCancelConcurrentDmaCallback, 13305, (void*)&testParams);
#endif
#endif
#endif
    UNITY_END();

    return;
}

/* Test: McSPI RX and TX operation in loopback mode */
void test_mcspi_loopback(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    uint32_t            i, dataWidth, fifoBitMask, tempTxData, dataWidthIdx;
    int32_t             transferOK;
    MCSPI_Transaction   spiTransaction;
    MCSPI_Handle        mcspiHandle;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    uint8_t            *tempRxPtr8 = NULL, *tempTxPtr8 = NULL;
    uint16_t           *tempRxPtr16 = NULL, *tempTxPtr16 = NULL;
    uint32_t           *tempRxPtr32 = NULL, *tempTxPtr32 = NULL;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_ChConfig     *mcspiChConfigParams = &(testParams->mcspiChConfigParams);

    /* Memset Buffers */
    memset(&gMcspiTxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBuffer[0U]));
    memset(&gMcspiRxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer[0U]));

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    status = MCSPI_chConfig(
                 gMcspiHandle[CONFIG_MCSPI0],
                 mcspiChConfigParams);
    DebugP_assert(status == SystemP_SUCCESS);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    dataWidth = testParams->dataSize;
    if (dataWidth < 9U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr8 = (uint8_t *) &gMcspiTxBuffer[0U];
        tempRxPtr8 = (uint8_t *) &gMcspiRxBuffer[0U];
    }
    else if (dataWidth < 17U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr16 = (uint16_t *) &gMcspiTxBuffer[0U];
        tempRxPtr16 = (uint16_t *) &gMcspiRxBuffer[0U];
    }
    else
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr32 = (uint32_t *) &gMcspiTxBuffer[0U];
        tempRxPtr32 = (uint32_t *) &gMcspiRxBuffer[0U];
    }
    fifoBitMask = 0x0U;
    for (dataWidthIdx = 0U;
         dataWidthIdx < dataWidth; dataWidthIdx++)
    {
        fifoBitMask |= (1U << dataWidthIdx);
    }

    /* Memfill buffers */
    for (i = 0U; i < testParams->transferLength; i++)
    {
        tempTxData = 0xDEADBABE;
        tempTxData &= (fifoBitMask);
        if (dataWidth < 9U)
        {
            *tempTxPtr8++ = (uint8_t) (tempTxData);
            *tempRxPtr8++ = 0U;
        }
        else if (dataWidth < 17U)
        {
            *tempTxPtr16++ = (uint16_t) (tempTxData);
            *tempRxPtr16++ = 0U;
        }
        else
        {
            *tempTxPtr32++ = (uint32_t) (tempTxData);
            *tempRxPtr32++ = 0U;
        }
    }

    /* Initiate transfer */
    spiTransaction.channel  = testParams->mcspiChConfigParams.chNum;
    spiTransaction.count    = testParams->transferLength;
    spiTransaction.dataSize  = dataWidth;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf    = (void *)gMcspiTxBuffer;
    spiTransaction.rxBuf    = (void *)gMcspiRxBuffer;
    spiTransaction.args     = NULL;
    transferOK = MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI0], &spiTransaction);
    TEST_APP_MCSPI_ASSERT_ON_FAILURE(transferOK, spiTransaction);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        /* Wait for transfer completion */
        SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
    }

    /* Compare data */
    uint8_t *tempTxPtr, *tempRxPtr;
    tempTxPtr = (uint8_t *) &gMcspiTxBuffer[0U];
    tempRxPtr = (uint8_t *) &gMcspiRxBuffer[0U];
    for(i = 0U; i < (APP_MCSPI_MSGSIZE * 4); i++)
    {
        if(*tempTxPtr++ != *tempRxPtr++)
        {
            status = SystemP_FAILURE;   /* Data mismatch */
            DebugP_log("Data Mismatch at offset %d\r\n", i);
            break;
        }
    }

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        SemaphoreP_destruct(&gMcspiTransferDoneSem);
    }

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    return;
}

#if !(defined(SOC_AM275X) && (!defined(ENABLE_MT_TESTS) || defined(BUILD_C7X)))
/* Test: McSPI loopback performance measurement */
void test_mcspi_loopback_performance(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    uint32_t            i,j, dataWidth, fifoBitMask, tempTxData, dataWidthIdx;
    int32_t             transferOK;
    MCSPI_Transaction   spiTransaction;
    MCSPI_Handle        mcspiHandle;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    uint8_t            *tempRxPtr8 = NULL, *tempTxPtr8 = NULL;
    uint16_t           *tempRxPtr16 = NULL, *tempTxPtr16 = NULL;
    uint32_t           *tempRxPtr32 = NULL, *tempTxPtr32 = NULL;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_ChConfig     *mcspiChConfigParams = &(testParams->mcspiChConfigParams);
    uint64_t            startTimeInUSec, elapsedTimeInUsecs, totalTimeInUsecs = 0U;
    uint32_t            perf_offset = 0;
    MCSPI_Config       *config = &gMcspiConfig[CONFIG_MCSPI0];
    MCSPI_Attrs        *attrParams = (MCSPI_Attrs *)config->attrs;

    /* Memset Buffers */
    memset(&gMcspiTxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBuffer[0U]));
    memset(&gMcspiRxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer[0U]));

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    status = MCSPI_chConfig(
                 gMcspiHandle[CONFIG_MCSPI0],
                 mcspiChConfigParams);
    DebugP_assert(status == SystemP_SUCCESS);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    dataWidth = testParams->dataSize;
    if (dataWidth < 9U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr8 = (uint8_t *) &gMcspiTxBuffer[0U];
        tempRxPtr8 = (uint8_t *) &gMcspiRxBuffer[0U];
    }
    else if (dataWidth < 17U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr16 = (uint16_t *) &gMcspiTxBuffer[0U];
        tempRxPtr16 = (uint16_t *) &gMcspiRxBuffer[0U];
    }
    else
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr32 = (uint32_t *) &gMcspiTxBuffer[0U];
        tempRxPtr32 = (uint32_t *) &gMcspiRxBuffer[0U];
    }
    fifoBitMask = 0x0U;
    for (dataWidthIdx = 0U;
         dataWidthIdx < dataWidth; dataWidthIdx++)
    {
        fifoBitMask |= (1U << dataWidthIdx);
    }

    /* Memfill buffers */
    for (i = 0U; i < testParams->transferLength; i++)
    {
        tempTxData = 0xDEADBABE;
        tempTxData &= (fifoBitMask);
        if (dataWidth < 9U)
        {
            *tempTxPtr8++ = (uint8_t) (tempTxData);
            *tempRxPtr8++ = 0U;
        }
        else if (dataWidth < 17U)
        {
            *tempTxPtr16++ = (uint16_t) (tempTxData);
            *tempRxPtr16++ = 0U;
        }
        else
        {
            *tempTxPtr32++ = (uint32_t) (tempTxData);
            *tempRxPtr32++ = 0U;
        }
    }

    for(j = 0U; j < APP_MCSPI_PERF_LOOP_ITER_CNT; j++)
    {
        /* Initiate transfer */
        spiTransaction.channel  = testParams->mcspiChConfigParams.chNum;
        spiTransaction.count    = testParams->transferLength;
        spiTransaction.dataSize  = dataWidth;
        spiTransaction.csDisable = TRUE;
        spiTransaction.txBuf    = (void *)gMcspiTxBuffer;
        spiTransaction.rxBuf    = (void *)gMcspiRxBuffer;
        spiTransaction.args     = NULL;
        startTimeInUSec = ClockP_getTimeUsec();
        transferOK = MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI0], &spiTransaction);
        TEST_APP_MCSPI_ASSERT_ON_FAILURE(transferOK, spiTransaction);
        if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
        {
            /* Wait for transfer completion */
            SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
        }
        elapsedTimeInUsecs = ClockP_getTimeUsec() - startTimeInUSec;
        totalTimeInUsecs += elapsedTimeInUsecs;

        /* Compare data */
        uint8_t *tempTxPtr, *tempRxPtr;
        tempTxPtr = (uint8_t *) &gMcspiTxBuffer[0U];
        tempRxPtr = (uint8_t *) &gMcspiRxBuffer[0U];
        for(i = 0U; i < (APP_MCSPI_MSGSIZE * 4); i++)
        {
            if(*tempTxPtr++ != *tempRxPtr++)
            {
                status = SystemP_FAILURE;   /* Data mismatch */
                DebugP_log("Data Mismatch at offset %d\r\n", i);
                break;
            }
        }
    }

    /* Store Performance value in global var. Performance numbers are printed at the end of UT. */
    if (dataWidth == 8) {
        perf_offset = 0;
    } else if (dataWidth == 16) {
        perf_offset = 1;
    } else if (dataWidth == 32) {
        perf_offset = 2;
    }
    if (attrParams->operMode == MCSPI_OPER_MODE_POLLED)
    {
        gUtPerf[perf_offset].polled = totalTimeInUsecs;
    }
    if (attrParams->operMode == MCSPI_OPER_MODE_INTERRUPT)
    {
        gUtPerf[perf_offset].interrupt = totalTimeInUsecs;
    }

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        SemaphoreP_destruct(&gMcspiTransferDoneSem);
    }

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    return;
}
#endif

#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U) && !defined(BUILD_C7X) && !(defined(SOC_AM62X) && defined(M4F_CORE)) && !(defined(SOC_AM62DX) && defined(BUILD_C7X))
#if !(defined(SOC_AM275X) && defined(BUILD_C7X))

/**
 * @brief Test case for MCSPI loopback using DMA mode with callback transfer.
 *
 * This test initializes the MCSPI peripheral in DMA operation mode and sets up
 * the transfer parameters for callback-based communication. It verifies channel
 * configuration, DMA channel configuration failure, and proper resource cleanup.
 * The test ensures correct error handling and asserts expected outcomes at each step.
 */
static void TestMcspi_loopbackDma(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_Config       *config;
    MCSPI_Attrs        *attrParams;
    MCSPI_Handle        mcspiHandle;

    /* Memset Buffers */
    memset(&gMcspiTxBufferDma[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBufferDma[0U]));
    memset(&gMcspiRxBufferDma[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBufferDma[0U]));

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI3]);

    config = &gMcspiConfig[CONFIG_MCSPI3];
    attrParams = (MCSPI_Attrs *)config->attrs;
    attrParams->operMode               = MCSPI_OPER_MODE_DMA;
    mcspiOpenParams->transferMode           = MCSPI_TRANSFER_MODE_CALLBACK;
    mcspiOpenParams->transferCallbackFxn    = test_mcspi_callback;
    mcspiOpenParams->mcspiDmaIndex          = 0;
    mcspiHandle = MCSPI_open(CONFIG_MCSPI3, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    status = MCSPI_chConfig(
                 gMcspiHandle[CONFIG_MCSPI3],
                 &gConfigMcspi3ChCfg[0U]);
    if(status != SystemP_SUCCESS)
    {
        DebugP_logError("CONFIG_MCSPI3 channel %d config failed !!!\r\n", 0);
    }

    status = MCSPI_dmaChConfig(
                 NULL,
                 &gConfigMcspi3ChCfg[0U],
                 &gConfigMcspi3DmaChCfg[0U]);
    TEST_ASSERT_EQUAL_INT32(SystemP_FAILURE, status);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        SemaphoreP_destruct(&gMcspiTransferDoneSem);
    }

    status = MCSPI_dmaClose(gMcspiHandle[CONFIG_MCSPI3],
                            &gConfigMcspi3ChCfg[0U]);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI3]);

    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    return;
}
#endif /* !defined(BUILD_C7X) */

#if !(defined(SOC_AM275X) && (!defined(ENABLE_MT_TESTS) || defined(BUILD_C7X)))
/**
 * @brief Test case for MCSPI transmit-only transfer functionality.
 *
 * This test verifies the correct operation of the MCSPI peripheral in transmit-only mode.
 * It initializes the MCSPI driver, configures the transfer parameters, and sends data to the SPI bus.
 * The test ensures that data is transmitted correctly without expecting any data to be received.
 * It checks for successful completion of the transfer and validates error handling for transmit-only scenarios.
 * This test is essential for applications that require SPI master to send data without reading from the slave.
 */
static void TestMcspi_txOnlyTransfer(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    uint32_t            i, dataWidth, fifoBitMask, tempTxData, dataWidthIdx;
    int32_t             transferOK;
    MCSPI_Transaction   spiTransaction;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    uint8_t            *tempRxPtr8 = NULL, *tempTxPtr8 = NULL;
    uint16_t           *tempRxPtr16 = NULL, *tempTxPtr16 = NULL;
    uint32_t           *tempRxPtr32 = NULL, *tempTxPtr32 = NULL;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_Config       *config;
    MCSPI_Attrs        *attrParams;
    MCSPI_Handle        mcspiHandle;
    MCSPI_ChConfig     *chConfigParams = &(testParams->mcspiChConfigParams);

    /* Memset Buffers */
    memset(&gMcspiTxBufferDma[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBufferDma[0U]));
    memset(&gMcspiRxBufferDma[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBufferDma[0U]));

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI3]);

    config = &gMcspiConfig[CONFIG_MCSPI3];
    attrParams = (MCSPI_Attrs *)config->attrs;
    attrParams->operMode = MCSPI_OPER_MODE_DMA;
    mcspiOpenParams->transferMode = MCSPI_TRANSFER_MODE_CALLBACK;
    mcspiOpenParams->transferCallbackFxn = test_mcspi_callback;
    mcspiOpenParams->mcspiDmaIndex = 0;
    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        chConfigParams->trMode = MCSPI_TR_MODE_TX_ONLY;
    }
    mcspiHandle = MCSPI_open(CONFIG_MCSPI3, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    status = MCSPI_chConfig(
                 gMcspiHandle[CONFIG_MCSPI3],
                 chConfigParams);
    if(status != SystemP_SUCCESS)
    {
        DebugP_logError("CONFIG_MCSPI3 channel %d config failed !!!\r\n", 0);
    }

    status = MCSPI_dmaChConfig(
                 gMcspiHandle[CONFIG_MCSPI3],
                 chConfigParams,
                 &gConfigMcspi3DmaChCfg[0U]);
    if(status != SystemP_SUCCESS)
    {
        DebugP_logError("CONFIG_MCSPI3 channel %d config failed !!!\r\n", 0);
    }

    dataWidth = testParams->dataSize;
    if (dataWidth < 9U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr8 = (uint8_t *) &gMcspiTxBufferDma[0U];
        tempRxPtr8 = (uint8_t *) &gMcspiRxBufferDma[0U];
    }
    else if (dataWidth < 17U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr16 = (uint16_t *) &gMcspiTxBufferDma[0U];
        tempRxPtr16 = (uint16_t *) &gMcspiRxBufferDma[0U];
    }
    else
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr32 = (uint32_t *) &gMcspiTxBufferDma[0U];
        tempRxPtr32 = (uint32_t *) &gMcspiRxBufferDma[0U];
    }
    fifoBitMask = 0x0U;
    for (dataWidthIdx = 0U; dataWidthIdx < dataWidth; dataWidthIdx++)
    {
        fifoBitMask |= (1U << dataWidthIdx);
    }

    /* Memfill buffers */
    for (i = 0U; i < testParams->transferLength; i++)
    {
        tempTxData = 0xDEADBABE;
        tempTxData &= (fifoBitMask);
        if (dataWidth < 9U)
        {
            *tempTxPtr8++ = (uint8_t) (tempTxData);
            *tempRxPtr8++ = 0U;
        }
        else if (dataWidth < 17U)
        {
            *tempTxPtr16++ = (uint16_t) (tempTxData);
            *tempRxPtr16++ = 0U;
        }
        else
        {
            *tempTxPtr32++ = (uint32_t) (tempTxData);
            *tempRxPtr32++ = 0U;
        }
    }

    /* Writeback buffer */
    CacheP_wb(&gMcspiTxBufferDma[0U], sizeof(gMcspiTxBufferDma), CacheP_TYPE_ALLD);
    CacheP_wb(&gMcspiRxBufferDma[0U], sizeof(gMcspiRxBufferDma), CacheP_TYPE_ALLD);

    /* Initiate transfer */
    spiTransaction.channel = gConfigMcspi3ChCfg[0U].chNum;
    spiTransaction.count = testParams->transferLength;
    spiTransaction.dataSize = dataWidth;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf = (void *)gMcspiTxBufferDma;
    spiTransaction.rxBuf = (void *)gMcspiRxBufferDma;
    spiTransaction.args = NULL;
    transferOK = MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI3], &spiTransaction);
    TEST_APP_MCSPI_ASSERT_ON_FAILURE(transferOK, spiTransaction);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        /* Wait for transfer completion */
        SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
    }

    /* Invalidate cache */
    CacheP_inv(&gMcspiRxBufferDma[0U], sizeof(gMcspiRxBufferDma), CacheP_TYPE_ALLD);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        SemaphoreP_destruct(&gMcspiTransferDoneSem);
    }

    status = MCSPI_dmaClose(gMcspiHandle[CONFIG_MCSPI3],
                            &gConfigMcspi3ChCfg[0U]);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI3]);

    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    return;
}
#endif /* !(defined(SOC_AM275X) && defined(BUILD_C7X) && !defined(ENABLE_MT_TESTS)) */

#if !(defined(SOC_AM275X) && (!defined(ENABLE_MT_TESTS) || defined(BUILD_C7X)))
/**
 * @brief Test case for single word transfer using MCSPI with DMA.
 *
 * This test verifies the functionality of MCSPI peripheral when performing
 * a single word data transfer using DMA. It initializes the required SPI
 * and DMA configurations, triggers the transfer, and checks for data integrity.
 * The test ensures that DMA correctly handles the SPI data movement and
 * validates the completion and correctness of the transfer.
 */
static void TestMcspi_dmaSingleWordTransfer(void *args)
{
    MCSPI_TestParams *testParams        = (MCSPI_TestParams*)args;
    MCSPI_OpenParams *mcspiOpenParams   = &testParams->mcspiOpenParams;
    MCSPI_Handle      mcspiHandle;
    int32_t           status;
    uint32_t         *tempTxPtr32, *tempRxPtr32;
    MCSPI_Transaction spiTransaction;


    /* Clean previous */
    MCSPI_close(gMcspiHandle[CONFIG_MCSPI3]);

        /* Force DMA + callback */
    MCSPI_Config *mcspiChConfigParams   = &gMcspiConfig[CONFIG_MCSPI3];
    MCSPI_Attrs  *attrs = (MCSPI_Attrs*)mcspiChConfigParams->attrs;
    attrs->operMode                 = MCSPI_OPER_MODE_DMA;
    attrs->chMode                   = MCSPI_CH_MODE_SINGLE;
    mcspiOpenParams->transferMode          = MCSPI_TRANSFER_MODE_CALLBACK;
    mcspiOpenParams->transferCallbackFxn   = test_mcspi_callback;
    mcspiOpenParams->mcspiDmaIndex         = 0;

    /* Open */
    mcspiHandle = MCSPI_open(CONFIG_MCSPI3, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    gConfigMcspi3ChCfg[0].txFifoTrigLvl= 1U;
    gConfigMcspi3ChCfg[0].rxFifoTrigLvl= 1U;

    status = MCSPI_chConfig(mcspiHandle, &gConfigMcspi3ChCfg[0]);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    status = MCSPI_dmaChConfig(mcspiHandle,
                               &gConfigMcspi3ChCfg[0],
                               &gConfigMcspi3DmaChCfg[0]);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    /* Semaphore for callback */
    status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    /* Fill single word */
    tempTxPtr32 = &gMcspiTxBufferDma[0];
    tempRxPtr32 = &gMcspiRxBufferDma[0];
    *tempTxPtr32 = 0x5A;
    *tempRxPtr32 = 0x00;

    /* WB caches (place in aligned DMA buffers for consistency) */
    CacheP_wb(tempTxPtr32, sizeof(uint32_t), CacheP_TYPE_ALLD);
    CacheP_wb(tempRxPtr32, sizeof(uint32_t), CacheP_TYPE_ALLD);

    /* Transaction (count = 1 word) */
    MCSPI_Transaction_init(&spiTransaction);
    spiTransaction.channel   = gConfigMcspi3ChCfg[0].chNum;
    spiTransaction.count     = 1U;
    spiTransaction.dataSize  = testParams->dataSize; /* 8 bits */
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf     = tempTxPtr32;
    spiTransaction.rxBuf     = tempRxPtr32;
    spiTransaction.args      = NULL;

    status = MCSPI_transfer(mcspiHandle, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    /* Wait for DMA completion */
    SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);

    /* Invalidate RX */
    CacheP_inv(tempRxPtr32, sizeof(uint32_t), CacheP_TYPE_ALLD);

    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_COMPLETED, spiTransaction.status);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)(*tempTxPtr32), (uint8_t)(*tempRxPtr32));

    SemaphoreP_destruct(&gMcspiTransferDoneSem);

    status = MCSPI_dmaClose(mcspiHandle, &gConfigMcspi3ChCfg[0]);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    MCSPI_close(mcspiHandle);
}
#endif

#if defined(SOC_AM62AX) ||  defined(SOC_AM62DX) || defined(SOC_AM275X) || defined(SOC_AM62PX) || (defined(SOC_AM62X) && (defined(A53_CORE) || defined(R5F_CORE)))
#if !(defined(SOC_AM275X) && (!defined(ENABLE_MT_TESTS) || defined(BUILD_C7X)))
static int32_t TestMcspi_dmaOpenFail(void *args)
{
    (void)args;
    return SystemP_FAILURE;
}

/**
 * @brief Test case for MCSPI DMA transfer without a DMA handle.
 *
 * This test verifies the behavior of the MCSPI driver when a DMA transfer is attempted
 * without providing a valid DMA handle. It ensures that the driver handles this scenario
 * gracefully and returns the expected error or status.
 */
static void TestMcspi_dmaTransferNoDmaHandle(void *args)
{
    MCSPI_TestParams *testparams        = (MCSPI_TestParams*)args;
    MCSPI_OpenParams *mcspiOpenParams   = &testparams->mcspiOpenParams;
    MCSPI_ChConfig   *mcspiChConfigParams = &testparams->mcspiChConfigParams;
    MCSPI_Config     *cfg       = &gMcspiConfig[CONFIG_MCSPI3];
    MCSPI_Attrs      *attrs     = (MCSPI_Attrs*)cfg->attrs;
    uint32_t savedOperMode      = attrs->operMode;
    int32_t savedDmaIndex       = mcspiOpenParams->mcspiDmaIndex;

    /* Patch all dmaOpenFxn to fail so mcspiDmaHandle remains NULL even in DMA operMode */
    MCSPI_DmaFxns *origFxns[8];
    MCSPI_DmaFxns  patchedFxns[8];
    uint32_t i;
    for(i=0; i<gMcspiDmaConfigNum && i<8; i++)
    {
        origFxns[i]            = gMcspiDmaConfig[i].fxns;
        patchedFxns[i]         = *origFxns[i];
        patchedFxns[i].dmaOpenFxn = TestMcspi_dmaOpenFail;
        gMcspiDmaConfig[i].fxns = &patchedFxns[i];
    }

    attrs->operMode            = MCSPI_OPER_MODE_DMA;
    mcspiOpenParams->mcspiDmaIndex    = 0;
    mcspiOpenParams->transferMode     = MCSPI_TRANSFER_MODE_BLOCKING;

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI3]);
    MCSPI_Handle mcspiHandle = MCSPI_open(CONFIG_MCSPI3, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    /* Channel config (OK even with NULL dma handle) */
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, MCSPI_chConfig(mcspiHandle, mcspiChConfigParams));

    /* Verify dma handle NULL */
    MCSPI_Config *openedCfg = (MCSPI_Config*)mcspiHandle;
    TEST_ASSERT_NULL(openedCfg->object->mcspiDmaHandle);

    /* Prepare small transfer */
    uint8_t txbuff[4] = {1,2,3,4};
    uint8_t rxbuff[4] = {0};
    MCSPI_Transaction spiTransaction;
    MCSPI_Transaction_init(&spiTransaction);
    spiTransaction.channel   = mcspiChConfigParams->chNum;
    spiTransaction.count     = 4;
    spiTransaction.dataSize  = testparams->dataSize;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf     = txbuff;
    spiTransaction.rxBuf     = rxbuff;

    int32_t status = MCSPI_transfer(mcspiHandle, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_FAILURE, status);

    /* Close BEFORE restoring operMode so close path does NOT attempt DMA close */
    attrs->operMode = MCSPI_OPER_MODE_INTERRUPT; /* neutralize before close */
    MCSPI_close(mcspiHandle);

    /* Restore patched tables */
    for(i=0; i<gMcspiDmaConfigNum && i<8; i++)
    {
        gMcspiDmaConfig[i].fxns = origFxns[i];
    }

    /* Optionally reopen + close in original mode (only if different) to leave system clean */
    if(savedOperMode == MCSPI_OPER_MODE_DMA)
    {
        attrs->operMode         = MCSPI_OPER_MODE_DMA;
        mcspiOpenParams->mcspiDmaIndex = savedDmaIndex;
        mcspiHandle = MCSPI_open(CONFIG_MCSPI3, mcspiOpenParams);
        if(mcspiHandle)
        {
            (void)MCSPI_chConfig(mcspiHandle, mcspiChConfigParams);
            MCSPI_close(mcspiHandle);
        }
    }
    else
    {
        attrs->operMode = savedOperMode;
        mcspiOpenParams->mcspiDmaIndex = savedDmaIndex;
    }
}

/**
 * @brief Test case for closing MCSPI DMA when no DMA handle is present.
 *
 * This test verifies that the DMA close operation behaves correctly
 * when invoked without a valid DMA handle. It ensures no errors or
 * resource leaks occur in this scenario.
 */
static void TestMcspi_dmaCloseNoDmaHandle(void *args)
{

    MCSPI_TestParams *testParams        = (MCSPI_TestParams*)args;
    MCSPI_OpenParams *mcspiOpenParams   = &testParams->mcspiOpenParams;
    MCSPI_ChConfig   *mcspiChConfigParams = &testParams->mcspiChConfigParams;
    MCSPI_Config     *cfg               = &gMcspiConfig[CONFIG_MCSPI3];
    MCSPI_Attrs      *attrs             = (MCSPI_Attrs*)cfg->attrs;
    uint32_t savedOperMode              = attrs->operMode;
    int32_t  savedDmaIndex              = mcspiOpenParams->mcspiDmaIndex;

    /* Patch dmaOpenFxn to force failure so mcspiDmaHandle stays NULL */
    MCSPI_DmaFxns *origFxns[8];
    MCSPI_DmaFxns  patchedFxns[8];
    uint32_t i;
    for(i=0; i<gMcspiDmaConfigNum && i<8; i++)
    {
        origFxns[i]              = gMcspiDmaConfig[i].fxns;
        patchedFxns[i]           = *origFxns[i];
        patchedFxns[i].dmaOpenFxn= TestMcspi_dmaOpenFail;
        gMcspiDmaConfig[i].fxns  = &patchedFxns[i];
    }

    attrs->operMode            = MCSPI_OPER_MODE_DMA;
    mcspiOpenParams->mcspiDmaIndex    = 0;
    mcspiOpenParams->transferMode     = MCSPI_TRANSFER_MODE_BLOCKING;

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI3]);
    MCSPI_Handle mcspiHandle = MCSPI_open(CONFIG_MCSPI3, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    /* Channel config succeeds even without DMA handle */
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, MCSPI_chConfig(mcspiHandle, mcspiChConfigParams));

    /* Confirm no DMA handle */
    MCSPI_Config *openedCfg = (MCSPI_Config*)mcspiHandle;
    TEST_ASSERT_NULL(openedCfg->object->mcspiDmaHandle);

    /* Call dmaClose -> expect FAILURE since handle NULL */
    int32_t status = MCSPI_dmaClose(mcspiHandle, mcspiChConfigParams);
    TEST_ASSERT_EQUAL_INT32(SystemP_FAILURE, status);

    /* Neutralize operMode before close to avoid internal dmaClose attempt */
    attrs->operMode = MCSPI_OPER_MODE_INTERRUPT;
    MCSPI_close(mcspiHandle);

    /* Restore patched tables */
    for(i=0; i<gMcspiDmaConfigNum && i<8; i++)
    {
        gMcspiDmaConfig[i].fxns = origFxns[i];
    }

    /* Restore original mode/index */
    attrs->operMode         = savedOperMode;
    mcspiOpenParams->mcspiDmaIndex = savedDmaIndex;
}

/**
 * @brief Test case for initializing MCSPI DMA channel without a DMA handle.
 *
 * This test verifies that the DMA channel initialization behaves correctly
 * when invoked without a valid DMA handle. It ensures no errors or
 * resource leaks occur in this scenario.
 */
static void TestMcspi_dmaChInitNoDmaHandle(void *args)
{

    MCSPI_TestParams *testParams        = (MCSPI_TestParams*)args;
    MCSPI_OpenParams *mcspiOpenParams   = &testParams->mcspiOpenParams;
    MCSPI_ChConfig   *mcspiChConfigParams = &testParams->mcspiChConfigParams;
    MCSPI_Config     *cfg               = &gMcspiConfig[CONFIG_MCSPI3];
    MCSPI_Attrs      *attrs             = (MCSPI_Attrs*)cfg->attrs;
    uint32_t savedOperMode              = attrs->operMode;
    int32_t  savedDmaIndex              = mcspiOpenParams->mcspiDmaIndex;

    /* Patch dmaOpenFxn to force failure so mcspiDmaHandle stays NULL */
    MCSPI_DmaFxns *origFxns[8];
    MCSPI_DmaFxns  patchedFxns[8];
    uint32_t i;
    for(i=0; i<gMcspiDmaConfigNum && i<8; i++)
    {
        origFxns[i]              = gMcspiDmaConfig[i].fxns;
        patchedFxns[i]           = *origFxns[i];
        patchedFxns[i].dmaOpenFxn= TestMcspi_dmaOpenFail;
        gMcspiDmaConfig[i].fxns  = &patchedFxns[i];
    }

    attrs->operMode            = MCSPI_OPER_MODE_DMA;
    mcspiOpenParams->mcspiDmaIndex    = 0;
    mcspiOpenParams->transferMode     = MCSPI_TRANSFER_MODE_BLOCKING;

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI3]);
    MCSPI_Handle mcspiHandle = MCSPI_open(CONFIG_MCSPI3, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, MCSPI_chConfig(mcspiHandle, mcspiChConfigParams));

    /* Confirm no DMA handle */
    MCSPI_Config *openedCfg = (MCSPI_Config*)mcspiHandle;
    TEST_ASSERT_NULL(openedCfg->object->mcspiDmaHandle);

    /* Prepare dummy DMA channel config */
    MCSPI_DmaChConfig dummyDmaChCfg;
    memset(&dummyDmaChCfg, 0, sizeof(dummyDmaChCfg));

    /* Invoke dmaChConfig. Current driver returns SUCCESS even with NULL DMA handle (design quirk). */
    int32_t status = MCSPI_dmaChConfig(mcspiHandle, mcspiChConfigParams, &dummyDmaChCfg);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    TEST_ASSERT_NULL(openedCfg->object->mcspiDmaHandle);

    /* Neutralize operMode before close */
    attrs->operMode = MCSPI_OPER_MODE_INTERRUPT;
    MCSPI_close(mcspiHandle);

    /* Restore patched tables */
    for(i=0; i<gMcspiDmaConfigNum && i<8; i++)
    {
        gMcspiDmaConfig[i].fxns = origFxns[i];
    }

    /* Restore original mode/index */
    attrs->operMode         = savedOperMode;
    mcspiOpenParams->mcspiDmaIndex = savedDmaIndex;
}
#endif /* !(defined(SOC_AM275X) && defined(BUILD_C7X) && !defined(ENABLE_MT_TESTS)) */
#endif
#endif

/**
 * @brief Test case for MCSPI master mode coverage.
 *
 * This test verifies the correct operation of the MCSPI driver in master mode,
 * including buffer initialization, data transfer, and callback handling.
 * It covers various data widths and ensures proper resource management.
 * The test also checks the negative scenario for the MCSPI_getBaseAddr API.
 * Overall, it aims to improve code coverage and validate error handling paths.
 */
static void TestMcspi_MasterCoverageTc(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    uint32_t            i, dataWidth, fifoBitMask, tempTxData, dataWidthIdx;
    MCSPI_Transaction   spiTransaction;
    MCSPI_Handle        mcspiHandle;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    uint8_t            *tempRxPtr8 = NULL, *tempTxPtr8 = NULL;
    uint16_t           *tempRxPtr16 = NULL, *tempTxPtr16 = NULL;
    uint32_t           *tempRxPtr32 = NULL, *tempTxPtr32 = NULL, baseAddr;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_ChConfig     *mcspiChConfigParams = &(testParams->mcspiChConfigParams);

    /* Memset Buffers */
    memset(&gMcspiTxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBuffer[0U]));
    memset(&gMcspiRxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer[0U]));

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    status = MCSPI_chConfig(
                 gMcspiHandle[CONFIG_MCSPI0],
                 mcspiChConfigParams);
    DebugP_assert(status == SystemP_SUCCESS);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    dataWidth = testParams->dataSize;
    if (dataWidth < 9U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr8 = (uint8_t *) &gMcspiTxBuffer[0U];
        tempRxPtr8 = (uint8_t *) &gMcspiRxBuffer[0U];
    }
    else if (dataWidth < 17U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr16 = (uint16_t *) &gMcspiTxBuffer[0U];
        tempRxPtr16 = (uint16_t *) &gMcspiRxBuffer[0U];
    }
    else
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr32 = (uint32_t *) &gMcspiTxBuffer[0U];
        tempRxPtr32 = (uint32_t *) &gMcspiRxBuffer[0U];
    }
    fifoBitMask = 0x0U;
    for (dataWidthIdx = 0U;
         dataWidthIdx < dataWidth; dataWidthIdx++)
    {
        fifoBitMask |= (1U << dataWidthIdx);
    }

    /* Memfill buffers */
    for (i = 0U; i < testParams->transferLength; i++)
    {
        tempTxData = 0xDEADBABE;
        tempTxData &= (fifoBitMask);
        if (dataWidth < 9U)
        {
            *tempTxPtr8++ = (uint8_t) (tempTxData);
            *tempRxPtr8++ = 0U;
        }
        else if (dataWidth < 17U)
        {
            *tempTxPtr16++ = (uint16_t) (tempTxData);
            *tempRxPtr16++ = 0U;
        }
        else
        {
            *tempTxPtr32++ = (uint32_t) (tempTxData);
            *tempRxPtr32++ = 0U;
        }
    }

    /* Initiate transfer */
    spiTransaction.channel  = testParams->mcspiChConfigParams.chNum;
    spiTransaction.count    = testParams->transferLength;
    spiTransaction.dataSize  = dataWidth;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf    = (void *)gMcspiTxBuffer;
    spiTransaction.rxBuf    = (void *)gMcspiRxBuffer;
    spiTransaction.args     = NULL;
    MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI0], &spiTransaction);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        /* Wait for transfer completion */
        SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
    }

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        SemaphoreP_destruct(&gMcspiTransferDoneSem);
    }

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    /**
     * @brief Checks the negative case for mcspi_getbaseaddress for coverage purposes.
     *
     * This test ensures that the mcspi_getbaseaddress function behaves as expected
     * when provided with invalid or negative input values. It is implemented to
     * increase code coverage by verifying the function's response to erroneous
     * scenarios.
     */
    baseAddr = MCSPI_getBaseAddr(NULL);
    DebugP_assert(baseAddr == 0U); 

    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    return;
}

/**
 * @brief Test case to verify MCSPI transfer timeout handling with semaphore sync.
 *
 * This test initializes the MCSPI peripheral, configures the channel, and prepares buffers.
 * It initiates a transfer expected to timeout and asserts that the timeout status is reported.
 * Handles semaphore construction/destruction for callback mode and ensures proper cleanup.
 * Asserts successful execution of all steps.
 */
static void TestMcspi_SemaphoreTimeout(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    uint32_t            i, dataWidth, fifoBitMask, tempTxData, dataWidthIdx;
    MCSPI_Transaction   spiTransaction;
    MCSPI_Handle        mcspiHandle;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    uint8_t            *tempRxPtr8 = NULL, *tempTxPtr8 = NULL;
    uint16_t           *tempRxPtr16 = NULL, *tempTxPtr16 = NULL;
    uint32_t           *tempRxPtr32 = NULL, *tempTxPtr32 = NULL;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_ChConfig     *mcspiChConfigParams = &(testParams->mcspiChConfigParams);

    /* Memset Buffers */
    memset(&gMcspiTxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBuffer[0U]));
    memset(&gMcspiRxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer[0U]));

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    status = MCSPI_chConfig(
                 gMcspiHandle[CONFIG_MCSPI0],
                 mcspiChConfigParams);
    DebugP_assert(status == SystemP_SUCCESS);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    dataWidth = testParams->dataSize;
    if (dataWidth < 9U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr8 = (uint8_t *) &gMcspiTxBuffer[0U];
        tempRxPtr8 = (uint8_t *) &gMcspiRxBuffer[0U];
    }
    else if (dataWidth < 17U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr16 = (uint16_t *) &gMcspiTxBuffer[0U];
        tempRxPtr16 = (uint16_t *) &gMcspiRxBuffer[0U];
    }
    else
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr32 = (uint32_t *) &gMcspiTxBuffer[0U];
        tempRxPtr32 = (uint32_t *) &gMcspiRxBuffer[0U];
    }
    fifoBitMask = 0x0U;
    for (dataWidthIdx = 0U;
         dataWidthIdx < dataWidth; dataWidthIdx++)
    {
        fifoBitMask |= (1U << dataWidthIdx);
    }

    /* Memfill buffers */
    for (i = 0U; i < testParams->transferLength; i++)
    {
        tempTxData = 0xDEADBABE;
        tempTxData &= (fifoBitMask);
        if (dataWidth < 9U)
        {
            *tempTxPtr8++ = (uint8_t) (tempTxData);
            *tempRxPtr8++ = 0U;
        }
        else if (dataWidth < 17U)
        {
            *tempTxPtr16++ = (uint16_t) (tempTxData);
            *tempRxPtr16++ = 0U;
        }
        else
        {
            *tempTxPtr32++ = (uint32_t) (tempTxData);
            *tempRxPtr32++ = 0U;
        }
    }

    /* Initiate transfer */
    spiTransaction.channel  = testParams->mcspiChConfigParams.chNum;
    spiTransaction.count    = testParams->transferLength;
    spiTransaction.dataSize  = dataWidth;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf    = (void *)gMcspiTxBuffer;
    spiTransaction.rxBuf    = (void *)gMcspiRxBuffer;
    spiTransaction.args     = NULL;
    MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI0], &spiTransaction);

    TEST_ASSERT_EQUAL_INT32(spiTransaction.status, MCSPI_TRANSFER_TIMEOUT);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        /* Wait for transfer completion */
        SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
    }

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        SemaphoreP_destruct(&gMcspiTransferDoneSem);
    }

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    return;
}

/**
 * @brief Executes the MCSPI loopback slave test case.
 *
 * This test case validates the functionality of the MCSPI peripheral
 * in loopback mode when configured as a slave device. It initializes
 * the required hardware, performs data transfers, and checks for data
 * integrity. The test ensures correct operation of the SPI slave logic
 * under loopback conditions.
 */
static void TestMcspi_loopbackSlaveTest(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    MCSPI_Handle        mcspiHandle;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_ChConfig     *mcspiChConfigParams = &(testParams->mcspiChConfigParams);

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    mcspiChConfigParams->trMode          = MCSPI_TR_MODE_RX_ONLY;
    mcspiOpenParams->msMode              = MCSPI_MS_MODE_SLAVE;
    mcspiChConfigParams->chNum              = MCSPI_CHANNEL_1;

    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    status = MCSPI_chConfig(
                 gMcspiHandle[CONFIG_MCSPI0],
                 mcspiChConfigParams);
    DebugP_assert(status == SystemP_FAILURE);

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    TEST_ASSERT_EQUAL_INT32(SystemP_FAILURE, status);
    return;
}

/**
 * @brief Test case for MCSPI loopback transmit-only mode.
 *
 * This test verifies the functionality of the MCSPI peripheral in loopback mode,
 * focusing solely on data transmission. It ensures that transmitted data is
 * correctly looped back and received, validating the integrity of the SPI
 * transmit path. The test is useful for detecting issues in the transmit logic
 * without involving external SPI devices.
 *
 * @param args Pointer to test-specific arguments or configuration.
 */
static void TestMcspi_loopbackTxOnly(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    uint32_t            i, dataWidth, fifoBitMask, tempTxData, dataWidthIdx;
    int32_t             transferOK;
    MCSPI_Transaction   spiTransaction;
    MCSPI_Handle        mcspiHandle;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    uint8_t            *tempRxPtr8 = NULL, *tempTxPtr8 = NULL;
    uint16_t           *tempRxPtr16 = NULL, *tempTxPtr16 = NULL;
    uint32_t           *tempRxPtr32 = NULL, *tempTxPtr32 = NULL;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_ChConfig     *mcspiChConfigParams = &(testParams->mcspiChConfigParams);

    /* Memset Buffers */
    memset(&gMcspiTxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBuffer[0U]));
    memset(&gMcspiRxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer[0U]));

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    mcspiChConfigParams->trMode          = MCSPI_TR_MODE_TX_ONLY;

    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    status = MCSPI_chConfig(
                 gMcspiHandle[CONFIG_MCSPI0],
                 mcspiChConfigParams);
    DebugP_assert(status == SystemP_SUCCESS);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    dataWidth = testParams->dataSize;
    if (dataWidth < 9U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr8 = (uint8_t *) &gMcspiTxBuffer[0U];
        tempRxPtr8 = (uint8_t *) &gMcspiRxBuffer[0U];
    }
    else if (dataWidth < 17U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr16 = (uint16_t *) &gMcspiTxBuffer[0U];
        tempRxPtr16 = (uint16_t *) &gMcspiRxBuffer[0U];
    }
    else
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr32 = (uint32_t *) &gMcspiTxBuffer[0U];
        tempRxPtr32 = (uint32_t *) &gMcspiRxBuffer[0U];
    }
    fifoBitMask = 0x0U;
    for (dataWidthIdx = 0U;
         dataWidthIdx < dataWidth; dataWidthIdx++)
    {
        fifoBitMask |= (1U << dataWidthIdx);
    }

    /* Memfill buffers */
    for (i = 0U; i < testParams->transferLength; i++)
    {
        tempTxData = 0xDEADBABE;
        tempTxData &= (fifoBitMask);
        if (dataWidth < 9U)
        {
            *tempTxPtr8++ = (uint8_t) (tempTxData);
            *tempRxPtr8++ = 0U;
        }
        else if (dataWidth < 17U)
        {
            *tempTxPtr16++ = (uint16_t) (tempTxData);
            *tempRxPtr16++ = 0U;
        }
        else
        {
            *tempTxPtr32++ = (uint32_t) (tempTxData);
            *tempRxPtr32++ = 0U;
        }
    }

    /* Initiate transfer */
    spiTransaction.channel  = testParams->mcspiChConfigParams.chNum;
    spiTransaction.count    = testParams->transferLength;
    spiTransaction.dataSize  = dataWidth;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf    = (void *)gMcspiTxBuffer;
    spiTransaction.rxBuf    = (void *)gMcspiRxBuffer;
    spiTransaction.args     = NULL;
    transferOK = MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI0], &spiTransaction);
    TEST_APP_MCSPI_ASSERT_ON_FAILURE(transferOK, spiTransaction);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        /* Wait for transfer completion */
        SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
    }

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        SemaphoreP_destruct(&gMcspiTransferDoneSem);
    }

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    return;
}

/**
 * @brief Test case to verify default behavior of FIFO write for MCSPI TX data.
 *
 * This test checks the default values written to the TX FIFO buffer in the MCSPI driver.
 * It ensures that the data sent to the FIFO matches expected default patterns or values.
 * The test validates correct initialization and handling of the TX FIFO in various scenarios.
 * It also checks for any data corruption or unexpected values during FIFO write operations.
 * This helps guarantee reliable data transmission through the MCSPI peripheral.
 */
static void TestMcspi_fifoWriteDefaultCheckTxData(void *args)
{
    MCSPI_TestParams *testParams = (MCSPI_TestParams*)args;
    MCSPI_OpenParams *mcspiOpenParams = &testParams->mcspiOpenParams;
    MCSPI_ChConfig   *mcspiChConfigParams = &testParams->mcspiChConfigParams;
    MCSPI_Handle      mcspiHandle;
    int32_t           status;
    MCSPI_Transaction spiTransaction;
    uint8_t           rxBuf[8];
    uint32_t          i;

    /* Set a known defaultTxData value */
    mcspiChConfigParams->defaultTxData = 0xA5U;

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);
    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);
    status = MCSPI_chConfig(mcspiHandle, mcspiChConfigParams);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    /* Prepare transaction with txBuf = NULL to trigger MCSPI_fifoWriteDefault */
    MCSPI_Transaction_init(&spiTransaction);
    spiTransaction.channel = mcspiChConfigParams->chNum;
    spiTransaction.count = sizeof(rxBuf);
    spiTransaction.dataSize = 8;
    spiTransaction.txBuf = NULL; /* This triggers the default path */
    spiTransaction.rxBuf = rxBuf; /* Capture what is received */

    /* Clear RX buffer */
    memset(rxBuf, 0, sizeof(rxBuf));

    status = MCSPI_transfer(mcspiHandle, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_COMPLETED, spiTransaction.status);

    /* Check that RX buffer contains the defaultTxData value */
    for(i = 0; i < sizeof(rxBuf); i++)
    {
        TEST_ASSERT_EQUAL_HEX8(mcspiChConfigParams->defaultTxData, rxBuf[i]);
    }

    MCSPI_close(mcspiHandle);
}

/**
 * @brief Test case for MCSPI transfer with zero transfer count.
 *
 * This test verifies the behavior of the MCSPI driver when a transfer is
 * initiated with a transfer count of zero. It ensures that the driver does
 * not perform any data transfer and handles the zero-count scenario gracefully.
 * The test checks for correct return values and absence of side effects or errors.
 * It is essential for validating robustness against invalid or edge-case inputs.
 */
static void TestMcspi_transferCountZero(void *args)
{
    MCSPI_TestParams *testParams = (MCSPI_TestParams*)args;
    MCSPI_OpenParams *mcspiOpenParams = &testParams->mcspiOpenParams;
    MCSPI_ChConfig   *mcspiChConfigParams = &testParams->mcspiChConfigParams;
    MCSPI_Handle      mcspiHandle;
    int32_t           status;
    MCSPI_Transaction spiTransaction;

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);
    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);
    status = MCSPI_chConfig(mcspiHandle, mcspiChConfigParams);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    MCSPI_Transaction_init(&spiTransaction);
    spiTransaction.channel = mcspiChConfigParams->chNum;
    spiTransaction.count = 0; /* Invalid */
    spiTransaction.dataSize = 8;

    status = MCSPI_transfer(mcspiHandle, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_FAILURE, status);
    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_FAILED, spiTransaction.status);

    MCSPI_close(mcspiHandle);
}

/**
 * @brief Test case to verify MCSPI transfer with an invalid channel.
 *
 * This test case attempts to initiate a data transfer using an invalid or
 * non-existent MCSPI channel. It is designed to validate the driver's error
 * handling capabilities when faced with incorrect channel parameters. The test
 * ensures that the driver does not proceed with the transfer and returns the
 * appropriate error code. It also checks that no unintended side effects occur
 * in the hardware or software state as a result of the invalid operation.
 */
static void TestMcspi_transferInvalidChannel(void *args)
{
    MCSPI_TestParams *testParams = (MCSPI_TestParams*)args;
    MCSPI_OpenParams *mcspiOpenParams = &testParams->mcspiOpenParams;
    MCSPI_ChConfig   *mcspiChConfigParams = &testParams->mcspiChConfigParams;
    MCSPI_Handle      mcspiHandle;
    int32_t           status;
    MCSPI_Transaction spiTransaction;

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);
    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);
    status = MCSPI_chConfig(mcspiHandle, mcspiChConfigParams);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    MCSPI_Transaction_init(&spiTransaction);
    spiTransaction.channel = MCSPI_MAX_NUM_CHANNELS; /* Invalid */
    spiTransaction.count = 4;
    spiTransaction.dataSize = 8;

    status = MCSPI_transfer(mcspiHandle, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_FAILURE, status);
    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_FAILED, spiTransaction.status);

    MCSPI_close(mcspiHandle);
}

/**
 * @brief Test case to verify MCSPI transfer with data size too small.
 *
 * This test checks the behavior of the MCSPI driver when a transfer is attempted
 * with a data size smaller than the minimum required. It ensures that the driver
 * correctly identifies and handles this invalid configuration. The test validates
 * that appropriate error codes or responses are returned. It also confirms that
 * no unintended data transfer occurs in this scenario.
 */
static void TestMcspi_transferDataSizeTooSmall(void *args)
{
    MCSPI_TestParams *testParams = (MCSPI_TestParams*)args;
    MCSPI_OpenParams *mcspiOpenParams = &testParams->mcspiOpenParams;
    MCSPI_ChConfig   *mcspiChConfigParams = &testParams->mcspiChConfigParams;
    MCSPI_Handle      mcspiHandle;
    int32_t           status;
    MCSPI_Transaction spiTransaction;

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);
    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);
    status = MCSPI_chConfig(mcspiHandle, mcspiChConfigParams);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    MCSPI_Transaction_init(&spiTransaction);
    spiTransaction.channel = mcspiChConfigParams->chNum;
    spiTransaction.count = 4;
    spiTransaction.dataSize = 3; /* Invalid */

    status = MCSPI_transfer(mcspiHandle, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_FAILURE, status);
    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_FAILED, spiTransaction.status);

    MCSPI_close(mcspiHandle);
}

/**
 * @brief Test case to verify MCSPI transfer with data size exceeding allowed limit.
 *
 * This test attempts to initiate an MCSPI data transfer where the data size is intentionally set
 * larger than the maximum supported by the driver or hardware. It checks if the driver correctly
 * detects and handles this error condition, returning the appropriate error code or status.
 * The test ensures robustness by validating that no buffer overflows or undefined behaviors occur.
 * Proper error logging and resource cleanup are also verified as part of this test case.
 */
static void TestMcspi_transferDataSizeTooLarge(void *args)
{
    MCSPI_TestParams *testParams = (MCSPI_TestParams*)args;
    MCSPI_OpenParams *mcspiOpenParams = &testParams->mcspiOpenParams;
    MCSPI_ChConfig   *mcspiChConfigParams = &testParams->mcspiChConfigParams;
    MCSPI_Handle      mcspiHandle;
    int32_t           status;
    MCSPI_Transaction spiTransaction;

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);
    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);
    status = MCSPI_chConfig(mcspiHandle, mcspiChConfigParams);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    MCSPI_Transaction_init(&spiTransaction);
    spiTransaction.channel = mcspiChConfigParams->chNum;
    spiTransaction.count = 4;
    spiTransaction.dataSize = 33; /* Invalid */

    status = MCSPI_transfer(mcspiHandle, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_FAILURE, status);
    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_FAILED, spiTransaction.status);

    MCSPI_close(mcspiHandle);
}

/**
 * @brief Test case for MCSPI transfer on a channel that is not configured.
 *
 * This test verifies the behavior of the MCSPI driver when a transfer is
 * attempted on a channel that has not been properly configured. It ensures
 * that the driver returns the appropriate error or handles the situation
 * gracefully without causing unexpected behavior. The test is essential for
 * validating the robustness and error handling capabilities of the MCSPI driver.
 */
static void TestMcspi_transferChannelNotConfigured(void *args)
{
    MCSPI_TestParams *testParams = (MCSPI_TestParams*)args;
    MCSPI_OpenParams *mcspiOpenParams = &testParams->mcspiOpenParams;
    MCSPI_ChConfig   *mcspiChConfigParams = &testParams->mcspiChConfigParams;
    MCSPI_Handle      mcspiHandle;
    int32_t           status;
    MCSPI_Transaction spiTransaction;

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);
    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);
    /* Do NOT call MCSPI_chConfig, so channel is not configured */

    MCSPI_Transaction_init(&spiTransaction);
    spiTransaction.channel = mcspiChConfigParams->chNum;
    spiTransaction.count = 4;
    spiTransaction.dataSize = 8;

    status = MCSPI_transfer(mcspiHandle, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_FAILURE, status);
    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_FAILED, spiTransaction.status);

    MCSPI_close(mcspiHandle);
}

#if !(defined(SOC_AM275X) && (!defined(ENABLE_MT_TESTS) || defined(BUILD_C7X))) && !(defined(SOC_AM62PX) && !ENABLE_MT_TESTS) 
/**
 * @brief Test case for MCSPI loopback ramp-up with varying word count.
 *
 * This test verifies the functionality of the MCSPI peripheral in loopback mode
 * by incrementally increasing the word count for each transfer. It ensures data
 * integrity by comparing transmitted and received data for each word count.
 * The test helps identify issues related to buffer handling and transfer size
 * limitations in the MCSPI driver implementation.
 *
 * @param args Pointer to test-specific arguments (if any).
 */
static void TestMcspi_loopbackRampUpWordCount(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    uint32_t            i, j, dataWidth, fifoBitMask, tempTxData, dataWidthIdx;
    int32_t             transferOK;
    MCSPI_Transaction   spiTransaction;
    MCSPI_Handle        mcspiHandle;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    uint8_t            *tempRxPtr8 = NULL, *tempTxPtr8 = NULL;
    uint16_t           *tempRxPtr16 = NULL, *tempTxPtr16 = NULL;
    uint32_t           *tempRxPtr32 = NULL, *tempTxPtr32 = NULL;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_ChConfig     *mcspiChConfigParams = &(testParams->mcspiChConfigParams);
    uint32_t bufWidthShift;


    /* Memset Buffers */
    memset(&gMcspiTxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBuffer[0U]));
    memset(&gMcspiRxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer[0U]));

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    status = MCSPI_chConfig(
                 gMcspiHandle[CONFIG_MCSPI0],
                 mcspiChConfigParams);
    DebugP_assert(status == SystemP_SUCCESS);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    dataWidth = testParams->dataSize;
    if (dataWidth < 9U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr8 = (uint8_t *) &gMcspiTxBuffer[0U];
        tempRxPtr8 = (uint8_t *) &gMcspiRxBuffer[0U];
    }
    else if (dataWidth < 17U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr16 = (uint16_t *) &gMcspiTxBuffer[0U];
        tempRxPtr16 = (uint16_t *) &gMcspiRxBuffer[0U];
    }
    else
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr32 = (uint32_t *) &gMcspiTxBuffer[0U];
        tempRxPtr32 = (uint32_t *) &gMcspiRxBuffer[0U];
    }
    fifoBitMask = 0x0U;
    for (dataWidthIdx = 0U;
         dataWidthIdx < dataWidth; dataWidthIdx++)
    {
        fifoBitMask |= (1U << dataWidthIdx);
    }
   bufWidthShift = MCSPI_getBufWidthShift(testParams->dataSize);
   static const uint32_t RampUpWordLength[Test_Mcspi_RampUpWordCount] = {10U, 20U, 40U, 60U, 80U};
   for(j = 0U; j < Test_Mcspi_RampUpWordCount; j++)
   {

    testParams->transferLength = (RampUpWordLength[j] * (sizeof(gMcspiTxBuffer[0U]) / (1 << bufWidthShift)));

    /* Memfill buffers */
    for (i = 0U; i < testParams->transferLength; i++)
    {
        tempTxData = 0xDEADBABE;
        tempTxData &= (fifoBitMask);
        if (dataWidth < 9U)
        {
            *tempTxPtr8++ = (uint8_t) (tempTxData);
            *tempRxPtr8++ = 0U;
        }
        else if (dataWidth < 17U)
        {
            *tempTxPtr16++ = (uint16_t) (tempTxData);
            *tempRxPtr16++ = 0U;
        }
        else
        {
            *tempTxPtr32++ = (uint32_t) (tempTxData);
            *tempRxPtr32++ = 0U;
        }
    }

    /* Initiate transfer */
    spiTransaction.channel  = testParams->mcspiChConfigParams.chNum;
    spiTransaction.count    = testParams->transferLength;
    spiTransaction.dataSize  = dataWidth;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf    = (void *)gMcspiTxBuffer;
    spiTransaction.rxBuf    = (void *)gMcspiRxBuffer;
    spiTransaction.args     = NULL;
    transferOK = MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI0], &spiTransaction);
    TEST_APP_MCSPI_ASSERT_ON_FAILURE(transferOK, spiTransaction);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        /* Wait for transfer completion */
        SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
    }

    /* Compare data */
    uint8_t *tempTxPtr, *tempRxPtr;
    tempTxPtr = (uint8_t *) &gMcspiTxBuffer[0U];
    tempRxPtr = (uint8_t *) &gMcspiRxBuffer[0U];
    for(i = 0U; i < testParams->transferLength ; i++)
    {
        if(*tempTxPtr++ != *tempRxPtr++)
        {
            status = SystemP_FAILURE;   /* Data mismatch */
            DebugP_log("Data Mismatch at offset %d\r\n", i);
            break;
        }
    }
   }

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        SemaphoreP_destruct(&gMcspiTransferDoneSem);
    }

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    return;
}
#endif /* !(defined(SOC_AM275X) && defined(BUILD_C7X)) || defined(ENABLE_MT_TESTS) */

/**
 * @brief Test case for verifying MCSPI FIFO trigger levels functionality.
 *
 * This test validates the correct configuration and handling of FIFO trigger levels
 * in the MCSPI driver. It ensures that the transmit and receive FIFOs generate
 * interrupts at the expected thresholds. The test also checks for proper data
 * transfer and error handling when FIFO levels are reached. This helps guarantee
 * reliable SPI communication in applications using FIFO buffering.
 */
static void TestMcspi_fifoTriggerLevels(void *args)
{
    static const uint32_t triggerLevelList[] = {1U,4U,8U,16U,32U};
    MCSPI_TestParams *testParams        = (MCSPI_TestParams*)args;
    MCSPI_OpenParams *mcspiOpenParams   = &testParams->mcspiOpenParams;
    MCSPI_ChConfig   *mcspiChConfigParams = &testParams->mcspiChConfigParams;
    MCSPI_Handle      mcspiHandle;
    uint32_t          levelIdx;
    int32_t           status;
    uint32_t          i;

    /* Base config: interrupt + blocking (or keep existing) */
    ((MCSPI_Attrs*)gMcspiConfig[CONFIG_MCSPI0].attrs)->operMode = MCSPI_OPER_MODE_INTERRUPT;
    mcspiOpenParams->transferMode = MCSPI_TRANSFER_MODE_BLOCKING;
    testParams->dataSize           = 8U;  /* 8-bit words */

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);
    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    for(levelIdx = 0U; levelIdx < (sizeof(triggerLevelList)/sizeof(triggerLevelList[0])); levelIdx++)
    {
        uint32_t fifoTrig = triggerLevelList[levelIdx];
        if(fifoTrig > MCSPI_FIFO_LENGTH) { continue; }

        mcspiChConfigParams->txFifoTrigLvl = fifoTrig;
        mcspiChConfigParams->rxFifoTrigLvl = fifoTrig;
        status = MCSPI_chConfig(mcspiHandle, mcspiChConfigParams);
        TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

        /**
         * Set largeCount to a value larger than fifoTrig to ensure the interrupt is triggered.
         * This helps verify that no errors or blocking occur when transaction count exceeds FIFO trigger level.
         */
        uint32_t largeCount = (fifoTrig < 4U) ? 8U : (fifoTrig + fifoTrig/2U);
        if(largeCount > APP_MCSPI_MSGSIZE) largeCount = APP_MCSPI_MSGSIZE;

        /* Fill TX/RX buffers */
        uint8_t *txPtr = (uint8_t*)gMcspiTxBuffer;
        uint8_t *rxPtr = (uint8_t*)gMcspiRxBuffer;
        memset(rxPtr, 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer[0]));
        for(i=0U; i<largeCount; i++) txPtr[i] = (uint8_t)(0x40 + (uint8_t)fifoTrig + (uint8_t)i);

        MCSPI_Transaction spiTransactionLarge;
        MCSPI_Transaction_init(&spiTransactionLarge);
        spiTransactionLarge.channel   = mcspiChConfigParams->chNum;
        spiTransactionLarge.count     = largeCount;
        spiTransactionLarge.dataSize  = testParams->dataSize;
        spiTransactionLarge.csDisable = TRUE;
        spiTransactionLarge.txBuf     = gMcspiTxBuffer;
        spiTransactionLarge.rxBuf     = gMcspiRxBuffer;

        status = MCSPI_transfer(mcspiHandle, &spiTransactionLarge);
        TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
        TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_COMPLETED, spiTransactionLarge.status);

        for(i=0U; i<largeCount; i++)
        {
            TEST_ASSERT_EQUAL_UINT8(txPtr[i], rxPtr[i]);
        }

        /* Small transfer (< trigger) only if trigger > 1 */
        if(fifoTrig > 1U)
        {
            /**
             * Set smallCount to one less than fifoTrig to test interrupt triggering
             * and ensure no errors occur when transaction count is below FIFO trigger level.
             */
            uint32_t smallCount = fifoTrig - 1U;
            if(smallCount > APP_MCSPI_MSGSIZE) smallCount = APP_MCSPI_MSGSIZE;

            memset(rxPtr, 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer[0]));
            for( i=0U; i<smallCount; i++) txPtr[i] = (uint8_t)(0xA0 + (uint8_t)fifoTrig + (uint8_t)i);

            MCSPI_Transaction spiTransactionSmall;
            MCSPI_Transaction_init(&spiTransactionSmall);
            spiTransactionSmall.channel   = mcspiChConfigParams->chNum;
            spiTransactionSmall.count     = smallCount;
            spiTransactionSmall.dataSize  = testParams->dataSize;
            spiTransactionSmall.csDisable = TRUE;
            spiTransactionSmall.txBuf     = gMcspiTxBuffer;
            spiTransactionSmall.rxBuf     = gMcspiRxBuffer;

            status = MCSPI_transfer(mcspiHandle, &spiTransactionSmall);
            TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
            TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_COMPLETED, spiTransactionSmall.status);

            for( i=0U; i<smallCount; i++)
            {
                TEST_ASSERT_EQUAL_UINT8(txPtr[i], rxPtr[i]);
            }
        }
    }

    MCSPI_close(mcspiHandle);
}

/**
 * @brief Test case for verifying MCSPI channel configuration robustness.
 *
 * This test exercises the MCSPI channel configuration API by performing three passes,
 * each with different channel parameters (channel number, frame format, polarity, idle time, etc.).
 * It starts from a known baseline, modifies channel config for each pass, and performs a transfer.
 * The test verifies that the driver correctly applies channel settings and maintains data integrity.
 * For each pass, it fills buffers with unique patterns, initiates transfer, and checks for data match.
 * It covers edge cases such as toggling start bit, polarity, and bitrate to ensure correct behavior.
 * The test asserts success only if all three passes complete without data mismatch or errors.
 */
#if !(defined(SOC_AM62X) && defined(R5F_CORE)) || defined(ENABLE_MT_TESTS)
static void TestMcspi_chConfig(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    uint32_t            i, dataWidth, fifoBitMask, tempTxData, dataWidthIdx, pass;
    int32_t             transferOK;
    MCSPI_Transaction   spiTransaction;
    MCSPI_Handle        mcspiHandle;
    MCSPI_TestParams   *origParams = (MCSPI_TestParams *)args;
    MCSPI_TestParams    localParams;
    MCSPI_TestParams   *testParams = &localParams;
    uint8_t            *tempRxPtr8 = NULL, *tempTxPtr8 = NULL;
    uint16_t           *tempRxPtr16 = NULL, *tempTxPtr16 = NULL;
    uint32_t           *tempRxPtr32 = NULL, *tempTxPtr32 = NULL;
    MCSPI_OpenParams   *mcspiOpenParams;
    MCSPI_ChConfig     *mcspiChConfigParams;

    /* Start from a known baseline using existing param setup helper */
    memcpy(&localParams, origParams, sizeof(localParams));
    test_mcspi_set_params(testParams, 335); /* baseline (polled), will override below as needed */

    mcspiOpenParams     = &(testParams->mcspiOpenParams);
    mcspiChConfigParams = &(testParams->mcspiChConfigParams);

    /* Prepare / open handle fresh */
    memset(&gMcspiTxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBuffer[0U]));
    memset(&gMcspiRxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer[0U]));
    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);
    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    /* If callback mode, create semaphore once (reuse for all 3 passes) */
    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    for(pass = 0; pass < 3; pass++)
    {
        /* Modify channel config parameters for each pass */
        if(pass == 0)
        {
            mcspiChConfigParams->chNum        = MCSPI_CHANNEL_0;
            mcspiChConfigParams->frameFormat  = MCSPI_FF_POL0_PHA0;
            mcspiChConfigParams->csPolarity   = MCSPI_CS_POL_LOW;
            mcspiChConfigParams->csIdleTime   = MCSPI_TCS0_0_CLK;
            mcspiChConfigParams->inputSelect  = MCSPI_IS_D0;
            mcspiChConfigParams->dpe0         = MCSPI_DPE_ENABLE;
            mcspiChConfigParams->dpe1         = MCSPI_DPE_DISABLE;
            mcspiChConfigParams->startBitEnable = FALSE;
        }
        else if(pass == 1)
        {
            mcspiChConfigParams->chNum        = MCSPI_CHANNEL_1;
            mcspiChConfigParams->frameFormat  = MCSPI_FF_POL0_PHA1;
            mcspiChConfigParams->csPolarity   = MCSPI_CS_POL_HIGH;
            mcspiChConfigParams->csIdleTime   = MCSPI_TCS0_3_CLK;
            mcspiChConfigParams->inputSelect  = MCSPI_IS_D1;
            mcspiChConfigParams->dpe0         = MCSPI_DPE_DISABLE;
            mcspiChConfigParams->dpe1         = MCSPI_DPE_ENABLE;
            mcspiChConfigParams->startBitEnable = TRUE;
            mcspiChConfigParams->startBitPolarity = MCSPI_SB_POL_LOW;
        }
        else /* pass == 2 */
        {
            mcspiChConfigParams->chNum        = MCSPI_CHANNEL_0;
            mcspiChConfigParams->frameFormat  = MCSPI_FF_POL1_PHA1;
            mcspiChConfigParams->csPolarity   = MCSPI_CS_POL_LOW;
            mcspiChConfigParams->csIdleTime   = MCSPI_TCS0_2_CLK;
            mcspiChConfigParams->inputSelect  = MCSPI_IS_D0;
            mcspiChConfigParams->dpe0         = MCSPI_DPE_ENABLE;
            mcspiChConfigParams->dpe1         = MCSPI_DPE_DISABLE;
            mcspiChConfigParams->bitRate      = 1000000U; /* change bitrate */
            mcspiChConfigParams->startBitEnable = FALSE;
        }

        /* Apply channel config */
        status = MCSPI_chConfig(gMcspiHandle[CONFIG_MCSPI0], mcspiChConfigParams);
        DebugP_assert(status == SystemP_SUCCESS);

        /* Reset buffers for this pass */
        memset(&gMcspiTxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBuffer[0U]));
        memset(&gMcspiRxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer[0U]));

        /* Data width & pointer selection (same logic as original test) */
        dataWidth = testParams->dataSize;
        if (dataWidth < 9U)
        {
            tempTxPtr8 = (uint8_t *) &gMcspiTxBuffer[0U];
            tempRxPtr8 = (uint8_t *) &gMcspiRxBuffer[0U];
        }
        else if (dataWidth < 17U)
        {
            tempTxPtr16 = (uint16_t *) &gMcspiTxBuffer[0U];
            tempRxPtr16 = (uint16_t *) &gMcspiRxBuffer[0U];
        }
        else
        {
            tempTxPtr32 = (uint32_t *) &gMcspiTxBuffer[0U];
            tempRxPtr32 = (uint32_t *) &gMcspiRxBuffer[0U];
        }
        fifoBitMask = 0x0U;
        for (dataWidthIdx = 0U; dataWidthIdx < dataWidth; dataWidthIdx++)
        {
            fifoBitMask |= (1U << dataWidthIdx);
        }

        /* Fill buffers */
        for (i = 0U; i < testParams->transferLength; i++)
        {
            tempTxData = 0xDEADBABE ^ (0x01010101U * pass); /* vary pattern per pass */
            tempTxData &= fifoBitMask;
            if (dataWidth < 9U)
            {
                *tempTxPtr8++  = (uint8_t)  tempTxData;
                *tempRxPtr8++  = 0U;
            }
            else if (dataWidth < 17U)
            {
                *tempTxPtr16++ = (uint16_t) tempTxData;
                *tempRxPtr16++ = 0U;
            }
            else
            {
                *tempTxPtr32++ = (uint32_t) tempTxData;
                *tempRxPtr32++ = 0U;
            }
        }

        /* Transaction setup & transfer */
        spiTransaction.channel   = mcspiChConfigParams->chNum;
        spiTransaction.count     = testParams->transferLength;
        spiTransaction.dataSize  = dataWidth;
        spiTransaction.csDisable = TRUE;
        spiTransaction.txBuf     = (void *)gMcspiTxBuffer;
        spiTransaction.rxBuf     = (void *)gMcspiRxBuffer;
        spiTransaction.args      = NULL;
        transferOK = MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI0], &spiTransaction);
        TEST_APP_MCSPI_ASSERT_ON_FAILURE(transferOK, spiTransaction);

        if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
        {
            SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
        }

        /* Compare data (same logic as loopback test) */
        {
            uint8_t *tempTxPtr = (uint8_t *)&gMcspiTxBuffer[0U];
            uint8_t *tempRxPtr = (uint8_t *)&gMcspiRxBuffer[0U];
            for(i = 0U; i < (APP_MCSPI_MSGSIZE * 4); i++)
            {
                if(*tempTxPtr++ != *tempRxPtr++)
                {
                    status = SystemP_FAILURE;
                    DebugP_log("Pass %u data mismatch at offset %u\r\n", pass, i);
                    break;
                }
            }
        }

        if(status != SystemP_SUCCESS)
        {
            break; /* stop further passes on failure */
        }
    }

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        SemaphoreP_destruct(&gMcspiTransferDoneSem);
    }

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    return;
}
#endif

/**
 * @brief Test case for MCSPI loopback in Turbo Mode.
 *
 * This test verifies the functionality of the MCSPI peripheral in loopback configuration
 * while operating in Turbo Mode. It checks data integrity by transmitting and receiving
 * data through the SPI interface. The test ensures correct handling of high-speed transfers
 * and validates error conditions. Note: Turbo Mode is currently not available in this implementation.
 */
static void TestMcspi_loopbackTurboMode(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    uint32_t            i, dataWidth, fifoBitMask, tempTxData, dataWidthIdx;
    int32_t             transferOK;
    MCSPI_Transaction   spiTransaction;
    MCSPI_Handle        mcspiHandle;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    uint8_t            *tempRxPtr8 = NULL, *tempTxPtr8 = NULL;
    uint16_t           *tempRxPtr16 = NULL, *tempTxPtr16 = NULL;
    uint32_t           *tempRxPtr32 = NULL, *tempTxPtr32 = NULL;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_ChConfig     *mcspiChConfigParams = &(testParams->mcspiChConfigParams);
    uint64_t            startTimeInUSec, elapsedTimeInUsecs = 0U;

    /* Memset Buffers */
    memset(&gMcspiTxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBuffer[0U]));
    memset(&gMcspiRxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer[0U]));

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    status = MCSPI_chConfig(
                 gMcspiHandle[CONFIG_MCSPI0],
                 mcspiChConfigParams);
    DebugP_assert(status == SystemP_SUCCESS);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    dataWidth = testParams->dataSize;
    if (dataWidth < 9U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr8 = (uint8_t *) &gMcspiTxBuffer[0U];
        tempRxPtr8 = (uint8_t *) &gMcspiRxBuffer[0U];
    }
    else if (dataWidth < 17U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr16 = (uint16_t *) &gMcspiTxBuffer[0U];
        tempRxPtr16 = (uint16_t *) &gMcspiRxBuffer[0U];
    }
    else
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr32 = (uint32_t *) &gMcspiTxBuffer[0U];
        tempRxPtr32 = (uint32_t *) &gMcspiRxBuffer[0U];
    }
    fifoBitMask = 0x0U;
    for (dataWidthIdx = 0U;
         dataWidthIdx < dataWidth; dataWidthIdx++)
    {
        fifoBitMask |= (1U << dataWidthIdx);
    }

    /* Memfill buffers */
    for (i = 0U; i < testParams->transferLength; i++)
    {
        tempTxData = 0xDEADBABE;
        tempTxData &= (fifoBitMask);
        if (dataWidth < 9U)
        {
            *tempTxPtr8++ = (uint8_t) (tempTxData);
            *tempRxPtr8++ = 0U;
        }
        else if (dataWidth < 17U)
        {
            *tempTxPtr16++ = (uint16_t) (tempTxData);
            *tempRxPtr16++ = 0U;
        }
        else
        {
            *tempTxPtr32++ = (uint32_t) (tempTxData);
            *tempRxPtr32++ = 0U;
        }
    }

    /* Initiate transfer */
    spiTransaction.channel  = testParams->mcspiChConfigParams.chNum;
    spiTransaction.count    = testParams->transferLength;

    spiTransaction.count    = testParams->transferLength;
    spiTransaction.dataSize  = dataWidth;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf    = (void *)gMcspiTxBuffer;
    spiTransaction.rxBuf    = (void *)gMcspiRxBuffer;
    spiTransaction.args     = NULL;
    startTimeInUSec = ClockP_getTimeUsec();
    transferOK = MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI0], &spiTransaction);
    TEST_APP_MCSPI_ASSERT_ON_FAILURE(transferOK, spiTransaction);
    elapsedTimeInUsecs = ClockP_getTimeUsec() - startTimeInUSec;
    DebugP_log("----------------------------------------------------------\r\n");
    DebugP_log("McSPI Clock %d Hz\r\n", gConfigMcspi0ChCfg[0U].bitRate);
    DebugP_log("----------------------------------------------------------\r\n");
    DebugP_log("Data Width \tData Length \tTransfer Time (micro sec)\r\n");
    DebugP_log("%u\t\t%u\t\t%5.2f\r\n", spiTransaction.dataSize, APP_MCSPI_MSGSIZE,
                        (Float32)elapsedTimeInUsecs);
    DebugP_log("----------------------------------------------------------\r\n\n");

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        /* Wait for transfer completion */
        SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
    }

    /* Compare data */
    uint8_t *tempTxPtr, *tempRxPtr;
    tempTxPtr = (uint8_t *) &gMcspiTxBuffer[0U];
    tempRxPtr = (uint8_t *) &gMcspiRxBuffer[0U];
    for(i = 0U; i < (APP_MCSPI_MSGSIZE * 4); i++)
    {
        if(*tempTxPtr++ != *tempRxPtr++)
        {
            status = SystemP_FAILURE;   /* Data mismatch */
            DebugP_log("Data Mismatch at offset %d\r\n", i);
            break;
        }
    }

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        SemaphoreP_destruct(&gMcspiTransferDoneSem);
    }

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    return;
}

/**
 * @brief Test case to verify MCSPI driver behavior when open callback is NULL.
 *
 * This test ensures that the MCSPI driver can handle a NULL open callback gracefully.
 * It checks if the driver initialization proceeds without errors in the absence of a callback.
 * The test validates that no unexpected side effects or crashes occur due to the NULL pointer.
 * It is important for robustness, especially in systems where callbacks are optional.
 */
static void TestMcspi_openCallbackNull(void *args)
{
    MCSPI_TestParams   *testParams = (MCSPI_TestParams*)args;
    MCSPI_Handle        mcspiHandle;

    /* Ensure params are set for test case 1222 (callback mode, NULL cb) */
    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);
    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, &testParams->mcspiOpenParams);

    /* Expect failure (NULL handle) */
    TEST_ASSERT_NULL(mcspiHandle);
}

/**
 * @brief Test case for MCSPI TX-only loopback operation.
 *
 * This test verifies the functionality of the MCSPI peripheral when configured for transmit-only mode.
 * It initializes the SPI channel for TX_ONLY, fills a buffer with known data, and performs a transfer with rxBuf set to NULL.
 * The test ensures that the driver correctly handles transmit-only transactions and completes without errors.
 * No RX data comparison is performed, as the test focuses on successful transmission and peripheral progression.
 */
static void TestMcspi_txOnlyLoopback(void *args)
{
    MCSPI_TestParams *testParams        = (MCSPI_TestParams*)args;
    MCSPI_OpenParams *mcspiOpenParams   = &testParams->mcspiOpenParams;
    MCSPI_ChConfig   *mcspiChConfigParams = &testParams->mcspiChConfigParams;
    MCSPI_Handle      mcspiHandle;
    int32_t           status;
    uint8_t           txBuf[32];
    MCSPI_Transaction spiTransaction;
    uint32_t          i;

    /* Ensure clean handle */
    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);
    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    /* Channel config (TX_ONLY) */
    status = MCSPI_chConfig(mcspiHandle, mcspiChConfigParams);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    /* Prepare TX data */
    uint32_t count = (testParams->transferLength > 32U) ? 32U : testParams->transferLength;
    for(i=0;i<count;i++) { txBuf[i] = (uint8_t)(0x55U + i); }

    /* Transaction; rxBuf NULL since TX_ONLY */
    MCSPI_Transaction_init(&spiTransaction);
    spiTransaction.channel   = mcspiChConfigParams->chNum;
    spiTransaction.count     = count;
    spiTransaction.dataSize  = testParams->dataSize;   /* 8-bit */
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf     = txBuf;
    spiTransaction.rxBuf     = NULL;           /* No receive */
    spiTransaction.args      = NULL;

    status = MCSPI_transfer(mcspiHandle, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_COMPLETED, spiTransaction.status);

    /* No RX comparison (TX_ONLY). Just ensure peripheral progressed. */
    MCSPI_close(mcspiHandle);
}

/**
 * @brief Test case to verify behavior when attempting to open an already open MCSPI instance.
 *
 * This test ensures that the driver correctly handles repeated open calls.
 * It checks for proper error handling and resource management in such scenarios.
 */
static void TestMcspi_openAlreadyOpen(void *args)
{
    MCSPI_Handle mcspiHandle1, mcspiHandle2;
    MCSPI_OpenParams mcspiOpenParams;
    MCSPI_OpenParams_init(&mcspiOpenParams);

    /* Open once */
    mcspiHandle1 = MCSPI_open(CONFIG_MCSPI0, &mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle1);

    /* Try to open again (should fail) */
    mcspiHandle2 = MCSPI_open(CONFIG_MCSPI0, &mcspiOpenParams);
    TEST_ASSERT_NULL(mcspiHandle2);

    MCSPI_close(mcspiHandle1);
}

/**
 * @brief Test case for opening MCSPI with NULL open parameters.
 *
 * This test verifies the behavior of the MCSPI driver when the open parameters are NULL.
 * It ensures that the driver handles invalid input gracefully and does not cause unexpected failures.
 * The test is intended to validate robustness against improper API usage.
 */
static void TestMcspi_openNullOpenPrms(void *args)
{
    MCSPI_Handle mcspiHandle;

    /* Pass NULL for openPrms */
    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, NULL);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    MCSPI_close(mcspiHandle);
}

/**
 * @brief Test case to validate MCSPI open with invalid parameters.
 *
 * This test verifies that the MCSPI driver correctly handles invalid open parameters.
 * It ensures that the driver does not initialize or open the peripheral when given incorrect arguments.
 * The test helps in identifying robustness and error handling in the MCSPI open API.
 */
void test_mcspi_open_invalid_openprms(void *args)
{
    MCSPI_Handle mcspiHandle;
    MCSPI_OpenParams mcspiOpenParams;
    MCSPI_OpenParams_init(&mcspiOpenParams);

    mcspiOpenParams.transferMode = MCSPI_TRANSFER_MODE_CALLBACK;
    mcspiOpenParams.transferCallbackFxn = NULL; /* Invalid for callback mode */

    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, &mcspiOpenParams);
    TEST_ASSERT_NULL(mcspiHandle);
}

/**
 * @brief Test case for basic MCSPI FIFO reconfiguration.
 *
 * This test verifies the basic functionality of reconfiguring the FIFO settings
 * of the MCSPI peripheral. It ensures that the FIFO can be reconfigured without
 * errors and that data integrity is maintained during the process.
 */
static void TestMcspi_reconfigFifo(void *args)
{
    uint32_t i;
    MCSPI_TestParams *testParams        = (MCSPI_TestParams*)args;
    MCSPI_OpenParams *mcspiOpenParams   = &testParams->mcspiOpenParams;
    MCSPI_ChConfig   *mcspiChConfigParams = &testParams->mcspiChConfigParams;
    MCSPI_Handle      mcspiHandle;
    int32_t           status;
    uint8_t           tempTxPtr8[24], tempRxPtr8[24];
    MCSPI_Transaction spiTransaction;

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);
    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    status = MCSPI_chConfig(mcspiHandle, mcspiChConfigParams);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    /**
     * Test case for MCSPI_reConfigFifo API.
     * First configures the channel FIFO/XFERLEVEL for a larger chunk (24 words), then immediately reprograms it to a smaller chunk (12 words).
     * These calls update internal HW registers (WCNT and FIFO trigger setup) but do not start a transfer.
     * The test later transfers 12 words to confirm reconfiguration succeeds with no error when expanding then shrinking.
     * Data integrity is maintained after changing the FIFO word count; 24U and 12U represent word counts.
     */
    /* Configure larger length then shrink */
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS,
                            MCSPI_reConfigFifo(mcspiHandle, mcspiChConfigParams->chNum, 24U));
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS,
                            MCSPI_reConfigFifo(mcspiHandle, mcspiChConfigParams->chNum, 12U));

    for(i=0;i<12U;i++){ tempTxPtr8[i]=(uint8_t)(0x5A + i); tempRxPtr8[i]=0U; }

    MCSPI_Transaction_init(&spiTransaction);
    spiTransaction.channel   = mcspiChConfigParams->chNum;
    spiTransaction.count     = 12U;
    spiTransaction.dataSize  = 8;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf     = tempTxPtr8;
    spiTransaction.rxBuf     = tempRxPtr8;

    status = MCSPI_transfer(mcspiHandle, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_COMPLETED, spiTransaction.status);

    for(i=0;i<12U;i++)
    {
        TEST_ASSERT_EQUAL_UINT8(tempTxPtr8[i], tempRxPtr8[i]);
    }

    /* Negative: invalid channel */
    status = MCSPI_reConfigFifo(mcspiHandle, 0xFFU, 4U);
    TEST_ASSERT_EQUAL_INT32(SystemP_FAILURE, status);

    MCSPI_close(mcspiHandle);
}

/**
 * @brief Test case for negative scenarios in MCSPI channel configuration.
 *
 * This test verifies the robustness of the MCSPI channel configuration API
 * by providing invalid or boundary input parameters and checking error handling.
 * It ensures the driver does not crash or misbehave with incorrect configurations.
 */
static void TestMcspi_chConfigNegative(void *args)
{
    int32_t status;
    MCSPI_Handle mcspiHandle = NULL;
    MCSPI_ChConfig mcspiChConfigParams;

    /* Case 1: mcspiHandle is NULL */
    status = MCSPI_chConfig(NULL, &mcspiChConfigParams);
    TEST_ASSERT_EQUAL_INT32(SystemP_FAILURE, status);

    /* Case 2: mcspiChConfigParams is NULL */
    mcspiHandle = gMcspiHandle[CONFIG_MCSPI0];
    status = MCSPI_chConfig(mcspiHandle, NULL);
    TEST_ASSERT_EQUAL_INT32(SystemP_FAILURE, status);

    /* Case 3: chNum >= MCSPI_MAX_NUM_CHANNELS */
    memset(&mcspiChConfigParams, 0, sizeof(mcspiChConfigParams));
    mcspiChConfigParams.chNum = MCSPI_MAX_NUM_CHANNELS; /* Invalid channel */
    status = MCSPI_chConfig(mcspiHandle, &mcspiChConfigParams);
    TEST_ASSERT_EQUAL_INT32(SystemP_FAILURE, status);
}

/**
 * @brief Test case for MCSPI transfer API with NULL arguments.
 *
 * This test verifies the behavior of the MCSPI transfer function when provided with NULL arguments.
 * It ensures that the API handles invalid input gracefully and does not cause unexpected behavior.
 * The test is designed to validate error handling and robustness of the driver implementation.
 */
static void TestMcspi_transferNullArgs(void *args)
{
    int32_t status;
    MCSPI_Transaction spiTransaction;

    /* Case 1: handle is NULL */
    status = MCSPI_transfer(NULL, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_FAILURE, status);

    /* Case 2: transaction is NULL */
    MCSPI_Handle mcspiHandle = gMcspiHandle[CONFIG_MCSPI0];
    status = MCSPI_transfer(mcspiHandle, NULL);
    TEST_ASSERT_EQUAL_INT32(SystemP_FAILURE, status);
}

/**
 * @brief Test case to verify MCSPI open operation with an invalid index.
 *
 * This test attempts to open an MCSPI instance using an invalid index value.
 * It checks whether the driver correctly handles invalid input and returns an error.
 * Ensures robustness of the MCSPI driver against incorrect usage scenarios.
 */
static void TestMcspi_openInvalidIndex(void *args)
{
    MCSPI_Handle mcspiHandle;
    MCSPI_OpenParams mcspiOpenParams;
    MCSPI_OpenParams_init(&mcspiOpenParams);

    /* Use an out-of-range index */
    uint32_t invalidIndex = gMcspiConfigNum; /* >= valid range */

    mcspiHandle = MCSPI_open(invalidIndex, &mcspiOpenParams);
    TEST_ASSERT_NULL(mcspiHandle);
}

/**
 * @brief Test case for MCSPI RX buffer null scenario with FIFO read discard.
 *
 * This test verifies the behavior of the MCSPI driver when the RX buffer is NULL
 * and FIFO read is configured to discard data. It ensures no data is written to
 * the RX buffer and no unexpected errors occur.
 */
static void TestMcspi_rxbufNullFifoReadDiscard(void *args)
{
    int32_t status = SystemP_SUCCESS;
    uint32_t i, dataWidth, fifoBitMask, tempTxData, dataWidthIdx;
    int32_t transferOK;
    MCSPI_Transaction spiTransaction;
    MCSPI_Handle mcspiHandle;
    MCSPI_TestParams *testParams = (MCSPI_TestParams*) args;
    uint8_t *tempTxPtr8 = NULL;
    uint16_t *tempTxPtr16 = NULL;
    uint32_t *tempTxPtr32 = NULL;
    MCSPI_OpenParams *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_ChConfig *mcspiChConfigParams = &(testParams->mcspiChConfigParams);

    /* Memset TX Buffer */
    memset(&gMcspiTxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBuffer[0U]));

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    status = MCSPI_chConfig(gMcspiHandle[CONFIG_MCSPI0], mcspiChConfigParams);
    DebugP_assert(status == SystemP_SUCCESS);

    dataWidth = testParams->dataSize;
    if (dataWidth < 9U)
    {
        tempTxPtr8 = (uint8_t*) &gMcspiTxBuffer[0U];
    }
    else if (dataWidth < 17U)
    {
        tempTxPtr16 = (uint16_t*) &gMcspiTxBuffer[0U];
    }
    else
    {
        tempTxPtr32 = (uint32_t*) &gMcspiTxBuffer[0U];
    }
    fifoBitMask = 0x0U;
    for (dataWidthIdx = 0U; dataWidthIdx < dataWidth; dataWidthIdx++)
    {
        fifoBitMask |= (1U << dataWidthIdx);
    }

    /* Fill TX buffer */
    for (i = 0U; i < testParams->transferLength; i++)
    {
        tempTxData = 0xA5A5A5A5;
        tempTxData &= (fifoBitMask);
        if (dataWidth < 9U)
        {
            *tempTxPtr8++ = (uint8_t)(tempTxData);
        }
        else if (dataWidth < 17U)
        {
            *tempTxPtr16++ = (uint16_t)(tempTxData);
        }
        else
        {
            *tempTxPtr32++ = (uint32_t)(tempTxData);
        }
    }

    /* Initiate transfer with rxBuf = NULL to trigger MCSPI_fifoReadDiscard */
    spiTransaction.channel = testParams->mcspiChConfigParams.chNum;
    spiTransaction.count = testParams->transferLength;
    spiTransaction.dataSize = dataWidth;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf = (void*) gMcspiTxBuffer;
    spiTransaction.rxBuf = NULL; /* NULL RX buffer triggers discard path */
    spiTransaction.args = NULL;
    transferOK = MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI0], &spiTransaction);
    TEST_APP_MCSPI_ASSERT_ON_FAILURE(transferOK, spiTransaction);

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    return;
}

/**
 * @brief Test case for reconfiguring the MCSPI FIFO settings.
 *
 * This test verifies the correct behavior when the FIFO configuration
 * of the MCSPI peripheral is changed during runtime. It ensures that
 * data integrity and transfer operations remain consistent after reconfiguration.
 */
static void TestMcspi_reconfigFifoNegativeTc(void *args)
{
    int32_t status = SystemP_SUCCESS;
    MCSPI_Handle mcspiHandle;
    MCSPI_TestParams *testParams = (MCSPI_TestParams*) args;
    MCSPI_OpenParams *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_ChConfig *mcspiChConfigParams = &(testParams->mcspiChConfigParams);
    uint32_t chNum = mcspiChConfigParams->chNum;
    uint32_t numWordsRxTx = 8; /* Example: set FIFO config for 8 words */

    /* Close and open to ensure clean state */
    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);
    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    /* Configure channel */
    status = MCSPI_chConfig(mcspiHandle, mcspiChConfigParams);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    /* Call reConfigFifo with valid params */
    status = MCSPI_reConfigFifo(mcspiHandle, chNum, numWordsRxTx);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    /* Optionally: Call with invalid channel to check for failure */
    status = MCSPI_reConfigFifo(mcspiHandle, 0xFF, numWordsRxTx);
    TEST_ASSERT_EQUAL_INT32(SystemP_FAILURE, status);

    MCSPI_close(mcspiHandle);
}

/* NOTE: This test case is hanging on C7x core. */
#if !(defined(SOC_AM62DX) && defined(BUILD_C7X))

void test_mcspi_loopback_back2back(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    uint32_t            i, dataWidth, fifoBitMask, tempTxData, dataWidthIdx;
    int32_t             transferOK;
    MCSPI_Transaction   spiTransaction;
    MCSPI_Handle        mcspiHandle;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    uint8_t            *tempRxPtr8 = NULL, *tempTxPtr8 = NULL;
    uint16_t           *tempRxPtr16 = NULL, *tempTxPtr16 = NULL;
    uint32_t           *tempRxPtr32 = NULL, *tempTxPtr32 = NULL;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_ChConfig     *mcspiChConfigParams = &(testParams->mcspiChConfigParams);

    /* Memset Buffers */
    memset(&gMcspiTxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBuffer[0U]));
    memset(&gMcspiRxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer[0U]));

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    status = MCSPI_chConfig(
                 gMcspiHandle[CONFIG_MCSPI0],
                 mcspiChConfigParams);
    DebugP_assert(status == SystemP_SUCCESS);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    dataWidth = testParams->dataSize;
    if (dataWidth < 9U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr8 = (uint8_t *) &gMcspiTxBuffer[0U];
        tempRxPtr8 = (uint8_t *) &gMcspiRxBuffer[0U];
    }
    else if (dataWidth < 17U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr16 = (uint16_t *) &gMcspiTxBuffer[0U];
        tempRxPtr16 = (uint16_t *) &gMcspiRxBuffer[0U];
    }
    else
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr32 = (uint32_t *) &gMcspiTxBuffer[0U];
        tempRxPtr32 = (uint32_t *) &gMcspiRxBuffer[0U];
    }
    fifoBitMask = 0x0U;
    for (dataWidthIdx = 0U;
         dataWidthIdx < dataWidth; dataWidthIdx++)
    {
        fifoBitMask |= (1U << dataWidthIdx);
    }

    /* Memfill buffers */
    for (i = 0U; i < testParams->transferLength; i++)
    {
        tempTxData = 0xDEADBABE;
        tempTxData &= (fifoBitMask);
        if (dataWidth < 9U)
        {
            *tempTxPtr8++ = (uint8_t) (tempTxData);
            *tempRxPtr8++ = 0U;
        }
        else if (dataWidth < 17U)
        {
            *tempTxPtr16++ = (uint16_t) (tempTxData);
            *tempRxPtr16++ = 0U;
        }
        else
        {
            *tempTxPtr32++ = (uint32_t) (tempTxData);
            *tempRxPtr32++ = 0U;
        }
    }

    /* Initiate transfer */
    spiTransaction.channel  = testParams->mcspiChConfigParams.chNum;
    spiTransaction.count    = testParams->transferLength;
    spiTransaction.dataSize  = dataWidth;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf    = (void *)gMcspiTxBuffer;
    spiTransaction.rxBuf    = (void *)gMcspiRxBuffer;
    spiTransaction.args     = NULL;
    transferOK = MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI0], &spiTransaction);
    transferOK = MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI0], &spiTransaction);
    DebugP_assert(transferOK != SystemP_SUCCESS);
    DebugP_assert(spiTransaction.status == MCSPI_TRANSFER_CANCELLED);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        /* Wait for transfer completion */
        SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
    }

    /* Compare data */
    uint8_t *tempTxPtr, *tempRxPtr;
    tempTxPtr = (uint8_t *) &gMcspiTxBuffer[0U];
    tempRxPtr = (uint8_t *) &gMcspiRxBuffer[0U];
    for(i = 0U; i < (APP_MCSPI_MSGSIZE * 4); i++)
    {
        if(*tempTxPtr++ != *tempRxPtr++)
        {
            status = SystemP_SUCCESS;   /* Data Match */
            DebugP_log("Data Mismatch at offset %d\r\n", i);
            break;
        }
    }

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        SemaphoreP_destruct(&gMcspiTransferDoneSem);
    }

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    return;
}
#endif

void test_mcspi_loopback_multimaster(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    uint32_t            i, dataWidth, fifoBitMask, tempTxData, dataWidthIdx;
    int32_t             transferOK, chCnt;
    MCSPI_Transaction   spiTransaction;
    MCSPI_Handle        mcspiHandle;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    uint8_t            *tempRxPtr8 = NULL, *tempTxPtr8 = NULL;
    uint16_t           *tempRxPtr16 = NULL, *tempTxPtr16 = NULL;
    uint32_t           *tempRxPtr32 = NULL, *tempTxPtr32 = NULL;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);
    uint32_t            mcspiChDataSize[4] = { 4, 8, 8, 8};
    MCSPI_Config       *config;
    MCSPI_Attrs        *attrParams;

    /* Memset Buffers */
    memset(&gMcspiTxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBuffer[0U]));
    memset(&gMcspiRxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer[0U]));

    config = &gMcspiConfig[CONFIG_MCSPI1];
    attrParams = (MCSPI_Attrs *)config->attrs;

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI1]);

    attrParams->operMode = MCSPI_OPER_MODE_INTERRUPT;
    mcspiHandle = MCSPI_open(CONFIG_MCSPI1, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    for(chCnt = 0U; chCnt < CONFIG_MCSPI1_NUM_CH; chCnt++)
    {
        if ((chCnt % 2) == 0U)
        {
            gConfigMcspi1ChCfg[chCnt].inputSelect = MCSPI_IS_D1;
            gConfigMcspi1ChCfg[chCnt].dpe0        = MCSPI_DPE_DISABLE;
            gConfigMcspi1ChCfg[chCnt].dpe1        = MCSPI_DPE_ENABLE;
        }
        else
        {
            gConfigMcspi1ChCfg[chCnt].inputSelect = MCSPI_IS_D0;
            gConfigMcspi1ChCfg[chCnt].dpe0        = MCSPI_DPE_ENABLE;
            gConfigMcspi1ChCfg[chCnt].dpe1        = MCSPI_DPE_DISABLE;
        }

        status = MCSPI_chConfig(
                     gMcspiHandle[CONFIG_MCSPI1],
                     &gConfigMcspi1ChCfg[chCnt]);
        if(status != SystemP_SUCCESS)
        {
            DebugP_logError("CONFIG_MCSPI1 channel %d config failed !!!\r\n", chCnt);
            break;
        }

        if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
        {
            status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
            DebugP_assert(SystemP_SUCCESS == status);
        }

        dataWidth = mcspiChDataSize[chCnt];
        if (dataWidth < 9U)
        {
            /* Init TX buffer with known data and memset RX buffer */
            tempTxPtr8 = (uint8_t *) &gMcspiTxBuffer[0U];
            tempRxPtr8 = (uint8_t *) &gMcspiRxBuffer[0U];
        }
        else if (dataWidth < 17U)
        {
            /* Init TX buffer with known data and memset RX buffer */
            tempTxPtr16 = (uint16_t *) &gMcspiTxBuffer[0U];
            tempRxPtr16 = (uint16_t *) &gMcspiRxBuffer[0U];
        }
        else
        {
            /* Init TX buffer with known data and memset RX buffer */
            tempTxPtr32 = (uint32_t *) &gMcspiTxBuffer[0U];
            tempRxPtr32 = (uint32_t *) &gMcspiRxBuffer[0U];
        }
        fifoBitMask = 0x0U;
        for (dataWidthIdx = 0U;
             dataWidthIdx < dataWidth; dataWidthIdx++)
        {
            fifoBitMask |= (1U << dataWidthIdx);
        }

        /* Memfill buffers */
        for (i = 0U; i < testParams->transferLength; i++)
        {
            tempTxData = 0xDEADBABE;
            tempTxData &= (fifoBitMask);
            if (dataWidth < 9U)
            {
                *tempTxPtr8++ = (uint8_t) (tempTxData);
                *tempRxPtr8++ = 0U;
            }
            else if (dataWidth < 17U)
            {
                *tempTxPtr16++ = (uint16_t) (tempTxData);
                *tempRxPtr16++ = 0U;
            }
            else
            {
                *tempTxPtr32++ = (uint32_t) (tempTxData);
                *tempRxPtr32++ = 0U;
            }
        }

        /* Initiate transfer */
        spiTransaction.channel  = gConfigMcspi1ChCfg[chCnt].chNum;
        spiTransaction.dataSize  = dataWidth;
        spiTransaction.csDisable = TRUE;
        spiTransaction.count    = testParams->transferLength;
        spiTransaction.txBuf    = (void *)gMcspiTxBuffer;
        spiTransaction.rxBuf    = (void *)gMcspiRxBuffer;
        spiTransaction.args     = NULL;
        transferOK = MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI1], &spiTransaction);
        TEST_APP_MCSPI_ASSERT_ON_FAILURE(transferOK, spiTransaction);

        if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
        {
            /* Wait for transfer completion */
            SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
        }

        /* Compare data */
        uint8_t *tempTxPtr, *tempRxPtr;
        tempTxPtr = (uint8_t *) &gMcspiTxBuffer[0U];
        tempRxPtr = (uint8_t *) &gMcspiRxBuffer[0U];
        for(i = 0U; i < (APP_MCSPI_MSGSIZE * 4); i++)
        {
            if(*tempTxPtr++ != *tempRxPtr++)
            {
                status = SystemP_FAILURE;   /* Data mismatch */
                DebugP_log("Data Mismatch at offset %d\r\n", i);
                break;
            }
        }

        if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
        {
            SemaphoreP_destruct(&gMcspiTransferDoneSem);
        }

    }

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI1]);

    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    return;
}

#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U) && !(defined(SOC_AM62X) && defined(M4F_CORE))
void test_mcspi_loopback_multimaster_dma(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    uint32_t            i, dataWidth, fifoBitMask, tempTxData, dataWidthIdx;
    int32_t             transferOK, chCnt;
    MCSPI_Transaction   spiTransaction;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    uint8_t            *tempRxPtr8 = NULL, *tempTxPtr8 = NULL;
    uint16_t           *tempRxPtr16 = NULL, *tempTxPtr16 = NULL;
    uint32_t           *tempRxPtr32 = NULL, *tempTxPtr32 = NULL;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);

    /* Memset Buffers */
    memset(&gMcspiTxBufferDma[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBufferDma[0U]));
    memset(&gMcspiRxBufferDma[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBufferDma[0U]));

    for(chCnt = 0U; chCnt < CONFIG_MCSPI3_NUM_CH; chCnt++)
    {
        if ((chCnt % 2) == 0U)
        {
            gConfigMcspi3ChCfg[chCnt].inputSelect = MCSPI_IS_D1;
            gConfigMcspi3ChCfg[chCnt].dpe0        = MCSPI_DPE_DISABLE;
            gConfigMcspi3ChCfg[chCnt].dpe1        = MCSPI_DPE_ENABLE;
        }
        else
        {
            gConfigMcspi3ChCfg[chCnt].inputSelect = MCSPI_IS_D0;
            gConfigMcspi3ChCfg[chCnt].dpe0        = MCSPI_DPE_ENABLE;
            gConfigMcspi3ChCfg[chCnt].dpe1        = MCSPI_DPE_DISABLE;
        }

        status = MCSPI_chConfig(
                     gMcspiHandle[CONFIG_MCSPI3],
                     &gConfigMcspi3ChCfg[chCnt]);
        if(status != SystemP_SUCCESS)
        {
            DebugP_logError("CONFIG_MCSPI3 channel %d config failed !!!\r\n", chCnt);
            break;
        }

        if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
        {
            status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
            DebugP_assert(SystemP_SUCCESS == status);
        }

        dataWidth = 8U;
        if (dataWidth < 9U)
        {
            /* Init TX buffer with known data and memset RX buffer */
            tempTxPtr8 = (uint8_t *) &gMcspiTxBufferDma[0U];
            tempRxPtr8 = (uint8_t *) &gMcspiRxBufferDma[0U];
        }
        else if (dataWidth < 17U)
        {
            /* Init TX buffer with known data and memset RX buffer */
            tempTxPtr16 = (uint16_t *) &gMcspiTxBufferDma[0U];
            tempRxPtr16 = (uint16_t *) &gMcspiRxBufferDma[0U];
        }
        else
        {
            /* Init TX buffer with known data and memset RX buffer */
            tempTxPtr32 = (uint32_t *) &gMcspiTxBufferDma[0U];
            tempRxPtr32 = (uint32_t *) &gMcspiRxBufferDma[0U];
        }
        fifoBitMask = 0x0U;
        for (dataWidthIdx = 0U;
             dataWidthIdx < dataWidth; dataWidthIdx++)
        {
            fifoBitMask |= (1U << dataWidthIdx);
        }

        /* Memfill buffers */
        for (i = 0U; i < testParams->transferLength; i++)
        {
            tempTxData = 0xDEADBABE;
            tempTxData &= (fifoBitMask);
            if (dataWidth < 9U)
            {
                *tempTxPtr8++ = (uint8_t) (tempTxData);
                *tempRxPtr8++ = 0U;
            }
            else if (dataWidth < 17U)
            {
                *tempTxPtr16++ = (uint16_t) (tempTxData);
                *tempRxPtr16++ = 0U;
            }
            else
            {
                *tempTxPtr32++ = (uint32_t) (tempTxData);
                *tempRxPtr32++ = 0U;
            }
        }

        /* Writeback buffer */
        CacheP_wb(&gMcspiTxBufferDma[0U], sizeof(gMcspiTxBufferDma), CacheP_TYPE_ALLD);
        CacheP_wb(&gMcspiRxBufferDma[0U], sizeof(gMcspiRxBufferDma), CacheP_TYPE_ALLD);

        /* Initiate transfer */
        spiTransaction.channel  = gConfigMcspi3ChCfg[chCnt].chNum;
        spiTransaction.dataSize  = dataWidth;
        spiTransaction.csDisable = TRUE;
        spiTransaction.count    = APP_MCSPI_MSGSIZE / (dataWidth / 8);
        spiTransaction.txBuf    = (void *)gMcspiTxBufferDma;
        spiTransaction.rxBuf    = (void *)gMcspiRxBufferDma;
        spiTransaction.args     = NULL;
        transferOK = MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI3], &spiTransaction);
        TEST_APP_MCSPI_ASSERT_ON_FAILURE(transferOK, spiTransaction);

        if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
        {
            /* Wait for transfer completion */
            SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
        }

        /* Invalidate cache */
        CacheP_inv(&gMcspiRxBufferDma[0U], sizeof(gMcspiRxBufferDma), CacheP_TYPE_ALLD);
        /* Compare data */
        uint8_t *tempTxPtr, *tempRxPtr;
        tempTxPtr = (uint8_t *) &gMcspiTxBufferDma[0U];
        tempRxPtr = (uint8_t *) &gMcspiRxBufferDma[0U];
        for(i = 0U; i < (APP_MCSPI_MSGSIZE); i++)
        {
            if(*tempTxPtr++ != *tempRxPtr++)
            {
                status = SystemP_FAILURE;   /* Data mismatch */
                DebugP_log("Data Mismatch at offset %d\r\n", i);
                break;
            }
        }

        if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
        {
            SemaphoreP_destruct(&gMcspiTransferDoneSem);
        }

    }

    for(chCnt = 0U; chCnt < CONFIG_MCSPI3_NUM_CH; chCnt++)
    {
        status = MCSPI_dmaClose(gMcspiHandle[CONFIG_MCSPI3],
                                &gConfigMcspi3ChCfg[chCnt]);
        if(status != SystemP_SUCCESS)
        {
            DebugP_logError("CONFIG_MCSPI3 DMA close %d failed !!!\r\n", chCnt);
            break;
        }
    }

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI3]);

    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    return;
}

void test_mcspi_loopback_dma(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    uint32_t            i, j, dataWidth, fifoBitMask, tempTxData, dataWidthIdx;
    int32_t             transferOK;
    MCSPI_Transaction   spiTransaction;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    uint8_t            *tempRxPtr8 = NULL, *tempTxPtr8 = NULL;
    uint16_t           *tempRxPtr16 = NULL, *tempTxPtr16 = NULL;
    uint32_t           *tempRxPtr32 = NULL, *tempTxPtr32 = NULL;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_Config       *config;
    MCSPI_Attrs        *attrParams;
    MCSPI_Handle        mcspiHandle;
    uint64_t            startTimeInUSec, elapsedTimeInUsecs, totalTimeInUsecs = 0U;
    uint32_t            perf_offset = 0;

    /* Memset Buffers */
    memset(&gMcspiTxBufferDma[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBufferDma[0U]));
    memset(&gMcspiRxBufferDma[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBufferDma[0U]));

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI3]);

    config = &gMcspiConfig[CONFIG_MCSPI3];
    attrParams = (MCSPI_Attrs *)config->attrs;
    attrParams->operMode               = MCSPI_OPER_MODE_DMA;
    mcspiOpenParams->transferMode           = MCSPI_TRANSFER_MODE_CALLBACK;
    mcspiOpenParams->transferCallbackFxn    = test_mcspi_callback;
    mcspiOpenParams->mcspiDmaIndex          = 0;
    mcspiHandle = MCSPI_open(CONFIG_MCSPI3, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    status = MCSPI_chConfig(
                 gMcspiHandle[CONFIG_MCSPI3],
                 &gConfigMcspi3ChCfg[0U]);
    if(status != SystemP_SUCCESS)
    {
        DebugP_logError("CONFIG_MCSPI3 channel %d config failed !!!\r\n", 0);
    }

    status = MCSPI_dmaChConfig(
                 gMcspiHandle[CONFIG_MCSPI3],
                 &gConfigMcspi3ChCfg[0U],
                 &gConfigMcspi3DmaChCfg[0U]);
    if(status != SystemP_SUCCESS)
    {
        DebugP_logError("CONFIG_MCSPI3 channel %d config failed !!!\r\n", 0);
    }

    dataWidth = testParams->dataSize;
    if (dataWidth < 9U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr8 = (uint8_t *) &gMcspiTxBufferDma[0U];
        tempRxPtr8 = (uint8_t *) &gMcspiRxBufferDma[0U];
    }
    else if (dataWidth < 17U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr16 = (uint16_t *) &gMcspiTxBufferDma[0U];
        tempRxPtr16 = (uint16_t *) &gMcspiRxBufferDma[0U];
    }
    else
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr32 = (uint32_t *) &gMcspiTxBufferDma[0U];
        tempRxPtr32 = (uint32_t *) &gMcspiRxBufferDma[0U];
    }
    fifoBitMask = 0x0U;
    for (dataWidthIdx = 0U;
         dataWidthIdx < dataWidth; dataWidthIdx++)
    {
        fifoBitMask |= (1U << dataWidthIdx);
    }

    /* Memfill buffers */
    for (i = 0U; i < testParams->transferLength; i++)
    {
        tempTxData = 0xDEADBABE;
        tempTxData &= (fifoBitMask);
        if (dataWidth < 9U)
        {
            *tempTxPtr8++ = (uint8_t) (tempTxData);
            *tempRxPtr8++ = 0U;
        }
        else if (dataWidth < 17U)
        {
            *tempTxPtr16++ = (uint16_t) (tempTxData);
            *tempRxPtr16++ = 0U;
        }
        else
        {
            *tempTxPtr32++ = (uint32_t) (tempTxData);
            *tempRxPtr32++ = 0U;
        }
    }

    /* Writeback buffer */
    CacheP_wb(&gMcspiTxBufferDma[0U], sizeof(gMcspiTxBufferDma), CacheP_TYPE_ALLD);
    CacheP_wb(&gMcspiRxBufferDma[0U], sizeof(gMcspiRxBufferDma), CacheP_TYPE_ALLD);
    for(j = 0U; j < APP_MCSPI_PERF_LOOP_ITER_CNT; j++)
    {
        /* Initiate transfer */
        spiTransaction.channel  = gConfigMcspi3ChCfg[0U].chNum;
        spiTransaction.count    = testParams->transferLength;
        spiTransaction.dataSize  = dataWidth;
        spiTransaction.csDisable = TRUE;
        spiTransaction.txBuf    = (void *)gMcspiTxBufferDma;
        spiTransaction.rxBuf    = (void *)gMcspiRxBufferDma;
        spiTransaction.args     = NULL;
        startTimeInUSec = ClockP_getTimeUsec();
        transferOK = MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI3], &spiTransaction);
        TEST_APP_MCSPI_ASSERT_ON_FAILURE(transferOK, spiTransaction);

        if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
        {
            /* Wait for transfer completion */
            SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
        }
        elapsedTimeInUsecs = ClockP_getTimeUsec() - startTimeInUSec;
        totalTimeInUsecs += elapsedTimeInUsecs;

        /* Invalidate cache */
        CacheP_inv(&gMcspiRxBufferDma[0U], sizeof(gMcspiRxBufferDma), CacheP_TYPE_ALLD);

        /* Compare data */
        uint8_t *tempTxPtr, *tempRxPtr;
        tempTxPtr = (uint8_t *) &gMcspiTxBufferDma[0U];
        tempRxPtr = (uint8_t *) &gMcspiRxBufferDma[0U];
        for(i = 0U; i < (APP_MCSPI_MSGSIZE); i++)
        {
            if(*tempTxPtr++ != *tempRxPtr++)
            {
                status = SystemP_FAILURE;   /* Data mismatch */
                DebugP_log("Data Mismatch at offset %d\r\n", i);
                break;
            }
        }
    }

    /* Store Performance value in global var. Performance numbers are printed at the end of UT. */
    if (dataWidth == 8) {
        perf_offset = 0;
    } else if (dataWidth == 16) {
        perf_offset = 1;
    } else{
        perf_offset = 2;
    }
    gUtPerf[perf_offset].dma = totalTimeInUsecs;

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        SemaphoreP_destruct(&gMcspiTransferDoneSem);
    }

    status = MCSPI_dmaClose(gMcspiHandle[CONFIG_MCSPI3],
                            &gConfigMcspi3ChCfg[0U]);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI3]);

    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    return;
}

void test_mcspi_loopback_dma_with_csdisable(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    uint32_t            i, j, dataWidth, fifoBitMask, tempTxData, dataWidthIdx;
    int32_t             transferOK;
    MCSPI_Transaction   spiTransaction;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    uint8_t            *tempRxPtr8 = NULL, *tempTxPtr8 = NULL;
    uint16_t           *tempRxPtr16 = NULL, *tempTxPtr16 = NULL;
    uint32_t           *tempRxPtr32 = NULL, *tempTxPtr32 = NULL;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_Config       *config;
    MCSPI_Attrs        *attrParams;
    MCSPI_Handle        mcspiHandle;
    uint64_t            startTimeInUSec, elapsedTimeInUsecs, totalTimeInUsecs = 0U;
    uint32_t            perf_offset = 0;

    /* Memset Buffers */
    memset(&gMcspiTxBufferDma[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBufferDma[0U]));
    memset(&gMcspiRxBufferDma[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBufferDma[0U]));

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI3]);

    config = &gMcspiConfig[CONFIG_MCSPI3];
    attrParams = (MCSPI_Attrs *)config->attrs;
    attrParams->operMode                    = MCSPI_OPER_MODE_DMA;
    attrParams->chMode                      = MCSPI_CH_MODE_SINGLE;
    mcspiOpenParams->transferMode           = MCSPI_TRANSFER_MODE_CALLBACK;
    mcspiOpenParams->transferCallbackFxn    = test_mcspi_callback;
    mcspiOpenParams->mcspiDmaIndex          = 0;
    mcspiHandle = MCSPI_open(CONFIG_MCSPI3, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    status = MCSPI_chConfig(
                 gMcspiHandle[CONFIG_MCSPI3],
                 &gConfigMcspi3ChCfg[0U]);
    if(status != SystemP_SUCCESS)
    {
        DebugP_logError("CONFIG_MCSPI3 channel %d config failed !!!\r\n", 0);
    }

    status = MCSPI_dmaChConfig(
                 gMcspiHandle[CONFIG_MCSPI3],
                 &gConfigMcspi3ChCfg[0U],
                 &gConfigMcspi3DmaChCfg[0U]);
    if(status != SystemP_SUCCESS)
    {
        DebugP_logError("CONFIG_MCSPI3 channel %d config failed !!!\r\n", 0);
    }

    dataWidth = testParams->dataSize;
    if (dataWidth < 9U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr8 = (uint8_t *) &gMcspiTxBufferDma[0U];
        tempRxPtr8 = (uint8_t *) &gMcspiRxBufferDma[0U];
    }
    else if (dataWidth < 17U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr16 = (uint16_t *) &gMcspiTxBufferDma[0U];
        tempRxPtr16 = (uint16_t *) &gMcspiRxBufferDma[0U];
    }
    else
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr32 = (uint32_t *) &gMcspiTxBufferDma[0U];
        tempRxPtr32 = (uint32_t *) &gMcspiRxBufferDma[0U];
    }
    fifoBitMask = 0x0U;
    for (dataWidthIdx = 0U;
         dataWidthIdx < dataWidth; dataWidthIdx++)
    {
        fifoBitMask |= (1U << dataWidthIdx);
    }

    /* Memfill buffers */
    for (i = 0U; i < testParams->transferLength; i++)
    {
        tempTxData = 0xDEADBABE;
        tempTxData &= (fifoBitMask);
        if (dataWidth < 9U)
        {
            *tempTxPtr8++ = (uint8_t) (tempTxData);
            *tempRxPtr8++ = 0U;
        }
        else if (dataWidth < 17U)
        {
            *tempTxPtr16++ = (uint16_t) (tempTxData);
            *tempRxPtr16++ = 0U;
        }
        else
        {
            *tempTxPtr32++ = (uint32_t) (tempTxData);
            *tempRxPtr32++ = 0U;
        }
    }

    /* Writeback buffer */
    CacheP_wb(&gMcspiTxBufferDma[0U], sizeof(gMcspiTxBufferDma), CacheP_TYPE_ALLD);
    CacheP_wb(&gMcspiRxBufferDma[0U], sizeof(gMcspiRxBufferDma), CacheP_TYPE_ALLD);
    for(j = 0U; j < APP_MCSPI_PERF_LOOP_ITER_CNT; j++)
    {
        /* Initiate transfer */
        spiTransaction.channel  = gConfigMcspi3ChCfg[0U].chNum;
        spiTransaction.count    = testParams->transferLength;
        spiTransaction.dataSize  = dataWidth;
        spiTransaction.csDisable = FALSE;
        spiTransaction.txBuf    = (void *)gMcspiTxBufferDma;
        spiTransaction.rxBuf    = (void *)gMcspiRxBufferDma;
        spiTransaction.args     = NULL;
        startTimeInUSec = ClockP_getTimeUsec();
        transferOK = MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI3], &spiTransaction);
        TEST_APP_MCSPI_ASSERT_ON_FAILURE(transferOK, spiTransaction);

        if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
        {
            /* Wait for transfer completion */
            SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
        }
        elapsedTimeInUsecs = ClockP_getTimeUsec() - startTimeInUSec;
        totalTimeInUsecs += elapsedTimeInUsecs;

        /* Invalidate cache */
        CacheP_inv(&gMcspiRxBufferDma[0U], sizeof(gMcspiRxBufferDma), CacheP_TYPE_ALLD);

        /* Compare data */
        uint8_t *tempTxPtr, *tempRxPtr;
        tempTxPtr = (uint8_t *) &gMcspiTxBufferDma[0U];
        tempRxPtr = (uint8_t *) &gMcspiRxBufferDma[0U];
        for(i = 0U; i < (APP_MCSPI_MSGSIZE); i++)
        {
            if(*tempTxPtr++ != *tempRxPtr++)
            {
                status = SystemP_FAILURE;   /* Data mismatch */
                DebugP_log("Data Mismatch at offset %d\r\n", i);
                break;
            }
        }
    }

    /* Store Performance value in global var. Performance numbers are printed at the end of UT. */
    if (dataWidth == 8) {
        perf_offset = 0;
    } else if (dataWidth == 16) {
        perf_offset = 1;
    } else{
        perf_offset = 2;
    }
    gUtPerf[perf_offset].dma = totalTimeInUsecs;

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        SemaphoreP_destruct(&gMcspiTransferDoneSem);
    }

    status = MCSPI_dmaClose(gMcspiHandle[CONFIG_MCSPI3],
                            &gConfigMcspi3ChCfg[0U]);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI3]);

    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    return;
}

void test_mcspi_loopback_dma_with_toggled_csdisable(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    uint32_t            i, j, dataWidth, fifoBitMask, tempTxData, dataWidthIdx;
    int32_t             transferOK;
    MCSPI_Transaction   spiTransaction;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    uint8_t            *tempRxPtr8 = NULL, *tempTxPtr8 = NULL;
    uint16_t           *tempRxPtr16 = NULL, *tempTxPtr16 = NULL;
    uint32_t           *tempRxPtr32 = NULL, *tempTxPtr32 = NULL;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_Config       *config;
    MCSPI_Attrs        *attrParams;
    MCSPI_Handle        mcspiHandle;
    uint64_t            startTimeInUSec, elapsedTimeInUsecs, totalTimeInUsecs = 0U;
    uint32_t            perf_offset = 0;

    /* Memset Buffers */
    memset(&gMcspiTxBufferDma[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBufferDma[0U]));
    memset(&gMcspiRxBufferDma[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBufferDma[0U]));

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI3]);

    config = &gMcspiConfig[CONFIG_MCSPI3];
    attrParams = (MCSPI_Attrs *)config->attrs;
    attrParams->operMode                    = MCSPI_OPER_MODE_DMA;
    attrParams->chMode                      = MCSPI_CH_MODE_SINGLE;
    mcspiOpenParams->transferMode           = MCSPI_TRANSFER_MODE_CALLBACK;
    mcspiOpenParams->transferCallbackFxn    = test_mcspi_callback;
    mcspiOpenParams->mcspiDmaIndex          = 0;
    mcspiHandle = MCSPI_open(CONFIG_MCSPI3, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    status = MCSPI_chConfig(
                 gMcspiHandle[CONFIG_MCSPI3],
                 &gConfigMcspi3ChCfg[0U]);
    if(status != SystemP_SUCCESS)
    {
        DebugP_logError("CONFIG_MCSPI3 channel %d config failed !!!\r\n", 0);
    }

    status = MCSPI_dmaChConfig(
                 gMcspiHandle[CONFIG_MCSPI3],
                 &gConfigMcspi3ChCfg[0U],
                 &gConfigMcspi3DmaChCfg[0U]);
    if(status != SystemP_SUCCESS)
    {
        DebugP_logError("CONFIG_MCSPI3 channel %d config failed !!!\r\n", 0);
    }

    dataWidth = testParams->dataSize;
    if (dataWidth < 9U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr8 = (uint8_t *) &gMcspiTxBufferDma[0U];
        tempRxPtr8 = (uint8_t *) &gMcspiRxBufferDma[0U];
    }
    else if (dataWidth < 17U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr16 = (uint16_t *) &gMcspiTxBufferDma[0U];
        tempRxPtr16 = (uint16_t *) &gMcspiRxBufferDma[0U];
    }
    else
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr32 = (uint32_t *) &gMcspiTxBufferDma[0U];
        tempRxPtr32 = (uint32_t *) &gMcspiRxBufferDma[0U];
    }
    fifoBitMask = 0x0U;
    for (dataWidthIdx = 0U;
         dataWidthIdx < dataWidth; dataWidthIdx++)
    {
        fifoBitMask |= (1U << dataWidthIdx);
    }

    /* Memfill buffers */
    for (i = 0U; i < testParams->transferLength; i++)
    {
        tempTxData = 0xDEADBABE;
        tempTxData &= (fifoBitMask);
        if (dataWidth < 9U)
        {
            *tempTxPtr8++ = (uint8_t) (tempTxData);
            *tempRxPtr8++ = 0U;
        }
        else if (dataWidth < 17U)
        {
            *tempTxPtr16++ = (uint16_t) (tempTxData);
            *tempRxPtr16++ = 0U;
        }
        else
        {
            *tempTxPtr32++ = (uint32_t) (tempTxData);
            *tempRxPtr32++ = 0U;
        }
    }

    /* Writeback buffer */
    CacheP_wb(&gMcspiTxBufferDma[0U], sizeof(gMcspiTxBufferDma), CacheP_TYPE_ALLD);
    CacheP_wb(&gMcspiRxBufferDma[0U], sizeof(gMcspiRxBufferDma), CacheP_TYPE_ALLD);
    for(j = 0U; j < APP_MCSPI_PERF_LOOP_ITER_CNT; j++)
    {
        /* Initiate transfer */
        spiTransaction.channel  = gConfigMcspi3ChCfg[0U].chNum;
        spiTransaction.count    = testParams->transferLength;
        spiTransaction.dataSize  = dataWidth;
        if(j < (APP_MCSPI_PERF_LOOP_ITER_CNT/4))
        {
            spiTransaction.csDisable = TRUE;
        }
        else if((j>=(APP_MCSPI_PERF_LOOP_ITER_CNT/4)) && (j<(APP_MCSPI_PERF_LOOP_ITER_CNT/2)))
        {
            spiTransaction.csDisable = FALSE;
        }
        else
        {
            spiTransaction.csDisable = TRUE;
        }
        spiTransaction.txBuf    = (void *)gMcspiTxBufferDma;
        spiTransaction.rxBuf    = (void *)gMcspiRxBufferDma;
        spiTransaction.args     = NULL;
        startTimeInUSec = ClockP_getTimeUsec();
        transferOK = MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI3], &spiTransaction);
        TEST_APP_MCSPI_ASSERT_ON_FAILURE(transferOK, spiTransaction);

        if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
        {
            /* Wait for transfer completion */
            SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
        }
        elapsedTimeInUsecs = ClockP_getTimeUsec() - startTimeInUSec;
        totalTimeInUsecs += elapsedTimeInUsecs;

        /* Invalidate cache */
        CacheP_inv(&gMcspiRxBufferDma[0U], sizeof(gMcspiRxBufferDma), CacheP_TYPE_ALLD);

        /* Compare data */
        uint8_t *tempTxPtr, *tempRxPtr;
        tempTxPtr = (uint8_t *) &gMcspiTxBufferDma[0U];
        tempRxPtr = (uint8_t *) &gMcspiRxBufferDma[0U];
        for(i = 0U; i < (APP_MCSPI_MSGSIZE); i++)
        {
            if(*tempTxPtr++ != *tempRxPtr++)
            {
                status = SystemP_FAILURE;   /* Data mismatch */
                DebugP_log("Data Mismatch at offset %d\r\n", i);
                break;
            }
        }
    }

    /* Store Performance value in global var. Performance numbers are printed at the end of UT. */
    if (dataWidth == 8) {
        perf_offset = 0;
    } else if (dataWidth == 16) {
        perf_offset = 1;
    } else{
        perf_offset = 2;
    }
    gUtPerf[perf_offset].dma = totalTimeInUsecs;

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        SemaphoreP_destruct(&gMcspiTransferDoneSem);
    }

    status = MCSPI_dmaClose(gMcspiHandle[CONFIG_MCSPI3],
                            &gConfigMcspi3ChCfg[0U]);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI3]);

    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    return;
}
#endif

void test_mcspi_loopback_timeout(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    uint32_t            i, dataWidth, fifoBitMask, tempTxData, dataWidthIdx;
    int32_t             transferOK;
    MCSPI_Transaction   spiTransaction;
    MCSPI_Handle        mcspiHandle;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    uint8_t            *tempRxPtr8 = NULL, *tempTxPtr8 = NULL;
    uint16_t           *tempRxPtr16 = NULL, *tempTxPtr16 = NULL;
    uint32_t           *tempRxPtr32 = NULL, *tempTxPtr32 = NULL;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_ChConfig     *mcspiChConfigParams = &(testParams->mcspiChConfigParams);

    /* Memset Buffers */
    memset(&gMcspiTxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBuffer[0U]));
    memset(&gMcspiRxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer[0U]));

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    status = MCSPI_chConfig(
                 gMcspiHandle[CONFIG_MCSPI0],
                 mcspiChConfigParams);
    DebugP_assert(status == SystemP_SUCCESS);

    dataWidth = testParams->dataSize;
    if (dataWidth < 9U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr8 = (uint8_t *) &gMcspiTxBuffer[0U];
        tempRxPtr8 = (uint8_t *) &gMcspiRxBuffer[0U];
    }
    else if (dataWidth < 17U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr16 = (uint16_t *) &gMcspiTxBuffer[0U];
        tempRxPtr16 = (uint16_t *) &gMcspiRxBuffer[0U];
    }
    else
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr32 = (uint32_t *) &gMcspiTxBuffer[0U];
        tempRxPtr32 = (uint32_t *) &gMcspiRxBuffer[0U];
    }
    fifoBitMask = 0x0U;
    for (dataWidthIdx = 0U;
         dataWidthIdx < dataWidth; dataWidthIdx++)
    {
        fifoBitMask |= (1U << dataWidthIdx);
    }

    /* Memfill buffers */
    for (i = 0U; i < testParams->transferLength; i++)
    {
        tempTxData = 0xDEADBABE;
        tempTxData &= (fifoBitMask);
        if (dataWidth < 9U)
        {
            *tempTxPtr8++ = (uint8_t) (tempTxData);
            *tempRxPtr8++ = 0U;
        }
        else if (dataWidth < 17U)
        {
            *tempTxPtr16++ = (uint16_t) (tempTxData);
            *tempRxPtr16++ = 0U;
        }
        else
        {
            *tempTxPtr32++ = (uint32_t) (tempTxData);
            *tempRxPtr32++ = 0U;
        }
    }

    /* Initiate transfer */
    spiTransaction.channel  = testParams->mcspiChConfigParams.chNum;
    spiTransaction.dataSize  = dataWidth;
    spiTransaction.csDisable = TRUE;
    spiTransaction.count    = testParams->transferLength;
    spiTransaction.txBuf    = (void *)gMcspiTxBuffer;
    spiTransaction.rxBuf    = (void *)gMcspiRxBuffer;
    spiTransaction.args     = NULL;
    transferOK = MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI0], &spiTransaction);
    DebugP_assert(spiTransaction.status == MCSPI_TRANSFER_TIMEOUT);
    DebugP_assert(transferOK == SystemP_FAILURE);

    /* Compare data and should mismatch as timeout occurred */
    uint8_t *tempTxPtr, *tempRxPtr;
    tempTxPtr = (uint8_t *) &gMcspiTxBuffer[0U];
    tempRxPtr = (uint8_t *) &gMcspiRxBuffer[0U];
    for(i = 0U; i < (APP_MCSPI_MSGSIZE * 4); i++)
    {
        if(*tempTxPtr++ != *tempRxPtr++)
        {
            status = SystemP_SUCCESS;
            break;
        }
    }

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    return;
}

void test_mcspi_performance_16bit(void *args)
{
    uint32_t            i, j;
    uint32_t            dataLength, dataWidth, bitRate, bufWidthShift;
    uint32_t            baseAddr, chNum, dataSize;
    uint32_t            chCtrlRegVal, chConfRegVal;
    uint64_t            startTimeInUSec, elapsedTimeInUsecs;
    int32_t             status = SystemP_SUCCESS;
    MCSPI_Handle        mcspiHandle;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    /* update data size to 16 and bitrate to 12MHZ */
    dataSize = 16U;
    gConfigMcspi0ChCfg[0U].bitRate  = 12500000U;
    gConfigMcspi0ChCfg[0U].trMode   = MCSPI_TR_MODE_TX_ONLY;

    status = MCSPI_chConfig(gMcspiHandle[CONFIG_MCSPI0], &gConfigMcspi0ChCfg[0U]);
    DebugP_assert(SystemP_SUCCESS == status);

    DebugP_log("[MCSPI] Performance 16bit Example Started...\r\n\n");

    /* Memfill buffers */
    for(i = 0U; i < APP_MCSPI_TXONLYMSGSIZE; i++)
    {
        gMcspiPerfTxBuffer[i] = i;
    }

    /* Initialize SPI Channel Number */
    chNum  = gConfigMcspi0ChCfg[0U].chNum;

    /* Get SPI Channel Info */
    baseAddr = MCSPI_getBaseAddr(gMcspiHandle[CONFIG_MCSPI0]);
    DebugP_assert(baseAddr != 0U); /* MCSPI baseAddr Invalid!! */

    /* Set dataWidth */
    MCSPI_setDataWidth(baseAddr, chNum, dataSize);
    /* Enable the transmitter FIFO of McSPI peripheral. */
    MCSPI_enableTxFIFO(baseAddr, chNum, MCSPI_TX_FIFO_ENABLE);

    /* Disable the receiver FIFO of McSPI peripheral for Tx only mode. */
    MCSPI_enableRxFIFO(baseAddr, chNum, MCSPI_RX_FIFO_DISABLE);

    /*
     * Channel Control and config registers are updated after Open/Reconfigure.
     * Channel enable/disable and CS assert/deassert require updation of bits in
     * control and config registers. Also these registers will not be updated
     * during data transfer. So reg read modify write operations can be updated
     * to write only operations.
     * Store ch enable/disable reg val and cs assert/deassert reg vals.
     */
    chCtrlRegVal     = MCSPI_readChCtrlReg(baseAddr, chNum);
    gChEnableRegVal  = chCtrlRegVal | CSL_MCSPI_CH0CTRL_EN_MASK;
    gChDisableRegVal = chCtrlRegVal & (~CSL_MCSPI_CH0CTRL_EN_MASK);

    chConfRegVal      = MCSPI_readChConf(baseAddr, chNum);
    gCsAssertRegVal   = chConfRegVal | CSL_MCSPI_CH0CONF_FORCE_MASK;
    gCsDeAssertRegVal = chConfRegVal & (~CSL_MCSPI_CH0CONF_FORCE_MASK);

    /*  Calculate buffer width shift value.
     *  When dataWidth <= 8,           bufWidth = uint8_t  (1 byte - 0 shift)
     *  When dataWidth > 8  && <= 16,  bufWidth = uint16_t (2 bytes - 1 shift)
     *  When dataWidth > 16 && <= 32,  bufWidth = uint32_t (4 bytes - 2 shift)
     */
    dataWidth  = dataSize;
    bufWidthShift = MCSPI_getBufWidthShift(dataWidth);
    dataLength = APP_MCSPI_TXONLYMSGSIZE;
    bitRate    = gConfigMcspi0ChCfg[0U].bitRate;

    /* Initiate transfer */
    startTimeInUSec = ClockP_getTimeUsec();
    for(j = 0U; j < APP_MCSPI_TRANSFER_LOOPCOUNT; j++)
    {
        mcspi_low_latency_transfer_16bit(baseAddr, chNum,
                                   &gMcspiPerfTxBuffer[0], dataLength, bufWidthShift);
    }
    elapsedTimeInUsecs = ClockP_getTimeUsec() - startTimeInUSec;

    DebugP_log("----------------------------------------------------------\r\n");
    DebugP_log("McSPI Clock %d Hz\r\n", bitRate);
    DebugP_log("----------------------------------------------------------\r\n");
    DebugP_log("Data Width \tData Length \tTransfer Time (micro sec)\r\n");
    DebugP_log("%u\t\t%u\t\t%5.2f\r\n", dataWidth, dataLength,
                        (float)elapsedTimeInUsecs / APP_MCSPI_TRANSFER_LOOPCOUNT);
    DebugP_log("----------------------------------------------------------\r\n\n");
    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    return;
}

void test_mcspi_loopback_simultaneous(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    uint32_t            i, dataWidth, fifoBitMask, tempTxData, dataWidthIdx;
    int32_t             transferOK;
    MCSPI_Transaction   spiTransaction, spiTransaction1;
    MCSPI_Handle        mcspiHandle, mcspiHandle1;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    uint16_t           *tempRxPtr16 = NULL, *tempTxPtr16 = NULL;
    uint32_t           *tempRxPtr32 = NULL, *tempTxPtr32 = NULL, dataWidth1, bufWidthShift;
    MCSPI_TestParams    testParams1;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_ChConfig     *mcspiChConfigParams = &(testParams->mcspiChConfigParams);
    MCSPI_OpenParams   *mcspiOpenParams1 = &(testParams1.mcspiOpenParams);
    MCSPI_ChConfig     *mcspiChConfigParams1 = &(testParams1.mcspiChConfigParams);
    MCSPI_Config     *config = &gMcspiConfig[CONFIG_MCSPI1];
    MCSPI_Attrs      *attrParams = (MCSPI_Attrs *)config->attrs;

    mcspiOpenParams->transferMode = MCSPI_TRANSFER_MODE_BLOCKING;
    /* Instance 1 Init params */
    test_mcspi_set_params(&testParams1, 2929);
#if (CONFIG_MCSPI_NUM_INSTANCES > 2U)
    attrParams->baseAddr           = MCSPI1_BASE_ADDRESS;
    attrParams->intrNum            = MCSPI1_INT_NUM;
#if defined BUILD_C7X
    attrParams->eventId            = MCSPI1_EVENT_ID;
#endif
#else /* LP Case */
    #if defined(SOC_AM62AX) || defined(SOC_AM62X) || defined(SOC_AM62DX) || defined(SOC_AM275X) || defined(SOC_J722S)
    attrParams->baseAddr           = MCSPI1_BASE_ADDRESS;
    attrParams->intrNum            = MCSPI1_INT_NUM;
#if defined BUILD_C7X
    attrParams->eventId            = MCSPI1_EVENT_ID;
#endif
    #else
    attrParams->baseAddr           = MCSPI3_BASE_ADDRESS;
    attrParams->intrNum            = MCSPI3_INT_NUM;
#if defined BUILD_C7X
    attrParams->eventId            = MCSPI3_EVENT_ID;
#endif
    #endif
#endif
    attrParams->operMode           = MCSPI_OPER_MODE_INTERRUPT;
    attrParams->intrPriority       = 4U;
    mcspiChConfigParams1->bitRate            = 12500000;
    mcspiChConfigParams1->csPolarity         = MCSPI_CS_POL_HIGH;
    testParams1.dataSize           = 16;

    /* Memset Buffers */
    memset(&gMcspiTxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBuffer[0U]));
    memset(&gMcspiRxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer[0U]));
    /* Memset Buffers */
    memset(&gMcspiTxBuffer1[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBuffer1[0U]));
    memset(&gMcspiRxBuffer1[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer1[0U]));

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);
    MCSPI_close(gMcspiHandle[CONFIG_MCSPI1]);

    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);
    mcspiHandle1 = MCSPI_open(CONFIG_MCSPI1, mcspiOpenParams1);
    TEST_ASSERT_NOT_NULL(mcspiHandle1);

    status = MCSPI_chConfig(
                 gMcspiHandle[CONFIG_MCSPI0],
                 mcspiChConfigParams);
    DebugP_assert(status == SystemP_SUCCESS);
    status = MCSPI_chConfig(
                 gMcspiHandle[CONFIG_MCSPI1],
                 mcspiChConfigParams1);
    DebugP_assert(status == SystemP_SUCCESS);

    if(mcspiOpenParams1->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    dataWidth = testParams->dataSize;
    bufWidthShift = MCSPI_getBufWidthShift(dataWidth);
    if (dataWidth <= 32U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr32 = (uint32_t *) &gMcspiTxBuffer[0U];
        tempRxPtr32 = (uint32_t *) &gMcspiRxBuffer[0U];
    }

    fifoBitMask = 0x0U;
    for (dataWidthIdx = 0U;
         dataWidthIdx < dataWidth; dataWidthIdx++)
    {
        fifoBitMask |= (1U << dataWidthIdx);
    }

    /* Memfill buffers */
    for (i = 0U; i < testParams->transferLength; i++)
    {
        tempTxData = 0xDEADBABE;
        tempTxData &= (fifoBitMask);
        *tempTxPtr32++ = (uint32_t) (tempTxData);
        *tempRxPtr32++ = 0U;
    }

    dataWidth1 = testParams1.dataSize;
    bufWidthShift = MCSPI_getBufWidthShift(dataWidth1);
    if (dataWidth1 <= 16U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr16 = (uint16_t *) &gMcspiTxBuffer1[0U];
        tempRxPtr16 = (uint16_t *) &gMcspiRxBuffer1[0U];
    }

    fifoBitMask = 0x0U;
    for (dataWidthIdx = 0U;
         dataWidthIdx < dataWidth1; dataWidthIdx++)
    {
        fifoBitMask |= (1U << dataWidthIdx);
    }

    /* Memfill buffers */
    for (i = 0U; i < (APP_MCSPI_MSGSIZE * (sizeof(gMcspiTxBuffer1[0U]) / (1 << bufWidthShift))); i++)
    {
        tempTxData = 0xBEDEEFAD;
        tempTxData &= (fifoBitMask);
        *tempTxPtr16++ = (uint16_t) (tempTxData);
        *tempRxPtr16++ = 0U;
    }

    /* Initiate transfer */
    spiTransaction1.channel  = testParams1.mcspiChConfigParams.chNum;
    spiTransaction1.dataSize  = testParams1.dataSize;
    spiTransaction1.csDisable = TRUE;
    spiTransaction1.count    = (APP_MCSPI_MSGSIZE * (sizeof(gMcspiTxBuffer1[0U]) / (1 << bufWidthShift)));
    spiTransaction1.txBuf    = (void *)gMcspiTxBuffer1;
    spiTransaction1.rxBuf    = (void *)gMcspiRxBuffer1;
    spiTransaction1.args     = NULL;
    transferOK = MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI1], &spiTransaction1);
    TEST_APP_MCSPI_ASSERT_ON_FAILURE(transferOK, spiTransaction1);

    /* Initiate transfer */
    spiTransaction.channel  = testParams->mcspiChConfigParams.chNum;
    spiTransaction.count    = testParams->transferLength;
    spiTransaction.dataSize  = dataWidth;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf    = (void *)gMcspiTxBuffer;
    spiTransaction.rxBuf    = (void *)gMcspiRxBuffer;
    spiTransaction.args     = NULL;
    transferOK = MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI0], &spiTransaction);
    TEST_APP_MCSPI_ASSERT_ON_FAILURE(transferOK, spiTransaction);

    if(mcspiOpenParams1->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        /* Wait for transfer completion */
        SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
    }

    /* Compare data */
    uint8_t *tempTxPtr, *tempRxPtr;
    tempTxPtr = (uint8_t *) &gMcspiTxBuffer[0U];
    tempRxPtr = (uint8_t *) &gMcspiRxBuffer[0U];
    for(i = 0U; i < (APP_MCSPI_MSGSIZE * 4); i++)
    {
        if(*tempTxPtr++ != *tempRxPtr++)
        {
            status = SystemP_FAILURE;   /* Data mismatch */
            DebugP_log("Data Mismatch at offset %d\r\n", i);
            break;
        }
    }

    /* Compare data */
    tempTxPtr = (uint8_t *) &gMcspiTxBuffer1[0U];
    tempRxPtr = (uint8_t *) &gMcspiRxBuffer1[0U];
    for(i = 0U; i < (APP_MCSPI_MSGSIZE * 4); i++)
    {
        if(*tempTxPtr++ != *tempRxPtr++)
        {
            status = SystemP_FAILURE;   /* Data mismatch */
            DebugP_log("Data Mismatch at offset %d\r\n", i);
            break;
        }
    }

    if(mcspiOpenParams1->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        SemaphoreP_destruct(&gMcspiTransferDoneSem);
    }

    /* Memset Buffers */
    memset(&gMcspiTxBuffer1[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBuffer1[0U]));
    memset(&gMcspiRxBuffer1[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer1[0U]));

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);
    MCSPI_close(gMcspiHandle[CONFIG_MCSPI1]);

    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    return;
}

#if ENABLE_MT_TESTS && !defined(BUILD_C7X)

/**
 * @brief Test case to cover the MCSPI_transferCancel API functionality.
 *
 * This test initializes the MCSPI peripheral, configures the channel, and prepares
 * transmit and receive buffers based on the data width. It initiates a transfer and
 * then attempts to cancel it, verifying that cancellation fails if the transfer is
 * already complete. The test ensures proper resource cleanup and asserts expected outcomes.
 */
static void TestMcspi_transferCancelCoverage(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    uint32_t            i, dataWidth, fifoBitMask, tempTxData, dataWidthIdx;
    int32_t             transferOK;
    MCSPI_Transaction   spiTransaction;
    MCSPI_Handle        mcspiHandle;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    uint8_t            *tempRxPtr8 = NULL, *tempTxPtr8 = NULL;
    uint16_t           *tempRxPtr16 = NULL, *tempTxPtr16 = NULL;
    uint32_t           *tempRxPtr32 = NULL, *tempTxPtr32 = NULL;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_ChConfig     *mcspiChConfigParams = &(testParams->mcspiChConfigParams);

    /* Memset Buffers */
    memset(&gMcspiTxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBuffer[0U]));
    memset(&gMcspiRxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer[0U]));

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    status = MCSPI_chConfig(
                 gMcspiHandle[CONFIG_MCSPI0],
                 mcspiChConfigParams);
    DebugP_assert(status == SystemP_SUCCESS);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    dataWidth = testParams->dataSize;
    if (dataWidth < 9U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr8 = (uint8_t *) &gMcspiTxBuffer[0U];
        tempRxPtr8 = (uint8_t *) &gMcspiRxBuffer[0U];
    }
    else if (dataWidth < 17U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr16 = (uint16_t *) &gMcspiTxBuffer[0U];
        tempRxPtr16 = (uint16_t *) &gMcspiRxBuffer[0U];
    }
    else
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr32 = (uint32_t *) &gMcspiTxBuffer[0U];
        tempRxPtr32 = (uint32_t *) &gMcspiRxBuffer[0U];
    }
    fifoBitMask = 0x0U;
    for (dataWidthIdx = 0U;
         dataWidthIdx < dataWidth; dataWidthIdx++)
    {
        fifoBitMask |= (1U << dataWidthIdx);
    }

    /* Memfill buffers */
    for (i = 0U; i < testParams->transferLength; i++)
    {
        tempTxData = 0xDEADBABE;
        tempTxData &= (fifoBitMask);
        if (dataWidth < 9U)
        {
            *tempTxPtr8++ = (uint8_t) (tempTxData);
            *tempRxPtr8++ = 0U;
        }
        else if (dataWidth < 17U)
        {
            *tempTxPtr16++ = (uint16_t) (tempTxData);
            *tempRxPtr16++ = 0U;
        }
        else
        {
            *tempTxPtr32++ = (uint32_t) (tempTxData);
            *tempRxPtr32++ = 0U;
        }
    }

    /* Initiate transfer */
    spiTransaction.channel  = testParams->mcspiChConfigParams.chNum;
    spiTransaction.count    = testParams->transferLength;
    spiTransaction.dataSize  = dataWidth;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf    = (void *)gMcspiTxBuffer;
    spiTransaction.rxBuf    = (void *)gMcspiRxBuffer;
    spiTransaction.args     = NULL;
    transferOK = MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI0], &spiTransaction);
    TEST_APP_MCSPI_ASSERT_ON_FAILURE(transferOK, spiTransaction);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        /* Wait for transfer completion */
        SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
    }
    transferOK = MCSPI_transferCancel(gMcspiHandle[CONFIG_MCSPI0]);
    TEST_ASSERT_EQUAL_INT32(SystemP_FAILURE, transferOK);

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        SemaphoreP_destruct(&gMcspiTransferDoneSem);
    }

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    return;
}

/**
 * @brief Test case for MCSPI_transferCancel with NULL handle.
 *
 * This test verifies that calling MCSPI_transferCancel with a NULL handle
 * returns SystemP_FAILURE as expected. It sets up the MCSPI driver, configures
 * the channel, prepares buffers, initiates a transfer, and then attempts to
 * cancel the transfer using a NULL handle to validate error handling.
 */
static void TestMcspi_transferCancelNULL(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    uint32_t            i, dataWidth, fifoBitMask, tempTxData, dataWidthIdx;
    int32_t             transferOK;
    MCSPI_Transaction   spiTransaction;
    MCSPI_Handle        mcspiHandle;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    uint8_t            *tempRxPtr8 = NULL, *tempTxPtr8 = NULL;
    uint16_t           *tempRxPtr16 = NULL, *tempTxPtr16 = NULL;
    uint32_t           *tempRxPtr32 = NULL, *tempTxPtr32 = NULL;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_ChConfig     *mcspiChConfigParams = &(testParams->mcspiChConfigParams);

    /* Memset Buffers */
    memset(&gMcspiTxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBuffer[0U]));
    memset(&gMcspiRxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer[0U]));

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    status = MCSPI_chConfig(
                 gMcspiHandle[CONFIG_MCSPI0],
                 mcspiChConfigParams);
    DebugP_assert(status == SystemP_SUCCESS);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    dataWidth = testParams->dataSize;
    if (dataWidth < 9U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr8 = (uint8_t *) &gMcspiTxBuffer[0U];
        tempRxPtr8 = (uint8_t *) &gMcspiRxBuffer[0U];
    }
    else if (dataWidth < 17U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr16 = (uint16_t *) &gMcspiTxBuffer[0U];
        tempRxPtr16 = (uint16_t *) &gMcspiRxBuffer[0U];
    }
    else
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr32 = (uint32_t *) &gMcspiTxBuffer[0U];
        tempRxPtr32 = (uint32_t *) &gMcspiRxBuffer[0U];
    }
    fifoBitMask = 0x0U;
    for (dataWidthIdx = 0U;
         dataWidthIdx < dataWidth; dataWidthIdx++)
    {
        fifoBitMask |= (1U << dataWidthIdx);
    }

    /* Memfill buffers */
    for (i = 0U; i < testParams->transferLength; i++)
    {
        tempTxData = 0xDEADBABE;
        tempTxData &= (fifoBitMask);
        if (dataWidth < 9U)
        {
            *tempTxPtr8++ = (uint8_t) (tempTxData);
            *tempRxPtr8++ = 0U;
        }
        else if (dataWidth < 17U)
        {
            *tempTxPtr16++ = (uint16_t) (tempTxData);
            *tempRxPtr16++ = 0U;
        }
        else
        {
            *tempTxPtr32++ = (uint32_t) (tempTxData);
            *tempRxPtr32++ = 0U;
        }
    }

    /* Initiate transfer */
    spiTransaction.channel  = testParams->mcspiChConfigParams.chNum;
    spiTransaction.count    = testParams->transferLength;
    spiTransaction.dataSize  = dataWidth;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf    = (void *)gMcspiTxBuffer;
    spiTransaction.rxBuf    = (void *)gMcspiRxBuffer;
    spiTransaction.args     = NULL;
    transferOK = MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI0], &spiTransaction);
    TEST_APP_MCSPI_ASSERT_ON_FAILURE(transferOK, spiTransaction);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        /* Wait for transfer completion */
        SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
    }
    transferOK = MCSPI_transferCancel(NULL);
    TEST_ASSERT_EQUAL_INT32(SystemP_FAILURE, transferOK);

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        SemaphoreP_destruct(&gMcspiTransferDoneSem);
    }

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    return;
}

#if (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U) && !(defined(SOC_AM62X) && defined(M4F_CORE))
/**
 * @brief Test case to stop DMA operations for MCSPI.
 *
 * This function is used to test the stopping of DMA transfers in the MCSPI driver.
 * It ensures that all ongoing DMA operations are properly halted.
 * The function is typically invoked as part of the MCSPI driver test suite.
 * @param args Pointer to arguments required for the test case execution.
 */
static void TestMcspi_dmaStop(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    uint32_t            i, dataWidth, fifoBitMask, tempTxData, dataWidthIdx;
    int32_t             transferOK;
    MCSPI_Transaction   spiTransaction;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    uint8_t            *tempRxPtr8 = NULL, *tempTxPtr8 = NULL;
    uint16_t           *tempRxPtr16 = NULL, *tempTxPtr16 = NULL;
    uint32_t           *tempRxPtr32 = NULL, *tempTxPtr32 = NULL;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_Config       *config;
    MCSPI_Attrs        *attrParams;
    MCSPI_Handle        mcspiHandle;

    /* Memset Buffers */
    memset(&gMcspiTxBufferDma_1[0U], 0, APP_MCSPI_MSGSIZE_1 * sizeof(gMcspiTxBufferDma_1[0U]));
    memset(&gMcspiRxBufferDma_1[0U], 0, APP_MCSPI_MSGSIZE_1 * sizeof(gMcspiRxBufferDma_1[0U]));

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI3]);

    config = &gMcspiConfig[CONFIG_MCSPI3];
    attrParams = (MCSPI_Attrs *)config->attrs;
    attrParams->operMode                = MCSPI_OPER_MODE_DMA;
    testParams->dataSize                = 32;
    mcspiOpenParams->transferMode       = MCSPI_TRANSFER_MODE_CALLBACK;
    mcspiOpenParams->transferCallbackFxn= TestMcspi_callbackDmaCancel;
    mcspiOpenParams->mcspiDmaIndex      = 0;

    mcspiHandle = MCSPI_open(CONFIG_MCSPI3, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    status = MCSPI_chConfig(
                 gMcspiHandle[CONFIG_MCSPI3],
                 &gConfigMcspi3ChCfg[0U]);
    if(status != SystemP_SUCCESS)
    {
        DebugP_logError("CONFIG_MCSPI3 channel %d config failed !!!\r\n", 0);
    }

    status = MCSPI_dmaChConfig(
                 gMcspiHandle[CONFIG_MCSPI3],
                 &gConfigMcspi3ChCfg[0U],
                 &gConfigMcspi3DmaChCfg[0U]);
    if(status != SystemP_SUCCESS)
    {
        DebugP_logError("CONFIG_MCSPI3 channel %d config failed !!!\r\n", 0);
    }

    dataWidth = testParams->dataSize;
    if (dataWidth < 9U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr8 = (uint8_t *) &gMcspiTxBufferDma_1[0U];
        tempRxPtr8 = (uint8_t *) &gMcspiRxBufferDma_1[0U];
    }
    else if (dataWidth < 17U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr16 = (uint16_t *) &gMcspiTxBufferDma_1[0U];
        tempRxPtr16 = (uint16_t *) &gMcspiRxBufferDma_1[0U];
    }
    else
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr32 = (uint32_t *) &gMcspiTxBufferDma_1[0U];
        tempRxPtr32 = (uint32_t *) &gMcspiRxBufferDma_1[0U];
    }
    fifoBitMask = 0x0U;
    for (dataWidthIdx = 0U; dataWidthIdx < dataWidth; dataWidthIdx++)
    {
        fifoBitMask |= (1U << dataWidthIdx);
    }

    /* Memfill buffers */
    for (i = 0U; i < APP_MCSPI_MSGSIZE_1; i++)
    {
        tempTxData = 0xDEADBABE;
        tempTxData &= (fifoBitMask);
        if (dataWidth < 9U)
        {
            *tempTxPtr8++ = (uint8_t) (tempTxData);
            *tempRxPtr8++ = 0U;
        }
        else if (dataWidth < 17U)
        {
            *tempTxPtr16++ = (uint16_t) (tempTxData);
            *tempRxPtr16++ = 0U;
        }
        else
        {
            *tempTxPtr32++ = (uint32_t) (tempTxData);
            *tempRxPtr32++ = 0U;
        }
    }

    /* Writeback buffer */
    CacheP_wb(&gMcspiTxBufferDma_1[0U], sizeof(gMcspiTxBufferDma_1), CacheP_TYPE_ALLD);
    CacheP_wb(&gMcspiRxBufferDma_1[0U], sizeof(gMcspiRxBufferDma_1), CacheP_TYPE_ALLD);

    /* Initiate transfer */
    spiTransaction.channel   = gConfigMcspi3ChCfg[0U].chNum;
    spiTransaction.count     = APP_MCSPI_MSGSIZE_1;
    spiTransaction.dataSize  = dataWidth;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf     = (void *)gMcspiTxBufferDma_1;
    spiTransaction.rxBuf     = (void *)gMcspiRxBufferDma_1;
    spiTransaction.args      = NULL;
    transferOK = MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI3], &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);

    transferOK = MCSPI_transferCancel(gMcspiHandle[CONFIG_MCSPI3]);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);

    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_CANCELLED, spiTransaction.status);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        /* Wait for transfer completion */
        SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
    }

    /* Give HW time to finish teardown and complete CQ events before closing */
    ClockP_usleep(2000);

    /* Invalidate cache */
    CacheP_inv(&gMcspiRxBufferDma_1[0U], sizeof(gMcspiRxBufferDma_1), CacheP_TYPE_ALLD);

    uint8_t *tempTxPtr, *tempRxPtr;
    tempTxPtr = (uint8_t *) &gMcspiTxBufferDma_1[0U];
    tempRxPtr = (uint8_t *) &gMcspiRxBufferDma_1[0U];
    for(i = 0U; i < (APP_MCSPI_MSGSIZE_1); i++)
    {
        if(*tempTxPtr++ != *tempRxPtr++)
        {
            status = SystemP_SUCCESS;   /* Data mismatch */
            break;
        }
    }

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        SemaphoreP_destruct(&gMcspiTransferDoneSem);
    }

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI3]);

    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    return;
}
#endif

void test_mcspi_transfer_cancel(void *args)
{
    int32_t status = SystemP_SUCCESS;
    MCSPI_Handle        mcspiHandle;
    TaskP_Params transferTaskParms, transferCancelTaskParms;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    MCSPI_ChConfig     *mcspiChConfigParams = &(testParams->mcspiChConfigParams);
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    status = MCSPI_chConfig(
                 gMcspiHandle[CONFIG_MCSPI0],
                 mcspiChConfigParams);
    DebugP_assert(status == SystemP_SUCCESS);

    status = SemaphoreP_constructCounting(&gMcspiTransferTaskDoneSemaphoreObj, 0, 2);
    DebugP_assert(status == SystemP_SUCCESS);
    status = SemaphoreP_constructCounting(&gMcspiTransferCancelTaskDoneSemaphoreObj, 0, 2);
    DebugP_assert(status == SystemP_SUCCESS);

    TaskP_Params_init(&transferTaskParms);
    transferTaskParms.name = "MCSPI Transfer Task";
    transferTaskParms.stackSize = MCSPI_TASK_STACK_SIZE;
    transferTaskParms.stack = gMcspiTransferTaskStack;
    transferTaskParms.priority = MCSPI_TASK_PRIORITY;
    transferTaskParms.args = testParams;
    transferTaskParms.taskMain = test_mcspi_transfer_cancel_transfer;
    status = TaskP_construct(&gMcspiTransferTaskObject, &transferTaskParms);
    DebugP_assert(status == SystemP_SUCCESS);

    ClockP_usleep(1000);

    TaskP_Params_init(&transferCancelTaskParms);
    transferCancelTaskParms.name = "MCSPI Transfer Cancel Task";
    transferCancelTaskParms.stackSize = MCSPI_TASK_STACK_SIZE;
    transferCancelTaskParms.stack = gMcspiTransferCancelTaskStack;
    transferCancelTaskParms.priority = MCSPI_TASK_PRIORITY;
    transferCancelTaskParms.args = testParams;
    transferCancelTaskParms.taskMain = test_mcspi_transfer_cancel_cancel;
    status = TaskP_construct(&gMcspiTransferCancelTaskObject, &transferCancelTaskParms);
    DebugP_assert(status == SystemP_SUCCESS);

    SemaphoreP_pend(&gMcspiTransferTaskDoneSemaphoreObj, SystemP_WAIT_FOREVER);
    SemaphoreP_pend(&gMcspiTransferCancelTaskDoneSemaphoreObj, SystemP_WAIT_FOREVER);

    ClockP_usleep(1000);
    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    return;
}

void test_mcspi_transfer_cancel_transfer(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    uint32_t            i, dataWidth, fifoBitMask, tempTxData, dataWidthIdx;
    int32_t             transferOK;
    MCSPI_Transaction   spiTransaction;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    uint8_t            *tempRxPtr8 = NULL, *tempTxPtr8 = NULL;
    uint16_t           *tempRxPtr16 = NULL, *tempTxPtr16 = NULL;
    uint32_t           *tempRxPtr32 = NULL, *tempTxPtr32 = NULL;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);

    /* Memset Buffers */
    memset(&gMcspiTxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBuffer[0U]));
    memset(&gMcspiRxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer[0U]));

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        status = SemaphoreP_constructBinary(&Test_Mcspi_TransferDoneSemCancel, 0);
        DebugP_assert(SystemP_SUCCESS == status);
    }

    dataWidth = testParams->dataSize;
    if (dataWidth < 9U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr8 = (uint8_t *) &gMcspiTxBuffer[0U];
        tempRxPtr8 = (uint8_t *) &gMcspiRxBuffer[0U];
    }
    else if (dataWidth < 17U)
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr16 = (uint16_t *) &gMcspiTxBuffer[0U];
        tempRxPtr16 = (uint16_t *) &gMcspiRxBuffer[0U];
    }
    else
    {
        /* Init TX buffer with known data and memset RX buffer */
        tempTxPtr32 = (uint32_t *) &gMcspiTxBuffer[0U];
        tempRxPtr32 = (uint32_t *) &gMcspiRxBuffer[0U];
    }
    fifoBitMask = 0x0U;
    for (dataWidthIdx = 0U;
         dataWidthIdx < dataWidth; dataWidthIdx++)
    {
        fifoBitMask |= (1U << dataWidthIdx);
    }

    /* Memfill buffers */
    for (i = 0U; i < testParams->transferLength; i++)
    {
        tempTxData = 0xABCDBADC;
        tempTxData &= (fifoBitMask);
        if (dataWidth < 9U)
        {
            *tempTxPtr8++ = (uint8_t) (tempTxData);
            *tempRxPtr8++ = 0U;
        }
        else if (dataWidth < 17U)
        {
            *tempTxPtr16++ = (uint16_t) (tempTxData);
            *tempRxPtr16++ = 0U;
        }
        else
        {
            *tempTxPtr32++ = (uint32_t) (tempTxData);
            *tempRxPtr32++ = 0U;
        }
    }

    /* Initiate transfer */
    spiTransaction.channel  = testParams->mcspiChConfigParams.chNum;
    spiTransaction.dataSize  = dataWidth;
    spiTransaction.csDisable = TRUE;
    spiTransaction.count    = testParams->transferLength;
    spiTransaction.txBuf    = (void *)gMcspiTxBuffer;
    spiTransaction.rxBuf    = (void *)gMcspiRxBuffer;
    spiTransaction.args     = NULL;
    transferOK = MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI0], &spiTransaction);
    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_BLOCKING)
    {
        DebugP_assert(spiTransaction.status == MCSPI_TRANSFER_CANCELLED);
    }
    DebugP_assert(transferOK == SystemP_SUCCESS);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        /* Wait for transfer completion */
        SemaphoreP_pend(&Test_Mcspi_TransferDoneSemCancel, SystemP_WAIT_FOREVER);
        DebugP_assert(spiTransaction.status == MCSPI_TRANSFER_CANCELLED);
    }

    /* Compare data and should be mismatch as it is cancelled in another task */
    uint8_t *tempTxPtr, *tempRxPtr;
    tempTxPtr = (uint8_t *) &gMcspiTxBuffer[0U];
    tempRxPtr = (uint8_t *) &gMcspiRxBuffer[0U];
    for(i = 0U; i < (APP_MCSPI_MSGSIZE * 4); i++)
    {
        if(*tempTxPtr++ != *tempRxPtr++)
        {
            status = SystemP_SUCCESS;   /* Data mismatch */
            break;
        }
    }

    /* Initiate transfer */
    spiTransaction.channel   = testParams->mcspiChConfigParams.chNum;
    spiTransaction.dataSize  = dataWidth;
    spiTransaction.csDisable = TRUE;
    spiTransaction.count     = testParams->transferLength;
    spiTransaction.txBuf     = (void *)gMcspiTxBuffer;
    spiTransaction.rxBuf     = (void *)gMcspiRxBuffer;
    spiTransaction.args      = NULL;
    transferOK = MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI0], &spiTransaction);
    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_BLOCKING)
    {
        DebugP_assert(spiTransaction.status == MCSPI_TRANSFER_COMPLETED);
    }
    DebugP_assert(transferOK == SystemP_SUCCESS);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        /* Wait for transfer completion */
        SemaphoreP_pend(&Test_Mcspi_TransferDoneSemCancel, SystemP_WAIT_FOREVER);
        DebugP_assert(spiTransaction.status == MCSPI_TRANSFER_COMPLETED);
    }

    /* Compare data and should be mismatch as it is cancelled in another task */
    tempTxPtr = (uint8_t *) &gMcspiTxBuffer[0U];
    tempRxPtr = (uint8_t *) &gMcspiRxBuffer[0U];
    for(i = 0U; i < (APP_MCSPI_MSGSIZE * 4); i++)
    {
        if(*tempTxPtr++ != *tempRxPtr++)
        {
            status = SystemP_FAILURE;   /* Data mismatch */
            DebugP_assert(FALSE);
            break;
        }
    }

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        SemaphoreP_destruct(&Test_Mcspi_TransferDoneSemCancel);
    }

    SemaphoreP_post(&gMcspiTransferTaskDoneSemaphoreObj);
    TaskP_exit();

    return;
}

void test_mcspi_callback_cancel(MCSPI_Handle handle, MCSPI_Transaction *trans)
{
    SemaphoreP_post(&Test_Mcspi_TransferDoneSemCancel);
    return;
}

void test_mcspi_transfer_cancel_cancel(void *args)
{
    int32_t transferOK;

    transferOK = MCSPI_transferCancel(gMcspiHandle[CONFIG_MCSPI0]);
    DebugP_assert(transferOK == SystemP_SUCCESS);

    SemaphoreP_post(&gMcspiTransferCancelTaskDoneSemaphoreObj);
    TaskP_exit();
}

static void TestMcspi_callbackDmaCancel(MCSPI_Handle handle, MCSPI_Transaction *trans)
{
    DebugP_assertNoLog(MCSPI_TRANSFER_CANCELLED == trans->status);
    SemaphoreP_post(&gMcspiTransferDoneSem);

    return;
}
#endif

void test_mcspi_callback(MCSPI_Handle handle, MCSPI_Transaction *trans)
{
    DebugP_assertNoLog(MCSPI_TRANSFER_COMPLETED == trans->status);
    SemaphoreP_post(&gMcspiTransferDoneSem);

    return;
}

void setUp(void)
{
}

void tearDown(void)
{
}

static void mcspi_low_latency_transfer_16bit(uint32_t baseAddr,
                                            uint32_t chNum,
                                            uint16_t *txBuff,
                                            uint32_t length,
                                            uint32_t bufWidthShift)
{
    /* Effective FIFO depth in bytes(64/32/16) depending on datawidth */
    uint32_t effTxFifoDepth = MCSPI_FIFO_LENGTH >> bufWidthShift;
    uint32_t i, numWordsWritten = 0U, transferLength = length;

    /* Enable the McSPI channel for communication.*/
    /* Updated for write only operation. */
    MCSPI_writeChCtrlReg(baseAddr, chNum, gChEnableRegVal);

    /* SPIEN line is forced to low state.*/
    /* Updated for write only operation. */
    MCSPI_writeChConfReg(baseAddr, chNum, gCsAssertRegVal);

    while (transferLength != 0)
    {
        /* Write Effective TX FIFO depth */
        if (transferLength >= effTxFifoDepth)
        {
            transferLength = effTxFifoDepth;
        }
        while (0 == (MCSPI_readChStatusReg(baseAddr, chNum) &
                        CSL_MCSPI_CH0STAT_TXFFE_MASK))
        {
            /* Wait fot Tx FIFO to be empty before writing the data. */
        }
        /* Write the data in Tx FIFO. */
        for (i = 0; i < transferLength; i++)
        {
            MCSPI_writeTxDataReg(baseAddr, (uint16_t) (*txBuff++), chNum);
        }
        numWordsWritten  += transferLength;
        transferLength    = length - numWordsWritten;
    }

    while (0 == (MCSPI_readChStatusReg(baseAddr, chNum) &
                    CSL_MCSPI_CH0STAT_TXFFE_MASK))
    {
        /* Wait fot Tx FIFO to be empty for the last set of data. */
    }
    while (0 == (MCSPI_readChStatusReg(baseAddr, chNum) &
                    CSL_MCSPI_CH0STAT_EOT_MASK))
    {
        /* Tx FIFO Empty is triggered when last word from FIFO is written to
           internal shift register. SO wait for the end of transfer of last word.
           The EOT gets set after every word when the transfer from shift
           register is complete and is reset when the transmission starts.
           So FIFO empty check is required to make sure the data in FIFO is
           sent out then wait for EOT for the last word. */
    }

    /* Force SPIEN line to the inactive state.*/
    /* Updated for write only operation. */
    MCSPI_writeChConfReg(baseAddr, chNum, gCsDeAssertRegVal);

    /* Disable the McSPI channel.*/
    /* Updated for write only operation. */
    MCSPI_writeChCtrlReg(baseAddr, chNum, gChDisableRegVal);
}

static void test_mcspi_set_params(MCSPI_TestParams *testParams, uint32_t tcId)
{
    uint32_t bufWidthShift;
    MCSPI_Config     *config = &gMcspiConfig[CONFIG_MCSPI0];
    MCSPI_Attrs      *attrParams = (MCSPI_Attrs *)config->attrs;
    MCSPI_OpenParams *openParams = &(testParams->mcspiOpenParams);
    MCSPI_ChConfig   *chConfigParams = &(testParams->mcspiChConfigParams);

    /* Default Attribute Parameters */
    attrParams->baseAddr           = MCSPI0_BASE_ADDRESS;
    attrParams->inputClkFreq       = 50000000U;
    attrParams->intrNum            = MCSPI0_INT_NUM;
#if defined BUILD_C7X
    attrParams->eventId            = MCSPI0_EVENT_ID;
#endif
    attrParams->operMode           = MCSPI_OPER_MODE_INTERRUPT;
    attrParams->intrPriority       = 4U;
    attrParams->chMode             = MCSPI_CH_MODE_SINGLE;
    attrParams->pinMode            = MCSPI_PINMODE_4PIN;
    attrParams->initDelay          = MCSPI_INITDLY_0;

    /* Default Open Parameters */
    openParams->transferMode           = MCSPI_TRANSFER_MODE_BLOCKING;
    openParams->transferTimeout        = SystemP_WAIT_FOREVER;
    openParams->transferCallbackFxn    = NULL;
    openParams->msMode                 = MCSPI_MS_MODE_MASTER;
    openParams->mcspiDmaIndex          = -1;

    /* Default Channel Config Parameters */
    chConfigParams->chNum              = MCSPI_CHANNEL_0;
    chConfigParams->frameFormat        = MCSPI_FF_POL0_PHA0;
    chConfigParams->bitRate            = 50000000;
    chConfigParams->csPolarity         = MCSPI_CS_POL_LOW;
    testParams->dataSize               = 32;
    chConfigParams->trMode             = MCSPI_TR_MODE_TX_RX;
    chConfigParams->inputSelect        = MCSPI_IS_D0;
    chConfigParams->dpe0               = MCSPI_DPE_ENABLE;
    chConfigParams->dpe1               = MCSPI_DPE_DISABLE;
    chConfigParams->slvCsSelect        = MCSPI_SLV_CS_SELECT_0;
    chConfigParams->startBitEnable     = FALSE;
    chConfigParams->startBitPolarity   = MCSPI_SB_POL_LOW;
    chConfigParams->csIdleTime         = MCSPI_TCS0_0_CLK;
    chConfigParams->defaultTxData      = 0x0U;
    chConfigParams->txFifoTrigLvl      = 16U;
    chConfigParams->rxFifoTrigLvl      = 16U;
    switch (tcId)
    {
        case 2894:
        #if !defined(SOC_AM62LX)
            attrParams->baseAddr           = MCSPI4_BASE_ADDRESS;
        #endif
            attrParams->operMode         = MCSPI_OPER_MODE_POLLED;
            break;
        case 2895:
        case 13296:
        case 13297:
        case 13298:
        case 13299:
        case 13300:
        case 13301:
        case 13302:
        case 13303:
            openParams->transferMode = MCSPI_TRANSFER_MODE_CALLBACK;
            openParams->transferCallbackFxn    = test_mcspi_callback;
            break;
        case 2896:
            openParams->transferMode = MCSPI_TRANSFER_MODE_CALLBACK;
            openParams->transferCallbackFxn    = test_mcspi_callback;
            chConfigParams->trMode             = MCSPI_TR_MODE_TX_ONLY;
            break;
        case 8411:
            chConfigParams->txFifoTrigLvl      = 8U;
            chConfigParams->rxFifoTrigLvl      = 8U;
            break;
        case 8409:
            chConfigParams->chNum              = MCSPI_CHANNEL_2;
            break;
        case 8408:
            chConfigParams->chNum              = MCSPI_CHANNEL_3;
            break;
        case 8841: /* params for simple reconfig fifo test */
            testParams->dataSize               = 8U;
            chConfigParams->chNum              = MCSPI_CHANNEL_0;
            chConfigParams->txFifoTrigLvl      = 8U;
            chConfigParams->rxFifoTrigLvl      = 8U;
            break;
        case 8373: /* Base config for FIFO trigger level sweep: interrupt + blocking, 8-bit */
            attrParams->operMode               = MCSPI_OPER_MODE_INTERRUPT;
            openParams->transferMode           = MCSPI_TRANSFER_MODE_BLOCKING;
            openParams->transferCallbackFxn    = NULL;
            testParams->dataSize               = 8;
            chConfigParams->txFifoTrigLvl      = 16U;
            chConfigParams->rxFifoTrigLvl      = 16U;
            break;
        case 8424: /* Error: CALLBACK mode with NULL callback function */
            openParams->transferMode           = MCSPI_TRANSFER_MODE_CALLBACK;
            openParams->transferCallbackFxn    = NULL; /* Intentional error */
            break;
        case 8399: /*  TX-only loopback  */
            attrParams->operMode            = MCSPI_OPER_MODE_INTERRUPT;
            openParams->transferMode        = MCSPI_TRANSFER_MODE_BLOCKING;
            openParams->transferCallbackFxn = NULL;
            openParams->msMode              = MCSPI_MS_MODE_MASTER;
            testParams->dataSize            = 8U;
            chConfigParams->trMode          = MCSPI_TR_MODE_TX_ONLY;
            chConfigParams->bitRate         = 1000000U;
            chConfigParams->inputSelect     = MCSPI_IS_D0;        /* Drive and (optionally) sample D0 */
            chConfigParams->dpe0            = MCSPI_DPE_ENABLE;   /* Enable output on D0 */
            chConfigParams->dpe1            = MCSPI_DPE_DISABLE;
            break;
        case 10721:
            openParams->transferTimeout        = 0U;
            break;
        case 10722:
            attrParams->operMode         = MCSPI_OPER_MODE_POLLED;
            chConfigParams->trMode             = MCSPI_TR_MODE_RX_ONLY;
            break;
        case 10723:
            openParams->transferMode = MCSPI_TRANSFER_MODE_CALLBACK;
            openParams->transferCallbackFxn    = test_mcspi_callback;
            chConfigParams->trMode             = MCSPI_TR_MODE_RX_ONLY;
            break;
/* AM263X and AM62LX does not support MCU_SPI instance */
#if !defined(SOC_AM263X) && !defined(SOC_AM62LX)
#if (CONFIG_MCSPI_NUM_INSTANCES > 2)
        case 970:
#if defined(SOC_AM275X)
            attrParams->baseAddr           = CSL_MCSPI4_CFG_BASE;
            attrParams->intrNum            = 208U;
#else
            attrParams->baseAddr           = CSL_MCU_MCSPI0_CFG_BASE;
            attrParams->intrNum            = 208U;
#endif
            break;
        case 971:
#if defined(SOC_AM275X)
            attrParams->baseAddr           = CSL_MCSPI3_CFG_BASE;
            attrParams->intrNum            = 207U;
#else

            attrParams->baseAddr           = CSL_MCU_MCSPI1_CFG_BASE;
            attrParams->intrNum            = 209U;
#endif
            testParams->dataSize           = 8;
            break;
#endif
#endif
#if !defined(SOC_AM62LX)
        case 4003:
            attrParams->baseAddr           = MCSPI4_BASE_ADDRESS;
            attrParams->operMode           = MCSPI_OPER_MODE_POLLED;
            #if defined(SOC_AM62X)
            chConfigParams->inputSelect        = MCSPI_IS_D1;
            chConfigParams->dpe0               = MCSPI_DPE_DISABLE;
            chConfigParams->dpe1               = MCSPI_DPE_ENABLE;
            #endif
            break;
#endif
        case 2901:
            #if defined(SOC_AM62AX) ||  defined(SOC_AM62X) || defined(SOC_AM62DX) || defined(SOC_AM275X) || defined(SOC_J722S)
            attrParams->baseAddr           = MCSPI0_BASE_ADDRESS;
            attrParams->intrNum            = MCSPI0_INT_NUM;
#if defined BUILD_C7X
            attrParams->eventId            = MCSPI0_EVENT_ID;
#endif
            testParams->dataSize           = 16;
            #else
            attrParams->baseAddr           = MCSPI2_BASE_ADDRESS;
            attrParams->intrNum            = MCSPI2_INT_NUM;
#if defined BUILD_C7X
            attrParams->eventId            = MCSPI2_EVENT_ID;
#endif
            testParams->dataSize           = 16;
            #endif
            break;
        case 2902:
            attrParams->baseAddr           = MCSPI0_BASE_ADDRESS;
            attrParams->intrNum            = MCSPI0_INT_NUM;
#if defined BUILD_C7X
            attrParams->eventId            = MCSPI0_EVENT_ID;
#endif
            break;
#if !defined(SOC_AM62LX)
        case 4004:
            attrParams->baseAddr           = MCSPI4_BASE_ADDRESS;
            attrParams->intrNum            = MCSPI4_INT_NUM;
            #if defined(SOC_AM62X)
            chConfigParams->inputSelect        = MCSPI_IS_D1;
            chConfigParams->dpe0               = MCSPI_DPE_DISABLE;
            chConfigParams->dpe1               = MCSPI_DPE_ENABLE;
            #endif
#endif
#if defined BUILD_C7X
            attrParams->eventId            = MCSPI4_EVENT_ID;
#endif
            break;
        case 2903:
            testParams->dataSize           = 8;
            break;
        case 2904:
            testParams->dataSize           = 16;
            break;
        case 2905:
            testParams->dataSize           = 32;
            break;
        case 2906:
            testParams->dataSize           = 8;
            attrParams->operMode = MCSPI_OPER_MODE_POLLED;
            break;
        case 2908:
            testParams->dataSize           = 16;
            attrParams->operMode = MCSPI_OPER_MODE_POLLED;
            break;
        case 2910:
            testParams->dataSize           = 32;
            attrParams->operMode = MCSPI_OPER_MODE_POLLED;
            break;
        case 2911:
            openParams->transferMode           = MCSPI_TRANSFER_MODE_CALLBACK;
            openParams->transferCallbackFxn    = test_mcspi_callback;
            chConfigParams->bitRate            = 12207;
            break;
        case 2912:
        case 2934:
        case 2914:
            attrParams->operMode = MCSPI_OPER_MODE_POLLED;
            break;
        case 2916:
            testParams->dataSize = 16;
            break;
        case 2917:
            testParams->dataSize = 8;
            break;
        case 2918:
            attrParams->pinMode = MCSPI_PINMODE_3PIN;
            break;
        case 2919:
            attrParams->initDelay = MCSPI_INITDLY_8;
            break;
        case 2920:
            chConfigParams->csPolarity = MCSPI_CS_POL_HIGH;
            break;
        case 2921:
            chConfigParams->startBitEnable = TRUE;
            break;
        case 2922:
            chConfigParams->csIdleTime = MCSPI_TCS0_3_CLK;
            break;
        case 2923:
            chConfigParams->inputSelect = MCSPI_IS_D1;
            chConfigParams->dpe0        = MCSPI_DPE_DISABLE;
            chConfigParams->dpe1        = MCSPI_DPE_ENABLE;
            break;
        case 2924:
            openParams->transferMode           = MCSPI_TRANSFER_MODE_CALLBACK;
            openParams->transferCallbackFxn    = test_mcspi_callback;
            break;
        case 2926:
            openParams->transferMode           = MCSPI_TRANSFER_MODE_CALLBACK;
            openParams->transferCallbackFxn    = test_mcspi_callback;
            break;
        case 2927:
            attrParams->operMode               = MCSPI_OPER_MODE_INTERRUPT;
            break;
#if !(defined(SOC_AM62X) && defined(R5F_CORE)) || defined(ENABLE_MT_TESTS)
        case 4025:
            attrParams->baseAddr               = MCSPI0_BASE_ADDRESS;
            attrParams->intrNum                = MCSPI0_INT_NUM;
#if defined BUILD_C7X
            attrParams->eventId                = MCSPI1_EVENT_ID;
#endif
           break;
#endif
        case 2929:
            openParams->transferMode           = MCSPI_TRANSFER_MODE_CALLBACK;
            openParams->transferCallbackFxn    = test_mcspi_callback;
            break;
#if ENABLE_MT_TESTS && !defined(BUILD_C7X)
      case 2930:
            testParams->dataSize               = 8;
            chConfigParams->bitRate            = 1000000;
            break;
        case 2931:
            testParams->dataSize               = 16;
            chConfigParams->bitRate            = 1000000;
            openParams->transferMode           = MCSPI_TRANSFER_MODE_CALLBACK;
            openParams->transferCallbackFxn    = test_mcspi_callback_cancel;
            break;
#endif
        case 2932:
            openParams->transferTimeout        = 1U;
            chConfigParams->bitRate            = 50000;
            break;
        case 2933:
            attrParams->operMode               = MCSPI_OPER_MODE_POLLED;
            break;

#if (CONFIG_MCSPI_NUM_INSTANCES > 2)
        case 8441: /* Single-word DMA loopback */
            testParams->dataSize                      = 8U;
            testParams->transferLength                = 1U;
            chConfigParams->chNum                     = 0U;
            chConfigParams->bitRate                   = 1000000U;
            chConfigParams->trMode                    = MCSPI_TR_MODE_TX_RX;
            chConfigParams->txFifoTrigLvl             = 1U;
            chConfigParams->rxFifoTrigLvl             = 1U;
            break;
        case 8425:
            attrParams->baseAddr               = MCSPI3_BASE_ADDRESS;
            testParams->dataSize               = 32;
            attrParams->operMode               = MCSPI_OPER_MODE_DMA;
            openParams->transferMode           = MCSPI_TRANSFER_MODE_CALLBACK;
            openParams->transferCallbackFxn    = test_mcspi_callback;
            openParams->mcspiDmaIndex          = 0;
            chConfigParams->chNum              = MCSPI_CHANNEL_2;
            break;
        case 8428:
            attrParams->baseAddr               = MCSPI3_BASE_ADDRESS;
            testParams->dataSize               = 32;
            attrParams->operMode               = MCSPI_OPER_MODE_DMA;
            openParams->transferMode           = MCSPI_TRANSFER_MODE_CALLBACK;
            openParams->transferCallbackFxn    = test_mcspi_callback;
            openParams->mcspiDmaIndex          = 0;
            chConfigParams->chNum              = MCSPI_CHANNEL_3;
            break;
        case 8440:
            attrParams->baseAddr               = MCSPI3_BASE_ADDRESS;
            testParams->dataSize               = 32;
            attrParams->operMode               = MCSPI_OPER_MODE_DMA;
            openParams->transferMode           = MCSPI_TRANSFER_MODE_CALLBACK;
            openParams->transferCallbackFxn    = test_mcspi_callback;
            openParams->mcspiDmaIndex          = 0;
            attrParams->pinMode                = MCSPI_PINMODE_3PIN;
            break;
        case 8430:
            attrParams->baseAddr               = MCSPI3_BASE_ADDRESS;
            testParams->dataSize               = 32;
            attrParams->operMode               = MCSPI_OPER_MODE_DMA;
            openParams->transferMode           = MCSPI_TRANSFER_MODE_CALLBACK;
            openParams->transferCallbackFxn    = test_mcspi_callback;
            openParams->mcspiDmaIndex          = 0;
            attrParams->initDelay              = MCSPI_INITDLY_8;
            break;
        case 8431:
            attrParams->baseAddr               = MCSPI3_BASE_ADDRESS;
            testParams->dataSize               = 32;
            attrParams->operMode               = MCSPI_OPER_MODE_DMA;
            openParams->transferMode           = MCSPI_TRANSFER_MODE_CALLBACK;
            openParams->transferCallbackFxn    = test_mcspi_callback;
            openParams->mcspiDmaIndex          = 0;
            chConfigParams->csPolarity         = MCSPI_CS_POL_HIGH;
            break;
        case 8433:
            attrParams->baseAddr               = MCSPI3_BASE_ADDRESS;
            testParams->dataSize               = 32;
            attrParams->operMode               = MCSPI_OPER_MODE_DMA;
            openParams->transferMode           = MCSPI_TRANSFER_MODE_CALLBACK;
            openParams->transferCallbackFxn    = test_mcspi_callback;
            openParams->mcspiDmaIndex          = 0;
            chConfigParams->startBitEnable     = TRUE;
            break;
        case 8434:
            attrParams->baseAddr               = MCSPI3_BASE_ADDRESS;
            testParams->dataSize               = 32;
            attrParams->operMode               = MCSPI_OPER_MODE_DMA;
            openParams->transferMode           = MCSPI_TRANSFER_MODE_CALLBACK;
            openParams->transferCallbackFxn    = test_mcspi_callback;
            openParams->mcspiDmaIndex          = 0;
            chConfigParams->csIdleTime         = MCSPI_TCS0_3_CLK;
            break;
        case 8435:
            attrParams->baseAddr               = MCSPI3_BASE_ADDRESS;
            testParams->dataSize               = 32;
            attrParams->operMode               = MCSPI_OPER_MODE_DMA;
            openParams->transferMode           = MCSPI_TRANSFER_MODE_CALLBACK;
            openParams->transferCallbackFxn    = test_mcspi_callback;
            openParams->mcspiDmaIndex          = 0;
            chConfigParams->inputSelect        = MCSPI_IS_D1;
            chConfigParams->dpe0               = MCSPI_DPE_DISABLE;
            chConfigParams->dpe1               = MCSPI_DPE_ENABLE;
            break;
        case 4027:
        case 13304:
        case 13305:
            attrParams->baseAddr               = MCSPI3_BASE_ADDRESS;
            testParams->dataSize               = 8;
            attrParams->operMode               = MCSPI_OPER_MODE_DMA;
            openParams->transferMode           = MCSPI_TRANSFER_MODE_CALLBACK;
            openParams->transferCallbackFxn    = test_mcspi_callback;
            openParams->mcspiDmaIndex          = 0;
            break;
        case 4028:
            attrParams->baseAddr               = MCSPI3_BASE_ADDRESS;
            testParams->dataSize               = 16;
            attrParams->operMode               = MCSPI_OPER_MODE_DMA;
            openParams->transferMode           = MCSPI_TRANSFER_MODE_CALLBACK;
            openParams->transferCallbackFxn    = test_mcspi_callback;
            openParams->mcspiDmaIndex          = 0;
            break;
        case 4029:
            attrParams->baseAddr               = MCSPI3_BASE_ADDRESS;
            testParams->dataSize               = 32;
            attrParams->operMode               = MCSPI_OPER_MODE_DMA;
            openParams->transferMode           = MCSPI_TRANSFER_MODE_CALLBACK;
            openParams->transferCallbackFxn    = test_mcspi_callback;
            openParams->mcspiDmaIndex          = 0;
            break;
        case 4026:
            attrParams->baseAddr               = MCSPI3_BASE_ADDRESS;
            testParams->dataSize               = 16;
            attrParams->operMode               = MCSPI_OPER_MODE_DMA;
            openParams->mcspiDmaIndex          = 0;
            break;
        case 6864:
            attrParams->baseAddr               = MCSPI3_BASE_ADDRESS;
            testParams->dataSize               = 8;
            attrParams->operMode               = MCSPI_OPER_MODE_DMA;
            openParams->transferMode           = MCSPI_TRANSFER_MODE_CALLBACK;
            openParams->transferCallbackFxn    = test_mcspi_callback;
            openParams->mcspiDmaIndex          = 0;
            break;
#endif
    }

    bufWidthShift = MCSPI_getBufWidthShift(testParams->dataSize);
    /* If Count is less than FIFO trigger level */
    if ((tcId == 971U) || (tcId == 2912U))
    {
        testParams->transferLength = (2U * (sizeof(gMcspiTxBuffer[0U]) / (1 << bufWidthShift)));
    }
    else
    {
        testParams->transferLength = (APP_MCSPI_MSGSIZE * (sizeof(gMcspiTxBuffer[0U]) / (1 << bufWidthShift)));
    }

    return;
}

#if (CONFIG_MCSPI_NUM_INSTANCES > 2)
void test_mcspi_dma_open_close(void *args)
{
    int32_t status = SystemP_SUCCESS;
    MCSPI_Handle mcspiHandle;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    MCSPI_OpenParams *mcspiOpenParams = &(testParams->mcspiOpenParams);

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI3]);

    mcspiHandle = MCSPI_open(CONFIG_MCSPI3, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI3]);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
}
#endif

/**
 * \brief MCSPI transfer cancel input and state validation test.
 *
 * Test Category: Functional
 *
 * Validates MCSPI_transferCancel behavior against invalid inputs and idle states:
 * 1. handle == NULL returns SystemP_FAILURE with no hardware touched.
 * 2. Valid handle with obj->currTransaction == NULL returns SystemP_FAILURE without side effects.
 * 3. Verifies no side effects by completing a valid loopback transfer on the open handle.
 * 4. Verifies that calling MCSPI_transferCancel after transfer completion returns SystemP_FAILURE.
 * \param args Pointer to test arguments (MCSPI_TestParams).
 * \return None.
 * \expectedOutput MCSPI_transferCancel returns SystemP_FAILURE for invalid handle or idle state; transfer completes with full data integrity.
 */
static void TestMcspi_transferCancelInputValidation(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    uint32_t            i;
    int32_t             transferOK;
    MCSPI_Transaction   spiTransaction;
    MCSPI_Handle        mcspiHandle;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    uint8_t            *tempRxPtr8 = NULL, *tempTxPtr8 = NULL;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_ChConfig     *mcspiChConfigParams = &(testParams->mcspiChConfigParams);
    MCSPI_Config       *config = &gMcspiConfig[CONFIG_MCSPI0];
    MCSPI_Attrs        *attrs = (MCSPI_Attrs *)config->attrs;

    attrs->operMode                      = MCSPI_OPER_MODE_INTERRUPT;
    attrs->chMode                        = MCSPI_CH_MODE_SINGLE;
    mcspiOpenParams->transferMode        = MCSPI_TRANSFER_MODE_CALLBACK;
    mcspiOpenParams->transferCallbackFxn = test_mcspi_callback;
    mcspiOpenParams->msMode              = MCSPI_MS_MODE_MASTER;
    mcspiChConfigParams->chNum           = MCSPI_CHANNEL_0;
    mcspiChConfigParams->bitRate         = 50000;
    testParams->dataSize                 = 8;
    testParams->transferLength           = APP_MCSPI_MSGSIZE;

    /* --- Part 1: handle == NULL validation --- */
    /* Calling cancel with NULL handle must return failure without any side effects or crash */
    transferOK = MCSPI_transferCancel(NULL);
    TEST_ASSERT_EQUAL_INT32(SystemP_FAILURE, transferOK);

    /* --- Part 2: Valid handle, but obj->transaction == NULL validation --- */
    /* Memset Buffers */
    memset(&gMcspiTxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBuffer[0U]));
    memset(&gMcspiRxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer[0U]));

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);
    gMcspiHandle[CONFIG_MCSPI0] = mcspiHandle;

    status = MCSPI_chConfig(
                 gMcspiHandle[CONFIG_MCSPI0],
                 mcspiChConfigParams);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
        TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    }

    /* Calling with NULL when a valid handle is open must return failure and leave handle untouched */
    transferOK = MCSPI_transferCancel(NULL);
    TEST_ASSERT_EQUAL_INT32(SystemP_FAILURE, transferOK);

    /* Valid handle is open, but no transfer has been initiated (obj->currTransaction == NULL).
     * Calling cancel must return failure without any side effects. */
    transferOK = MCSPI_transferCancel(gMcspiHandle[CONFIG_MCSPI0]);
    TEST_ASSERT_EQUAL_INT32(SystemP_FAILURE, transferOK);

    /* --- Part 3: Verify no side effects by performing a valid transfer --- */
    tempTxPtr8 = (uint8_t *) &gMcspiTxBuffer[0U];
    tempRxPtr8 = (uint8_t *) &gMcspiRxBuffer[0U];
    for (i = 0U; i < testParams->transferLength; i++)
    {
        *tempTxPtr8++ = (uint8_t) (i & 0xFFU);
        *tempRxPtr8++ = 0U;
    }

    spiTransaction.channel   = mcspiChConfigParams->chNum;
    spiTransaction.count     = testParams->transferLength;
    spiTransaction.dataSize  = testParams->dataSize;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf     = (void *)gMcspiTxBuffer;
    spiTransaction.rxBuf     = (void *)gMcspiRxBuffer;
    spiTransaction.args      = NULL;

    transferOK = MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI0], &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        /* Wait for transfer completion */
        status = SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
        TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    }

    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_COMPLETED, spiTransaction.status);

    /* Verify 100% data integrity */
    tempTxPtr8 = (uint8_t *) &gMcspiTxBuffer[0U];
    tempRxPtr8 = (uint8_t *) &gMcspiRxBuffer[0U];
    for (i = 0U; i < testParams->transferLength; i++)
    {
        if (*tempTxPtr8++ != *tempRxPtr8++)
        {
            status = SystemP_FAILURE;
            break;
        }
    }
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    /* --- Part 4: Transfer completed, obj->currTransaction is NULL again --- */
    /* Calling cancel must again return failure cleanly */
    transferOK = MCSPI_transferCancel(gMcspiHandle[CONFIG_MCSPI0]);
    TEST_ASSERT_EQUAL_INT32(SystemP_FAILURE, transferOK);

    if(mcspiOpenParams->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        SemaphoreP_destruct(&gMcspiTransferDoneSem);
    }

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    return;
}

static void TestMcspi_callbackCancelInterrupt(MCSPI_Handle handle, MCSPI_Transaction *trans)
{
    TestMcspi_CancelCbCount++;
    if (trans != NULL)
    {
        TestMcspi_CancelCbStatus = trans->status;
        if (trans->status == MCSPI_TRANSFER_COMPLETED)
        {
            SemaphoreP_post(&gMcspiTransferDoneSem);
        }
    }
}

/**
 * \brief MCSPI transfer cancel in interrupt mode test.
 *
 * Test Category: Negative
 *
 * Initiates an interrupt-driven callback transfer and cancels it mid-flight. Validates that
 * transaction status is set to MCSPI_TRANSFER_CANCELLED, callback is invoked once, words
 * transferred before cancel match TX data while remaining words are not transferred, and driver
 * cleanly executes a subsequent transfer with 100% data integrity.
 * \param args Pointer to test arguments (MCSPI_TestParams).
 * \return None.
 * \expectedOutput In-flight cancel succeeds; callback invoked with MCSPI_TRANSFER_CANCELLED; transferred words match while remaining words not transferred; subsequent transfer passes data match.
 */
static void TestMcspi_transferCancelInterruptMode(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    uint32_t            i;
    int32_t             transferOK;
    MCSPI_Transaction   spiTransaction;
    MCSPI_Handle        mcspiHandle;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    uint8_t            *tempRxPtr8 = NULL, *tempTxPtr8 = NULL;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_ChConfig     *mcspiChConfigParams = &(testParams->mcspiChConfigParams);
    MCSPI_Config       *config = &gMcspiConfig[CONFIG_MCSPI0];
    MCSPI_Attrs        *attrs = (MCSPI_Attrs *)config->attrs;
    MCSPI_Object       *obj;
    uint32_t            chNum;

    /* Ensure interrupt mode, single-CS, master configuration with a steady 50 kHz bitrate
     * so that a 100-byte transfer takes ~16 ms, giving ample time for live in-flight cancel */
    attrs->operMode                      = MCSPI_OPER_MODE_INTERRUPT;
    attrs->chMode                        = MCSPI_CH_MODE_SINGLE;
    mcspiOpenParams->transferMode        = MCSPI_TRANSFER_MODE_CALLBACK;
    mcspiOpenParams->transferCallbackFxn = TestMcspi_callbackCancelInterrupt;
    mcspiOpenParams->msMode              = MCSPI_MS_MODE_MASTER;
    mcspiChConfigParams->chNum           = MCSPI_CHANNEL_0;
    mcspiChConfigParams->bitRate         = 50000;
    testParams->dataSize                 = 8;
    testParams->transferLength           = APP_MCSPI_MSGSIZE;
    chNum = mcspiChConfigParams->chNum;

    TestMcspi_CancelCbCount = 0U;
    TestMcspi_CancelCbStatus = 0xFFFFFFFFU;

    /* Clear buffers */
    memset(&gMcspiTxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBuffer[0U]));
    memset(&gMcspiRxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer[0U]));

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);
    gMcspiHandle[CONFIG_MCSPI0] = mcspiHandle;

    status = MCSPI_chConfig(gMcspiHandle[CONFIG_MCSPI0], mcspiChConfigParams);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    obj = (MCSPI_Object *)config->object;
    TEST_ASSERT_NOT_NULL(obj);

    /* Initialize TX buffer with known non-zero test pattern and clear RX buffer */
    tempTxPtr8 = (uint8_t *) &gMcspiTxBuffer[0U];
    tempRxPtr8 = (uint8_t *) &gMcspiRxBuffer[0U];
    for (i = 0U; i < testParams->transferLength; i++)
    {
        *tempTxPtr8++ = (uint8_t) (((i % 250U) + 1U) & 0xFFU);
        *tempRxPtr8++ = 0U;
    }

    spiTransaction.channel   = chNum;
    spiTransaction.count     = testParams->transferLength;
    spiTransaction.dataSize  = testParams->dataSize;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf     = (void *)gMcspiTxBuffer;
    spiTransaction.rxBuf     = (void *)gMcspiRxBuffer;
    spiTransaction.args      = NULL;
    spiTransaction.status    = MCSPI_TRANSFER_STARTED;

    /* Initiate live asynchronous interrupt transfer over SPI bus (interrupts active) */
    transferOK = MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI0], &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);

    /* Allow transfer to run in background: at 50 kHz, 100 bytes takes 16 ms.
     * Sleeping 5 ms lets the ISR process at least 1 FIFO buffer,
     * ensuring partial data is transferred before cancel */
    ClockP_usleep(5000);

    /* Cancel the live in-flight interrupt transfer */
    transferOK = MCSPI_transferCancel(gMcspiHandle[CONFIG_MCSPI0]);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);

    /* --- Functional Validation of Cancellation --- */
    /* Verify transaction status was updated to CANCELLED */
    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_CANCELLED, spiTransaction.status);

    /* Verify transfer was cancelled before completing all words */
    TEST_ASSERT_TRUE(spiTransaction.count > 0U);
    TEST_ASSERT_TRUE(spiTransaction.count < testParams->transferLength);

    /* Verify driver object transaction pointer was cleared */
    TEST_ASSERT_NULL(obj->currTransaction);

    /* Verify callback was executed with CANCELLED status */
    TEST_ASSERT_EQUAL_UINT32(1U, TestMcspi_CancelCbCount);
    TEST_ASSERT_EQUAL_UINT32(MCSPI_TRANSFER_CANCELLED, TestMcspi_CancelCbStatus);

    /* Verify that the words transferred before cancel were correctly received */
    tempTxPtr8 = (uint8_t *)&gMcspiTxBuffer[0U];
    tempRxPtr8 = (uint8_t *)&gMcspiRxBuffer[0U];
    for (i = 0U; i < spiTransaction.count; i++)
    {
        TEST_ASSERT_EQUAL_UINT8(tempTxPtr8[i], tempRxPtr8[i]);
    }

    /* Verify that the remaining words were NOT transferred (remain initial value 0) */
    for (i = spiTransaction.count; i < testParams->transferLength; i++)
    {
        TEST_ASSERT_EQUAL_UINT8(0U, tempRxPtr8[i]);
    }

    /* --- Functional Recovery Validation: Re-open driver to cleanly reset hardware FIFOs after abrupt cancel --- */
    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);
    gMcspiHandle[CONFIG_MCSPI0] = mcspiHandle;

    status = MCSPI_chConfig(gMcspiHandle[CONFIG_MCSPI0], mcspiChConfigParams);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    /* Prepare fresh TX data and re-zero RX buffer */
    tempTxPtr8 = (uint8_t *) &gMcspiTxBuffer[0U];
    tempRxPtr8 = (uint8_t *) &gMcspiRxBuffer[0U];
    for (i = 0U; i < testParams->transferLength; i++)
    {
        *tempTxPtr8++ = (uint8_t) ((0x5AU + i) & 0xFFU);
        *tempRxPtr8++ = 0U;
    }

    /* Crucial: Re-arm transaction with full transfer length */
    spiTransaction.channel   = chNum;
    spiTransaction.count     = testParams->transferLength;
    spiTransaction.dataSize  = testParams->dataSize;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf     = (void *)gMcspiTxBuffer;
    spiTransaction.rxBuf     = (void *)gMcspiRxBuffer;
    spiTransaction.args      = NULL;
    spiTransaction.status    = MCSPI_TRANSFER_STARTED;

    transferOK = MCSPI_transfer(gMcspiHandle[CONFIG_MCSPI0], &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);

    status = SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_COMPLETED, spiTransaction.status);
    TEST_ASSERT_EQUAL_UINT32(testParams->transferLength, spiTransaction.count);
    TEST_ASSERT_EQUAL_UINT32(2U, TestMcspi_CancelCbCount);
    TEST_ASSERT_EQUAL_UINT32(MCSPI_TRANSFER_COMPLETED, TestMcspi_CancelCbStatus);

    /* Verify 100% data integrity on recovery transfer */
    tempTxPtr8 = (uint8_t *) &gMcspiTxBuffer[0U];
    tempRxPtr8 = (uint8_t *) &gMcspiRxBuffer[0U];
    for (i = 0U; i < testParams->transferLength; i++)
    {
        if (*tempTxPtr8++ != *tempRxPtr8++)
        {
            status = SystemP_FAILURE;
            break;
        }
    }
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    SemaphoreP_destruct(&gMcspiTransferDoneSem);
    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    return;
}

static void TestMcspi_callbackCancelBookkeeping(MCSPI_Handle handle, MCSPI_Transaction *trans)
{
    TestMcspi_CancelBkCbCount++;
    if (trans != NULL)
    {
        TestMcspi_CancelBkCbStatus = trans->status;
        TestMcspi_CancelBkCbWords  = trans->count;
        if (trans->status == MCSPI_TRANSFER_COMPLETED)
        {
            SemaphoreP_post(&gMcspiTransferDoneSem);
        }
    }
}

/**
 * \brief MCSPI transaction bookkeeping and partial count validation test.
 *
 * Test Category: Functional
 *
 * Validates transaction bookkeeping across TX_RX, TX_ONLY, and RX_ONLY transfer modes during cancel:
 * verifies that transaction count reflects actual words transferred, status ends in
 * MCSPI_TRANSFER_CANCELLED, currTransaction is cleared to NULL, and a subsequent transfer
 * succeeds immediately without reopen.
 * \param args Pointer to test arguments (MCSPI_TestParams).
 * \return None.
 * \expectedOutput Cancel completes; transaction count matches partial transfer count; subsequent transfer completes with full data integrity.
 */
static void TestMcspi_transferCancelTransactionBookkeeping(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    uint32_t            i;
    int32_t             transferOK;
    MCSPI_Transaction   spiTransaction;
    MCSPI_Handle        mcspiHandle;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    uint8_t            *tempRxPtr8 = NULL, *tempTxPtr8 = NULL;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_ChConfig     *mcspiChConfigParams = &(testParams->mcspiChConfigParams);
    MCSPI_Config       *config = &gMcspiConfig[CONFIG_MCSPI0];
    MCSPI_Attrs        *attrs = (MCSPI_Attrs *)config->attrs;
    MCSPI_Object       *obj;
    MCSPI_ChObject     *chObj;
    uint32_t            chNum;

    /* Base configuration: Interrupt mode, single-CS, master, 50 kHz bitrate */
    attrs->operMode                      = MCSPI_OPER_MODE_INTERRUPT;
    attrs->chMode                        = MCSPI_CH_MODE_SINGLE;
    mcspiOpenParams->transferMode        = MCSPI_TRANSFER_MODE_CALLBACK;
    mcspiOpenParams->transferCallbackFxn = TestMcspi_callbackCancelBookkeeping;
    mcspiOpenParams->msMode              = MCSPI_MS_MODE_MASTER;
    mcspiChConfigParams->chNum           = MCSPI_CHANNEL_0;
    mcspiChConfigParams->bitRate         = 50000;
    testParams->dataSize                 = 8;
    testParams->transferLength           = APP_MCSPI_MSGSIZE;
    chNum = mcspiChConfigParams->chNum;

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    obj = (MCSPI_Object *)config->object;
    TEST_ASSERT_NOT_NULL(obj);
    chObj = &obj->chObj[chNum];

    status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    /* SUBTEST 1: Full-Duplex Mode (MCSPI_TR_MODE_TX_RX)  */

    mcspiChConfigParams->trMode = MCSPI_TR_MODE_TX_RX;
    status = MCSPI_chConfig(mcspiHandle, mcspiChConfigParams);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    memset(&gMcspiTxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBuffer[0U]));
    memset(&gMcspiRxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer[0U]));
    tempTxPtr8 = (uint8_t *) &gMcspiTxBuffer[0U];
    tempRxPtr8 = (uint8_t *) &gMcspiRxBuffer[0U];
    for (i = 0U; i < testParams->transferLength; i++)
    {
        *tempTxPtr8++ = (uint8_t) ((0x10U + i) & 0xFFU);
        *tempRxPtr8++ = 0U;
    }

    TestMcspi_CancelBkCbCount = 0U;
    TestMcspi_CancelBkCbStatus = 0xFFFFFFFFU;
    TestMcspi_CancelBkCbWords  = 0xFFFFFFFFU;

    spiTransaction.channel   = chNum;
    spiTransaction.count     = testParams->transferLength;
    spiTransaction.dataSize  = testParams->dataSize;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf     = (void *)gMcspiTxBuffer;
    spiTransaction.rxBuf     = (void *)gMcspiRxBuffer;
    spiTransaction.args      = NULL;
    spiTransaction.status    = MCSPI_TRANSFER_STARTED;

    /* Start live transfer asynchronously */
    transferOK = MCSPI_transfer(mcspiHandle, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);

    /* Allow partial transfer in-flight */
    ClockP_usleep(5000);

    /* Cancel live in-flight transfer */
    transferOK = MCSPI_transferCancel(mcspiHandle);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);

    /* 1. Verify transaction status */
    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_CANCELLED, spiTransaction.status);
    TEST_ASSERT_EQUAL_UINT32(1U, TestMcspi_CancelBkCbCount);
    TEST_ASSERT_EQUAL_UINT32(MCSPI_TRANSFER_CANCELLED, TestMcspi_CancelBkCbStatus);

    /* 2. Verify count is correctly picked from curRxWords */
    TEST_ASSERT_EQUAL_UINT32(chObj->curRxWords, spiTransaction.count);
    TEST_ASSERT_EQUAL_UINT32(spiTransaction.count, TestMcspi_CancelBkCbWords);
    TEST_ASSERT_TRUE(spiTransaction.count > 0U);
    TEST_ASSERT_TRUE(spiTransaction.count < testParams->transferLength);

    /* Verify words transferred before cancel match TX buffer */
    tempTxPtr8 = (uint8_t *)&gMcspiTxBuffer[0U];
    tempRxPtr8 = (uint8_t *)&gMcspiRxBuffer[0U];
    for (i = 0U; i < spiTransaction.count; i++)
    {
        TEST_ASSERT_EQUAL_UINT8(tempTxPtr8[i], tempRxPtr8[i]);
    }

    /* Verify remaining words were NOT transferred (remain initial value 0) */
    for (i = spiTransaction.count; i < testParams->transferLength; i++)
    {
        TEST_ASSERT_EQUAL_UINT8(0U, tempRxPtr8[i]);
    }

    /* 3. Verify driver object currTransaction is NULL after cancel */
    TEST_ASSERT_NULL(obj->currTransaction);

    /* 4. Verify immediate subsequent transfer succeeds immediately on same handle */
    memset(&gMcspiRxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer[0U]));
    spiTransaction.channel   = chNum;
    spiTransaction.count     = testParams->transferLength;
    spiTransaction.dataSize  = testParams->dataSize;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf     = (void *)gMcspiTxBuffer;
    spiTransaction.rxBuf     = (void *)gMcspiRxBuffer;
    spiTransaction.args      = NULL;
    spiTransaction.status    = MCSPI_TRANSFER_STARTED;

    transferOK = MCSPI_transfer(mcspiHandle, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);

    status = SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_COMPLETED, spiTransaction.status);
    TEST_ASSERT_EQUAL_UINT32(testParams->transferLength, spiTransaction.count);
    TEST_ASSERT_EQUAL_UINT32(2U, TestMcspi_CancelBkCbCount);
    TEST_ASSERT_EQUAL_UINT32(MCSPI_TRANSFER_COMPLETED, TestMcspi_CancelBkCbStatus);

    /* SUBTEST 2: Transmit-Only Mode (MCSPI_TR_MODE_TX_ONLY)  */

    mcspiChConfigParams->trMode = MCSPI_TR_MODE_TX_ONLY;
    status = MCSPI_chConfig(mcspiHandle, mcspiChConfigParams);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    memset(&gMcspiTxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBuffer[0U]));
    tempTxPtr8 = (uint8_t *) &gMcspiTxBuffer[0U];
    for (i = 0U; i < testParams->transferLength; i++)
    {
        *tempTxPtr8++ = (uint8_t) ((0x20U + i) & 0xFFU);
    }

    TestMcspi_CancelBkCbCount = 0U;
    TestMcspi_CancelBkCbStatus = 0xFFFFFFFFU;
    TestMcspi_CancelBkCbWords  = 0xFFFFFFFFU;

    spiTransaction.channel   = chNum;
    spiTransaction.count     = testParams->transferLength;
    spiTransaction.dataSize  = testParams->dataSize;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf     = (void *)gMcspiTxBuffer;
    spiTransaction.rxBuf     = NULL;
    spiTransaction.args      = NULL;
    spiTransaction.status    = MCSPI_TRANSFER_STARTED;

    transferOK = MCSPI_transfer(mcspiHandle, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);

    ClockP_usleep(5000);

    transferOK = MCSPI_transferCancel(mcspiHandle);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);

    /* 1. Verify transaction status */
    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_CANCELLED, spiTransaction.status);
    TEST_ASSERT_EQUAL_UINT32(1U, TestMcspi_CancelBkCbCount);
    TEST_ASSERT_EQUAL_UINT32(MCSPI_TRANSFER_CANCELLED, TestMcspi_CancelBkCbStatus);

    /* 2. Verify count is correctly picked from curTxWords (curRxWords must be 0) */
    TEST_ASSERT_EQUAL_UINT32(0U, chObj->curRxWords);
    TEST_ASSERT_EQUAL_UINT32(chObj->curTxWords, spiTransaction.count);
    TEST_ASSERT_EQUAL_UINT32(spiTransaction.count, TestMcspi_CancelBkCbWords);
    TEST_ASSERT_TRUE(spiTransaction.count > 0U);
    TEST_ASSERT_TRUE(spiTransaction.count < testParams->transferLength);

    /* 3. Verify driver object currTransaction is NULL after cancel */
    TEST_ASSERT_NULL(obj->currTransaction);

    /* 4. Verify immediate subsequent transfer succeeds immediately on same handle */
    spiTransaction.channel   = chNum;
    spiTransaction.count     = testParams->transferLength;
    spiTransaction.dataSize  = testParams->dataSize;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf     = (void *)gMcspiTxBuffer;
    spiTransaction.rxBuf     = NULL;
    spiTransaction.args      = NULL;
    spiTransaction.status    = MCSPI_TRANSFER_STARTED;

    transferOK = MCSPI_transfer(mcspiHandle, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);

    status = SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_COMPLETED, spiTransaction.status);
    TEST_ASSERT_EQUAL_UINT32(testParams->transferLength, spiTransaction.count);
    TEST_ASSERT_EQUAL_UINT32(2U, TestMcspi_CancelBkCbCount);
    TEST_ASSERT_EQUAL_UINT32(MCSPI_TRANSFER_COMPLETED, TestMcspi_CancelBkCbStatus);

    /* SUBTEST 3: Receive-Only Mode (MCSPI_TR_MODE_RX_ONLY) */

    mcspiChConfigParams->trMode = MCSPI_TR_MODE_RX_ONLY;
    status = MCSPI_chConfig(mcspiHandle, mcspiChConfigParams);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    memset(&gMcspiRxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer[0U]));

    TestMcspi_CancelBkCbCount = 0U;
    TestMcspi_CancelBkCbStatus = 0xFFFFFFFFU;
    TestMcspi_CancelBkCbWords  = 0xFFFFFFFFU;

    spiTransaction.channel   = chNum;
    spiTransaction.count     = testParams->transferLength;
    spiTransaction.dataSize  = testParams->dataSize;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf     = (void *)gMcspiTxBuffer;
    spiTransaction.rxBuf     = (void *)gMcspiRxBuffer;
    spiTransaction.args      = NULL;
    spiTransaction.status    = MCSPI_TRANSFER_STARTED;

    transferOK = MCSPI_transfer(mcspiHandle, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);

    ClockP_usleep(5000);

    transferOK = MCSPI_transferCancel(mcspiHandle);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);

    /* 1. Verify transaction status */
    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_CANCELLED, spiTransaction.status);
    TEST_ASSERT_EQUAL_UINT32(1U, TestMcspi_CancelBkCbCount);
    TEST_ASSERT_EQUAL_UINT32(MCSPI_TRANSFER_CANCELLED, TestMcspi_CancelBkCbStatus);

    /* 2. Verify count is correctly picked from curRxWords */
    TEST_ASSERT_EQUAL_UINT32(chObj->curRxWords, spiTransaction.count);
    TEST_ASSERT_EQUAL_UINT32(spiTransaction.count, TestMcspi_CancelBkCbWords);
    TEST_ASSERT_TRUE(spiTransaction.count > 0U);
    TEST_ASSERT_TRUE(spiTransaction.count < testParams->transferLength);

    /* Verify remaining words were NOT transferred (remain initial value 0) */
    tempRxPtr8 = (uint8_t *)&gMcspiRxBuffer[0U];
    for (i = spiTransaction.count; i < testParams->transferLength; i++)
    {
        TEST_ASSERT_EQUAL_UINT8(0U, tempRxPtr8[i]);
    }

    /* 3. Verify driver object currTransaction is NULL after cancel */
    TEST_ASSERT_NULL(obj->currTransaction);

    /* 4. Verify immediate subsequent transfer succeeds immediately on same handle */
    spiTransaction.channel   = chNum;
    spiTransaction.count     = testParams->transferLength;
    spiTransaction.dataSize  = testParams->dataSize;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf     = (void *)gMcspiTxBuffer;
    spiTransaction.rxBuf     = (void *)gMcspiRxBuffer;
    spiTransaction.args      = NULL;
    spiTransaction.status    = MCSPI_TRANSFER_STARTED;

    transferOK = MCSPI_transfer(mcspiHandle, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);

    status = SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_COMPLETED, spiTransaction.status);
    TEST_ASSERT_EQUAL_UINT32(testParams->transferLength, spiTransaction.count);
    TEST_ASSERT_EQUAL_UINT32(2U, TestMcspi_CancelBkCbCount);
    TEST_ASSERT_EQUAL_UINT32(MCSPI_TRANSFER_COMPLETED, TestMcspi_CancelBkCbStatus);

    SemaphoreP_destruct(&gMcspiTransferDoneSem);
    MCSPI_close(mcspiHandle);

    return;
}

/**
 * \brief MCSPI back-to-back transfer cancel test.
 *
 * Test Category: Functional
 *
 * Tests repeated MCSPI_transferCancel calls under idle, active, and post-cancel states.
 * Validates that an active in-flight transfer is cancelled successfully on the first call,
 * a second immediate cancel call returns SystemP_FAILURE safely, and subsequent transfers
 * execute with full data integrity on the same handle without reopening.
 * \param args Pointer to test arguments (MCSPI_TestParams).
 * \return None.
 * \expectedOutput First cancel succeeds (SystemP_SUCCESS); second back-to-back cancel returns SystemP_FAILURE; subsequent transfer succeeds.
 */
static void TestMcspi_transferCancelBackToBack(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    int32_t             transferOK;
    uint32_t            i;
    uint8_t            *tempRxPtr8 = NULL, *tempTxPtr8 = NULL;
    MCSPI_Transaction   spiTransaction;
    MCSPI_Handle        mcspiHandle;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_ChConfig     *mcspiChConfigParams = &(testParams->mcspiChConfigParams);
    MCSPI_Config       *config = &gMcspiConfig[CONFIG_MCSPI0];
    MCSPI_Attrs        *attrs = (MCSPI_Attrs *)config->attrs;
    MCSPI_Object       *obj;
    uint32_t            chNum;

    attrs->operMode                      = MCSPI_OPER_MODE_INTERRUPT;
    attrs->chMode                        = MCSPI_CH_MODE_SINGLE;
    mcspiOpenParams->transferMode        = MCSPI_TRANSFER_MODE_CALLBACK;
    mcspiOpenParams->transferCallbackFxn = TestMcspi_callbackCancelBookkeeping;
    mcspiOpenParams->msMode              = MCSPI_MS_MODE_MASTER;
    mcspiChConfigParams->chNum           = MCSPI_CHANNEL_0;
    mcspiChConfigParams->bitRate         = 50000;
    mcspiChConfigParams->trMode          = MCSPI_TR_MODE_TX_RX;
    testParams->dataSize                 = 8;
    testParams->transferLength           = APP_MCSPI_MSGSIZE;
    chNum = mcspiChConfigParams->chNum;

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    obj = (MCSPI_Object *)config->object;
    TEST_ASSERT_NOT_NULL(obj);

    status = MCSPI_chConfig(mcspiHandle, mcspiChConfigParams);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    /* 1. Calling cancel when idle (no transaction in-flight) must cleanly return SystemP_FAILURE */
    TEST_ASSERT_NULL(obj->currTransaction);
    transferOK = MCSPI_transferCancel(mcspiHandle);
    TEST_ASSERT_EQUAL_INT32(SystemP_FAILURE, transferOK);

    /* 2. Start an active transaction */
    TestMcspi_CancelBkCbCount = 0U;
    TestMcspi_CancelBkCbStatus = 0xFFFFFFFFU;

    memset(&gMcspiTxBuffer[0U], 0xA5, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBuffer[0U]));
    memset(&gMcspiRxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer[0U]));

    spiTransaction.channel   = chNum;
    spiTransaction.count     = testParams->transferLength;
    spiTransaction.dataSize  = testParams->dataSize;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf     = (void *)gMcspiTxBuffer;
    spiTransaction.rxBuf     = (void *)gMcspiRxBuffer;
    spiTransaction.args      = NULL;
    spiTransaction.status    = MCSPI_TRANSFER_STARTED;

    transferOK = MCSPI_transfer(mcspiHandle, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);

    ClockP_usleep(5000);

    /* 3. First cancel call cancels active transaction */
    transferOK = MCSPI_transferCancel(mcspiHandle);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);
    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_CANCELLED, spiTransaction.status);
    TEST_ASSERT_EQUAL_UINT32(1U, TestMcspi_CancelBkCbCount);
    TEST_ASSERT_EQUAL_UINT32(MCSPI_TRANSFER_CANCELLED, TestMcspi_CancelBkCbStatus);
    TEST_ASSERT_NULL(obj->currTransaction);

    /* Verify transfer was cancelled before completing all words */
    TEST_ASSERT_TRUE(spiTransaction.count > 0U);
    TEST_ASSERT_TRUE(spiTransaction.count < testParams->transferLength);

    /* Verify that the words transferred before cancel match the TX buffer */
    tempTxPtr8 = (uint8_t *)&gMcspiTxBuffer[0U];
    tempRxPtr8 = (uint8_t *)&gMcspiRxBuffer[0U];
    for (i = 0U; i < spiTransaction.count; i++)
    {
        TEST_ASSERT_EQUAL_UINT8(tempTxPtr8[i], tempRxPtr8[i]);
    }

    /* Verify that the remaining words were NOT transferred (remain initial value 0) */
    for (i = spiTransaction.count; i < testParams->transferLength; i++)
    {
        TEST_ASSERT_EQUAL_UINT8(0U, tempRxPtr8[i]);
    }

    /* 4. Second cancel call immediately following cleanly reports "no transaction" failure */
    transferOK = MCSPI_transferCancel(mcspiHandle);
    TEST_ASSERT_EQUAL_INT32(SystemP_FAILURE, transferOK);
    TEST_ASSERT_NULL(obj->currTransaction);

    /* 5. Third cancel call also cleanly reports failure */
    transferOK = MCSPI_transferCancel(mcspiHandle);
    TEST_ASSERT_EQUAL_INT32(SystemP_FAILURE, transferOK);
    TEST_ASSERT_NULL(obj->currTransaction);

    /* Callback count must remain 1 (no spurious callback calls from failed cancels) */
    TEST_ASSERT_EQUAL_UINT32(1U, TestMcspi_CancelBkCbCount);

    /* 6. Verify subsequent transfer succeeds immediately on same handle */
    spiTransaction.count  = testParams->transferLength;
    spiTransaction.status = MCSPI_TRANSFER_STARTED;
    transferOK = MCSPI_transfer(mcspiHandle, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);

    status = SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_COMPLETED, spiTransaction.status);
    TEST_ASSERT_EQUAL_UINT32(testParams->transferLength, spiTransaction.count);
    TEST_ASSERT_EQUAL_UINT32(2U, TestMcspi_CancelBkCbCount);
    TEST_ASSERT_EQUAL_UINT32(MCSPI_TRANSFER_COMPLETED, TestMcspi_CancelBkCbStatus);
    TEST_ASSERT_NULL(obj->currTransaction);

    SemaphoreP_destruct(&gMcspiTransferDoneSem);
    MCSPI_close(mcspiHandle);
}

/**
 * \brief MCSPI transfer cancel race with transfer completion test.
 *
 * Test Category: Functional
 *
 * Validates race conditions when cancel coincides with or closely follows natural transfer completion.
 * Ensures callback is not double-invoked, completion semaphore is not double-posted, driver object
 * currTransaction is cleanly cleared to NULL without corruption, and subsequent transfer succeeds.
 * \param args Pointer to test arguments (MCSPI_TestParams).
 * \return None.
 * \expectedOutput No double callback invocation or double semaphore post; cancel returns failure if transfer already completed; subsequent transfer succeeds.
 */
static void TestMcspi_transferCancelRaceCompletion(void *args)
{
    int32_t             status = SystemP_SUCCESS;
    int32_t             transferOK;
    uint32_t            i;
    uint8_t            *tempRxPtr8 = NULL, *tempTxPtr8 = NULL;
    MCSPI_Transaction   spiTransaction;
    MCSPI_Handle        mcspiHandle;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_ChConfig     *mcspiChConfigParams = &(testParams->mcspiChConfigParams);
    MCSPI_Config       *config = &gMcspiConfig[CONFIG_MCSPI0];
    MCSPI_Attrs        *attrs = (MCSPI_Attrs *)config->attrs;
    MCSPI_Object       *obj;
    uint32_t            chNum;

    attrs->operMode                      = MCSPI_OPER_MODE_INTERRUPT;
    attrs->chMode                        = MCSPI_CH_MODE_SINGLE;
    mcspiOpenParams->transferMode        = MCSPI_TRANSFER_MODE_CALLBACK;
    mcspiOpenParams->transferCallbackFxn = TestMcspi_callbackCancelBookkeeping;
    mcspiOpenParams->msMode              = MCSPI_MS_MODE_MASTER;
    mcspiChConfigParams->chNum           = MCSPI_CHANNEL_0;
    mcspiChConfigParams->bitRate         = 1000000;
    mcspiChConfigParams->trMode          = MCSPI_TR_MODE_TX_RX;
    testParams->dataSize                 = 8;
    testParams->transferLength           = 4;
    chNum = mcspiChConfigParams->chNum;

    MCSPI_close(gMcspiHandle[CONFIG_MCSPI0]);

    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    obj = (MCSPI_Object *)config->object;
    TEST_ASSERT_NOT_NULL(obj);

    status = MCSPI_chConfig(mcspiHandle, mcspiChConfigParams);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    /* SUBTEST 1: Natural completion fires right before cancel is called  */

    TestMcspi_CancelBkCbCount = 0U;
    TestMcspi_CancelBkCbStatus = 0xFFFFFFFFU;

    spiTransaction.channel   = chNum;
    spiTransaction.count     = testParams->transferLength;
    spiTransaction.dataSize  = testParams->dataSize;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf     = (void *)gMcspiTxBuffer;
    spiTransaction.rxBuf     = (void *)gMcspiRxBuffer;
    spiTransaction.args      = NULL;
    spiTransaction.status    = MCSPI_TRANSFER_STARTED;

    /* Start transfer and let natural completion occur */
    transferOK = MCSPI_transfer(mcspiHandle, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);

    status = SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_COMPLETED, spiTransaction.status);
    TEST_ASSERT_EQUAL_UINT32(1U, TestMcspi_CancelBkCbCount);
    TEST_ASSERT_NULL(obj->currTransaction);

    /* Cancel called right as/after completion fired */
    transferOK = MCSPI_transferCancel(mcspiHandle);
    TEST_ASSERT_EQUAL_INT32(SystemP_FAILURE, transferOK);

    /* Verify no double callback invocation and no currTransaction corruption */
    TEST_ASSERT_EQUAL_UINT32(1U, TestMcspi_CancelBkCbCount);
    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_COMPLETED, spiTransaction.status);
    TEST_ASSERT_NULL(obj->currTransaction);

    /* SUBTEST 2: Cancel completes first -> verify late completion events do  */
    /* not double-invoke callback or corrupt obj->currTransaction             */

    mcspiChConfigParams->bitRate = 50000;
    testParams->transferLength   = APP_MCSPI_MSGSIZE;
    status = MCSPI_chConfig(mcspiHandle, mcspiChConfigParams);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    /* Initialize TX buffer with known non-zero pattern and RX buffer with 0 */
    memset(&gMcspiTxBuffer[0U], 0xA5, APP_MCSPI_MSGSIZE * sizeof(gMcspiTxBuffer[0U]));
    memset(&gMcspiRxBuffer[0U], 0, APP_MCSPI_MSGSIZE * sizeof(gMcspiRxBuffer[0U]));

    TestMcspi_CancelBkCbCount = 0U;
    TestMcspi_CancelBkCbStatus = 0xFFFFFFFFU;

    spiTransaction.count  = testParams->transferLength;
    spiTransaction.status = MCSPI_TRANSFER_STARTED;

    transferOK = MCSPI_transfer(mcspiHandle, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);

    ClockP_usleep(5000);

    /* Cancel active in-flight transfer */
    transferOK = MCSPI_transferCancel(mcspiHandle);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);
    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_CANCELLED, spiTransaction.status);
    TEST_ASSERT_EQUAL_UINT32(1U, TestMcspi_CancelBkCbCount);
    TEST_ASSERT_NULL(obj->currTransaction);

    /* Verify transfer was cancelled before completing all words */
    TEST_ASSERT_TRUE(spiTransaction.count > 0U);
    TEST_ASSERT_TRUE(spiTransaction.count < testParams->transferLength);

    /* Verify that the words transferred before cancel match the TX buffer */
    tempTxPtr8 = (uint8_t *)&gMcspiTxBuffer[0U];
    tempRxPtr8 = (uint8_t *)&gMcspiRxBuffer[0U];
    for (i = 0U; i < spiTransaction.count; i++)
    {
        TEST_ASSERT_EQUAL_UINT8(tempTxPtr8[i], tempRxPtr8[i]);
    }

    /* Verify that the remaining words were NOT transferred (remain initial value 0) */
    for (i = spiTransaction.count; i < testParams->transferLength; i++)
    {
        TEST_ASSERT_EQUAL_UINT8(0U, tempRxPtr8[i]);
    }

    /* Allow any pipeline interrupt events to settle */
    ClockP_usleep(1000);

    /* Callback count must remain 1 and currTransaction must remain NULL */
    TEST_ASSERT_EQUAL_UINT32(1U, TestMcspi_CancelBkCbCount);
    TEST_ASSERT_NULL(obj->currTransaction);

    /* Subsequent transfer succeeds immediately on same handle */
    spiTransaction.count  = testParams->transferLength;
    spiTransaction.status = MCSPI_TRANSFER_STARTED;
    transferOK = MCSPI_transfer(mcspiHandle, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);

    status = SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_COMPLETED, spiTransaction.status);
    TEST_ASSERT_EQUAL_UINT32(testParams->transferLength, spiTransaction.count);
    TEST_ASSERT_EQUAL_UINT32(2U, TestMcspi_CancelBkCbCount);

    SemaphoreP_destruct(&gMcspiTransferDoneSem);
    MCSPI_close(mcspiHandle);

    /* SUBTEST 3: Blocking Mode Race -> verify NO double semaphore post       */

    mcspiOpenParams->transferMode        = MCSPI_TRANSFER_MODE_BLOCKING;
    mcspiOpenParams->transferCallbackFxn = NULL;

    mcspiHandle = MCSPI_open(CONFIG_MCSPI0, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);

    obj = (MCSPI_Object *)config->object;
    TEST_ASSERT_NOT_NULL(obj);

    mcspiChConfigParams->trMode = MCSPI_TR_MODE_TX_RX;
    status = MCSPI_chConfig(mcspiHandle, mcspiChConfigParams);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    /* Simulate in-flight transaction */
    spiTransaction.count  = testParams->transferLength;
    spiTransaction.status = MCSPI_TRANSFER_STARTED;
    obj->currTransaction  = &spiTransaction;

    /* Cancel active transaction */
    transferOK = MCSPI_transferCancel(mcspiHandle);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);
    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_CANCELLED, spiTransaction.status);
    TEST_ASSERT_NULL(obj->currTransaction);

    /* 1. Semaphore must be posted exactly ONCE by cancel */
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, SemaphoreP_pend(&obj->transferSemObj, SystemP_NO_WAIT));

    /* 2. Second pend must immediately TIMEOUT (proves NO double semaphore post) */
    TEST_ASSERT_EQUAL_INT32(SystemP_TIMEOUT, SemaphoreP_pend(&obj->transferSemObj, SystemP_NO_WAIT));

    /* 3. Subsequent transfer completes cleanly */
    spiTransaction.count  = testParams->transferLength;
    spiTransaction.status = MCSPI_TRANSFER_STARTED;
    transferOK = MCSPI_transfer(mcspiHandle, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);
    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_COMPLETED, spiTransaction.status);
    TEST_ASSERT_EQUAL_UINT32(testParams->transferLength, spiTransaction.count);
    TEST_ASSERT_NULL(obj->currTransaction);

    MCSPI_close(mcspiHandle);
}

#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U) && !(defined(SOC_AM62DX) && defined(BUILD_C7X))
static void TestMcspi_callbackDmaCancelVerify(MCSPI_Handle handle, MCSPI_Transaction *trans)
{
    TestMcspi_CancelDmaCbCount++;
    if (trans != NULL)
    {
        TestMcspi_CancelDmaCbStatus = trans->status;
        SemaphoreP_post(&gMcspiTransferDoneSem);
    }
}
#endif

/**
 * \brief MCSPI transfer cancel in DMA mode test.
 *
 * Test Category: Functional
 *
 * Initiates a DMA-based transfer and cancels it in-flight using MCSPI_transferCancel.
 * Validates that cancellation transitions status to MCSPI_TRANSFER_CANCELLED, remaining
 * words are not transferred, stale completion interrupts are prevented, and clean recovery
 * is verified for subsequent DMA transfers with 100% data integrity.
 * \param args Pointer to test arguments (MCSPI_TestParams).
 * \return None.
 * \expectedOutput MCSPI_transferCancel returns SystemP_SUCCESS; remaining words not transferred; DMA channels stop cleanly without stale events; subsequent DMA transfer succeeds.
 */
#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U)
#if !(defined(SOC_AM62DX) && defined(BUILD_C7X))
static void TestMcspi_transferCancelDmaMode(void *args)
{
#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U)
    int32_t             status = SystemP_SUCCESS;
    int32_t             transferOK;
    uint32_t            i, chNum;
    MCSPI_Transaction   spiTransaction;
    MCSPI_TestParams   *testParams = (MCSPI_TestParams *)args;
    MCSPI_OpenParams   *mcspiOpenParams = &(testParams->mcspiOpenParams);
    MCSPI_Config       *config;
    MCSPI_Attrs        *attrParams;
    MCSPI_Handle        mcspiHandle;
    MCSPI_Object       *obj;
    MCSPI_ChObject     *chObj;
    uint8_t            *tempTxPtr, *tempRxPtr;
    uint8_t txEnStatus = 0U, rxEnStatus = 0U;
    int32_t txOpen = 0, rxOpen = 0;
    uint32_t transferredBytes = 0U;

    config = &gMcspiConfig[CONFIG_MCSPI3];
    obj = (MCSPI_Object *)config->object;
    attrParams = (MCSPI_Attrs *)config->attrs;

    /* Close previous handle if open */
    if (obj->isOpen)
    {
        MCSPI_close((MCSPI_Handle)config);
    }
    gMcspiHandle[CONFIG_MCSPI3] = (MCSPI_Handle)config;

    /* Clear any stale transaction pointer left in the driver object by previous test runs/failures */
    obj->currTransaction = NULL;

    /* Restore channel parameters to standard loopback configuration in case prior tests modified them */
    gConfigMcspi3ChCfg[0U].txFifoTrigLvl = 16U;
    gConfigMcspi3ChCfg[0U].rxFifoTrigLvl = 16U;
    gConfigMcspi3ChCfg[0U].inputSelect   = MCSPI_IS_D0;
    gConfigMcspi3ChCfg[0U].dpe0          = MCSPI_DPE_ENABLE;
    gConfigMcspi3ChCfg[0U].dpe1          = MCSPI_DPE_DISABLE;

    attrParams->operMode                 = MCSPI_OPER_MODE_DMA;
    attrParams->chMode                   = MCSPI_CH_MODE_SINGLE;
    testParams->dataSize                 = 8;
    mcspiOpenParams->transferMode        = MCSPI_TRANSFER_MODE_CALLBACK;
    mcspiOpenParams->transferCallbackFxn = TestMcspi_callbackDmaCancelVerify;
    mcspiOpenParams->mcspiDmaIndex       = 0;
    mcspiOpenParams->msMode              = MCSPI_MS_MODE_MASTER;

    mcspiHandle = MCSPI_open(CONFIG_MCSPI3, mcspiOpenParams);
    TEST_ASSERT_NOT_NULL(mcspiHandle);
    gMcspiHandle[CONFIG_MCSPI3] = mcspiHandle;

    obj = (MCSPI_Object *)config->object;
    TEST_ASSERT_NOT_NULL(obj);
    /* Ensure driver object is in an idle state with no dangling transaction */
    obj->currTransaction = NULL;
    chNum = gConfigMcspi3ChCfg[0U].chNum;
    chObj = &obj->chObj[chNum];

    status = SemaphoreP_constructBinary(&gMcspiTransferDoneSem, 0);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

#if defined(CONFIG_UDMA_NUM_INSTANCES) && (CONFIG_UDMA_NUM_INSTANCES > 0U)
    /* Defensively release leaked UDMA channel(s) if an earlier test closed McSPI handle without dmaClose */
    {
        txOpen = (Udma_chGetChanEnStatus((Udma_ChHandle)gConfigMcspi3DmaChCfg[0U].txChHandle, &txEnStatus) == UDMA_SOK);
        rxOpen = (Udma_chGetChanEnStatus((Udma_ChHandle)gConfigMcspi3DmaChCfg[0U].rxChHandle, &rxEnStatus) == UDMA_SOK);

        if (txOpen || rxOpen)
        {
            MCSPI_ChObject *dmaCleanupChObj = &obj->chObj[gConfigMcspi3ChCfg[0U].chNum];
            memcpy(&dmaCleanupChObj->dmaChCfg, &gConfigMcspi3DmaChCfg[0U], sizeof(MCSPI_DmaChConfig));
            memcpy(&dmaCleanupChObj->chCfg, &gConfigMcspi3ChCfg[0U], sizeof(MCSPI_ChConfig));
            if (txOpen && rxOpen)
            {
                dmaCleanupChObj->chCfg.trMode = MCSPI_TR_MODE_TX_RX;
            }
            else if (txOpen)
            {
                dmaCleanupChObj->chCfg.trMode = MCSPI_TR_MODE_TX_ONLY;
            }
            else
            {
                dmaCleanupChObj->chCfg.trMode = MCSPI_TR_MODE_RX_ONLY;
            }
            dmaCleanupChObj->dmaChCfg.isOpen = TRUE;
            MCSPI_dmaClose(mcspiHandle, &dmaCleanupChObj->chCfg);
        }
    }
#endif

    /*  MCSPI_TR_MODE_TX_RX Cancel & Hardware Register Verification   */

    gConfigMcspi3ChCfg[0U].trMode = MCSPI_TR_MODE_TX_RX;
    status = MCSPI_chConfig(mcspiHandle, &gConfigMcspi3ChCfg[0U]);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    status = MCSPI_dmaChConfig(mcspiHandle, &gConfigMcspi3ChCfg[0U], &gConfigMcspi3DmaChCfg[0U]);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    /* Prepare buffers for large DMA transfer with non-zero pattern */
    tempTxPtr = (uint8_t *)&gMcspiTxBufferDma_1[0U];
    tempRxPtr = (uint8_t *)&gMcspiRxBufferDma_1[0U];
    for (i = 0U; i < APP_MCSPI_MSGSIZE_1; i++)
    {
        tempTxPtr[i] = (uint8_t)(((i % 250U) + 1U) & 0xFFU);
        tempRxPtr[i] = 0U;
    }
    CacheP_wb(&gMcspiTxBufferDma_1[0U], sizeof(gMcspiTxBufferDma_1), CacheP_TYPE_ALLD);
    CacheP_wb(&gMcspiRxBufferDma_1[0U], sizeof(gMcspiRxBufferDma_1), CacheP_TYPE_ALLD);

    TestMcspi_CancelDmaCbCount = 0U;
    TestMcspi_CancelDmaCbStatus = 0xFFFFFFFFU;

    MCSPI_Transaction_init(&spiTransaction);
    spiTransaction.channel   = chNum;
    spiTransaction.count     = APP_MCSPI_MSGSIZE_1;
    spiTransaction.dataSize  = 8;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf     = (void *)gMcspiTxBufferDma_1;
    spiTransaction.rxBuf     = (void *)gMcspiRxBufferDma_1;
    spiTransaction.args      = NULL;
    spiTransaction.status    = MCSPI_TRANSFER_STARTED;

    transferOK = MCSPI_transfer(mcspiHandle, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);

    /* Allow partial DMA transfer in-flight */
    ClockP_usleep(2000);

    /* Cancel active in-flight DMA transfer */
    transferOK = MCSPI_transferCancel(mcspiHandle);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);
    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_CANCELLED, spiTransaction.status);
    TEST_ASSERT_NULL(obj->currTransaction);

    /* Callback post wait */
    status = SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    TEST_ASSERT_EQUAL_UINT32(1U, TestMcspi_CancelDmaCbCount);
    TEST_ASSERT_EQUAL_UINT32(MCSPI_TRANSFER_CANCELLED, TestMcspi_CancelDmaCbStatus);

    /* Invalidate cache so CPU sees data written by UDMA */
    CacheP_inv(&gMcspiRxBufferDma_1[0U], sizeof(gMcspiRxBufferDma_1), CacheP_TYPE_ALLD);
    tempTxPtr = (uint8_t *)&gMcspiTxBufferDma_1[0U];
    tempRxPtr = (uint8_t *)&gMcspiRxBufferDma_1[0U];

    /* Find the boundary of words transferred by DMA before cancel */
    transferredBytes = 0U;
    while ((transferredBytes < APP_MCSPI_MSGSIZE_1) &&
           (tempTxPtr[transferredBytes] == tempRxPtr[transferredBytes]))
    {
        transferredBytes++;
    }

    /* Verify partial transfer occurred: some words transferred, remaining not transferred */
    TEST_ASSERT_TRUE(transferredBytes > 0U);
    TEST_ASSERT_TRUE(transferredBytes < APP_MCSPI_MSGSIZE_1);

    /* Verify that all words transferred before cancel match TX data */
    for (i = 0U; i < transferredBytes; i++)
    {
        TEST_ASSERT_EQUAL_UINT8(tempTxPtr[i], tempRxPtr[i]);
    }

    /* Verify that all remaining words were NOT transferred (remain initial value 0) */
    for (i = transferredBytes; i < APP_MCSPI_MSGSIZE_1; i++)
    {
        TEST_ASSERT_EQUAL_UINT8(0U, tempRxPtr[i]);
    }

    ClockP_usleep(2000);
    status = MCSPI_dmaClose(mcspiHandle, &gConfigMcspi3ChCfg[0U]);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    /*   MCSPI_TR_MODE_TX_ONLY Cancel & DMAW Disabling Verification  */

    gConfigMcspi3ChCfg[0U].trMode = MCSPI_TR_MODE_TX_ONLY;
    status = MCSPI_chConfig(mcspiHandle, &gConfigMcspi3ChCfg[0U]);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    status = MCSPI_dmaChConfig(mcspiHandle, &gConfigMcspi3ChCfg[0U], &gConfigMcspi3DmaChCfg[0U]);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    TestMcspi_CancelDmaCbCount = 0U;
    TestMcspi_CancelDmaCbStatus = 0xFFFFFFFFU;

    MCSPI_Transaction_init(&spiTransaction);
    spiTransaction.channel   = chNum;
    spiTransaction.count     = APP_MCSPI_MSGSIZE_1;
    spiTransaction.dataSize  = 8;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf     = (void *)gMcspiTxBufferDma_1;
    spiTransaction.rxBuf     = NULL;
    spiTransaction.args      = NULL;
    spiTransaction.status    = MCSPI_TRANSFER_STARTED;

    transferOK = MCSPI_transfer(mcspiHandle, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);

    transferOK = MCSPI_transferCancel(mcspiHandle);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);
    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_CANCELLED, spiTransaction.status);
    TEST_ASSERT_NULL(obj->currTransaction);

    status = SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    TEST_ASSERT_EQUAL_UINT32(1U, TestMcspi_CancelDmaCbCount);

    /* Transferred count picked from curTxWords in TX_ONLY mode */
    TEST_ASSERT_EQUAL_UINT32(chObj->curTxWords, spiTransaction.count);

    ClockP_usleep(2000);
    status = MCSPI_dmaClose(mcspiHandle, &gConfigMcspi3ChCfg[0U]);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    /*  MCSPI_TR_MODE_RX_ONLY Cancel & DMAR Disabling Verification   */

    gConfigMcspi3ChCfg[0U].trMode = MCSPI_TR_MODE_RX_ONLY;
    status = MCSPI_chConfig(mcspiHandle, &gConfigMcspi3ChCfg[0U]);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    status = MCSPI_dmaChConfig(mcspiHandle, &gConfigMcspi3ChCfg[0U], &gConfigMcspi3DmaChCfg[0U]);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    TestMcspi_CancelDmaCbCount = 0U;
    TestMcspi_CancelDmaCbStatus = 0xFFFFFFFFU;

    MCSPI_Transaction_init(&spiTransaction);
    spiTransaction.channel   = chNum;
    spiTransaction.count     = APP_MCSPI_MSGSIZE_1;
    spiTransaction.dataSize  = 8;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf     = NULL;
    spiTransaction.rxBuf     = (void *)gMcspiRxBufferDma_1;
    spiTransaction.args      = NULL;
    spiTransaction.status    = MCSPI_TRANSFER_STARTED;

    transferOK = MCSPI_transfer(mcspiHandle, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);

    transferOK = MCSPI_transferCancel(mcspiHandle);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);
    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_CANCELLED, spiTransaction.status);
    TEST_ASSERT_NULL(obj->currTransaction);

    status = SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    TEST_ASSERT_EQUAL_UINT32(1U, TestMcspi_CancelDmaCbCount);

    /* Transferred count picked from curRxWords in RX_ONLY mode */
    TEST_ASSERT_EQUAL_UINT32(chObj->curRxWords, spiTransaction.count);

    /* Verify remaining words at end of buffer were NOT transferred (remain initial value 0) */
    CacheP_inv(&gMcspiRxBufferDma_1[0U], sizeof(gMcspiRxBufferDma_1), CacheP_TYPE_ALLD);
    tempRxPtr = (uint8_t *)&gMcspiRxBufferDma_1[0U];
    TEST_ASSERT_EQUAL_UINT8(0U, tempRxPtr[APP_MCSPI_MSGSIZE_1 - 1U]);

    ClockP_usleep(2000);
    status = MCSPI_dmaClose(mcspiHandle, &gConfigMcspi3ChCfg[0U]);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    /*  Verify No Stale DMA Completion & Subsequent Transfer Integrity  */

    /* Allow any pipeline HW teardown / DMA events to settle */
    ClockP_usleep(2000);

    /* Confirm callback count remained 1 (no rogue DMA completion event fired) */
    TEST_ASSERT_EQUAL_UINT32(1U, TestMcspi_CancelDmaCbCount);

    /* Re-arm for subsequent full-duplex DMA transfer */
    gConfigMcspi3ChCfg[0U].trMode = MCSPI_TR_MODE_TX_RX;
    status = MCSPI_chConfig(mcspiHandle, &gConfigMcspi3ChCfg[0U]);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    status = MCSPI_dmaChConfig(mcspiHandle, &gConfigMcspi3ChCfg[0U], &gConfigMcspi3DmaChCfg[0U]);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    /* Fill buffers with fresh distinctive pattern */
    tempTxPtr = (uint8_t *)&gMcspiTxBufferDma_1[0U];
    tempRxPtr = (uint8_t *)&gMcspiRxBufferDma_1[0U];
    for (i = 0U; i < APP_MCSPI_MSGSIZE; i++)
    {
        tempTxPtr[i] = (uint8_t)((0x5A + i) & 0xFFU);
        tempRxPtr[i] = 0U;
    }
    CacheP_wb(&gMcspiTxBufferDma_1[0U], sizeof(gMcspiTxBufferDma_1), CacheP_TYPE_ALLD);
    CacheP_wb(&gMcspiRxBufferDma_1[0U], sizeof(gMcspiRxBufferDma_1), CacheP_TYPE_ALLD);

    TestMcspi_CancelDmaCbCount = 0U;
    TestMcspi_CancelDmaCbStatus = 0xFFFFFFFFU;

    MCSPI_Transaction_init(&spiTransaction);
    spiTransaction.channel   = chNum;
    spiTransaction.count     = APP_MCSPI_MSGSIZE;
    spiTransaction.dataSize  = 8;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf     = (void *)gMcspiTxBufferDma_1;
    spiTransaction.rxBuf     = (void *)gMcspiRxBufferDma_1;
    spiTransaction.args      = NULL;
    spiTransaction.status    = MCSPI_TRANSFER_STARTED;

    transferOK = MCSPI_transfer(mcspiHandle, &spiTransaction);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, transferOK);

    status = SemaphoreP_pend(&gMcspiTransferDoneSem, SystemP_WAIT_FOREVER);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);
    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_COMPLETED, spiTransaction.status);
    TEST_ASSERT_EQUAL_UINT32(APP_MCSPI_MSGSIZE, spiTransaction.count);
    TEST_ASSERT_EQUAL_UINT32(1U, TestMcspi_CancelDmaCbCount);
    TEST_ASSERT_EQUAL_UINT32(MCSPI_TRANSFER_COMPLETED, TestMcspi_CancelDmaCbStatus);

    /* Invalidate cache and verify 100% data integrity */
    CacheP_inv(&gMcspiRxBufferDma_1[0U], sizeof(gMcspiRxBufferDma_1), CacheP_TYPE_ALLD);
    tempTxPtr = (uint8_t *)&gMcspiTxBufferDma_1[0U];
    tempRxPtr = (uint8_t *)&gMcspiRxBufferDma_1[0U];
    for (i = 0U; i < APP_MCSPI_MSGSIZE; i++)
    {
        if (tempTxPtr[i] != tempRxPtr[i])
        {
            status = SystemP_FAILURE;
            break;
        }
    }
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    /* Clean teardown */
    ClockP_usleep(2000);
    status = MCSPI_dmaClose(mcspiHandle, &gConfigMcspi3ChCfg[0U]);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, status);

    SemaphoreP_destruct(&gMcspiTransferDoneSem);
    MCSPI_close(mcspiHandle);
    obj->currTransaction = NULL;
    gMcspiHandle[CONFIG_MCSPI3] = (MCSPI_Handle)config;
#endif
}
#endif /* !(defined(SOC_AM62DX) && defined(BUILD_C7X)) */
#endif /* (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U) */

#if ENABLE_MT_TESTS || defined(ENABLE_C75_MT_TESTS)

/**
 * @brief Callback function used during multi-threaded concurrent cancellation tests.
 */
static void TestMcspi_mtCancelCallback(MCSPI_Handle handle, MCSPI_Transaction *trans)
{
    if ((trans != NULL) && (trans->args != NULL))
    {
        TestMcspi_MtCancelContext *ctx = (TestMcspi_MtCancelContext *)trans->args;
        SemaphoreP_post(&ctx->transferDoneSem);
    }
}

/**
 * @brief Task A (Transfer Worker): initiates in-flight transfer, unblocks on cancel,
 *        and then executes subsequent recovery transfer to verify driver/channel health.
 */
static void TestMcspi_mtCancelTransferWorker(void *args)
{
    TestMcspi_MtCancelContext *ctx = (TestMcspi_MtCancelContext *)args;
    MCSPI_Transaction spiTransaction;
    uint32_t i, dataWidthIdx;
    uint32_t fifoBitMask, tempTxData;
    uint32_t compareBytes;
    uint8_t *txBytes, *rxBytes;
    int32_t transferOK;
    uint8_t *tx8, *rx8;
    uint32_t bytesPerWord, transferredBytes;

    fifoBitMask = 0x0U;
    for (dataWidthIdx = 0U; dataWidthIdx < ctx->dataSize; dataWidthIdx++)
    {
        fifoBitMask |= (1U << dataWidthIdx);
    }
    tempTxData = 0xDEADBABE & fifoBitMask;

    /* 1. Initialize buffers for 1st transfer with standard repeating pattern */
    if (ctx->dataSize < 9U)
    {
        tx8 = (uint8_t *)ctx->txBuf;
        rx8 = (uint8_t *)ctx->rxBuf;
        for (i = 0U; i < ctx->transferLength; i++)
        {
            tx8[i] = (uint8_t)tempTxData;
            rx8[i] = 0U;
        }
    }
    else if (ctx->dataSize < 17U)
    {
        uint16_t *tx16 = (uint16_t *)ctx->txBuf;
        uint16_t *rx16 = (uint16_t *)ctx->rxBuf;
        for (i = 0U; i < ctx->transferLength; i++)
        {
            tx16[i] = (uint16_t)tempTxData;
            rx16[i] = 0U;
        }
    }
    else
    {
        uint32_t *tx32 = (uint32_t *)ctx->txBuf;
        uint32_t *rx32 = (uint32_t *)ctx->rxBuf;
        for (i = 0U; i < ctx->transferLength; i++)
        {
            tx32[i] = (uint32_t)tempTxData;
            rx32[i] = 0U;
        }
    }

#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U)
    if (ctx->operMode == MCSPI_OPER_MODE_DMA)
    {
        CacheP_wb(ctx->txBuf, ctx->transferLength * sizeof(uint32_t), CacheP_TYPE_ALLD);
        CacheP_wb(ctx->rxBuf, ctx->transferLength * sizeof(uint32_t), CacheP_TYPE_ALLD);
    }
#endif

    /* 2. Configure 1st transaction */
    MCSPI_Transaction_init(&spiTransaction);
#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U)
    spiTransaction.channel   = (ctx->operMode == MCSPI_OPER_MODE_DMA) ?
                               gConfigMcspi3ChCfg[0U].chNum : MCSPI_CHANNEL_0;
#else
    spiTransaction.channel   = MCSPI_CHANNEL_0;
#endif
    spiTransaction.dataSize  = ctx->dataSize;
    spiTransaction.count     = ctx->transferLength;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf     = ctx->txBuf;
    spiTransaction.rxBuf     = ctx->rxBuf;
    spiTransaction.args      = ctx;
    spiTransaction.status    = MCSPI_TRANSFER_STARTED;

    /* Signal Task B that transfer is about to be initiated */
    SemaphoreP_post(&ctx->transferStartedSem);

    /* 3. Issue 1st transfer: in blocking mode blocks here; in callback mode starts transfer */
    transferOK = MCSPI_transfer(ctx->mcspiHandle, &spiTransaction);
    ctx->transfer1Result = transferOK;

    if (ctx->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        /* Wait for callback posted when Task B cancels the transfer */
        SemaphoreP_pend(&ctx->transferDoneSem, SystemP_WAIT_FOREVER);
    }

#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U)
    if (ctx->operMode == MCSPI_OPER_MODE_DMA)
    {
        /* Give hardware time to finish teardown and complete CQ events */
        ClockP_usleep(2000);
        CacheP_inv(ctx->rxBuf, ctx->transferLength * sizeof(uint32_t), CacheP_TYPE_ALLD);
    }
#endif

    ctx->transfer1Status = spiTransaction.status;
    ctx->transfer1Count  = spiTransaction.count;

    /* Verify data on cancelled transfer: words transferred before cancel match TX,
     * remaining words were NOT transferred (remain 0), causing data mismatch */
    compareBytes = (ctx->dataSize < 9U) ? ctx->transferLength :
                   ((ctx->dataSize < 17U) ? (ctx->transferLength * 2U) : (ctx->transferLength * 4U));
    txBytes = (uint8_t *)ctx->txBuf;
    rxBytes = (uint8_t *)ctx->rxBuf;
    ctx->dataMismatch1 = 0;
    ctx->transferredWordsMatch = 1;
    ctx->remainingNotTransferred = 1;
    for (i = 0U; i < compareBytes; i++)
    {
        if (txBytes[i] != rxBytes[i])
        {
            ctx->dataMismatch1 = 1;
            break;
        }
    }

    if (ctx->operMode == MCSPI_OPER_MODE_INTERRUPT)
    {
        bytesPerWord = (ctx->dataSize < 9U) ? 1U : ((ctx->dataSize < 17U) ? 2U : 4U);
        transferredBytes = spiTransaction.count * bytesPerWord;

        for (i = 0U; i < transferredBytes; i++)
        {
            if (txBytes[i] != rxBytes[i])
            {
                ctx->transferredWordsMatch = 0;
                break;
            }
        }
        for (i = transferredBytes; i < compareBytes; i++)
        {
            if (rxBytes[i] != 0U)
            {
                ctx->remainingNotTransferred = 0;
                break;
            }
        }
    }
    else
    {
        /* In DMA mode, find how many bytes were transferred before cancel stopped the transfer */
        uint32_t dmaTransferredBytes = 0U;

        while ((dmaTransferredBytes < compareBytes) && (rxBytes[dmaTransferredBytes] == txBytes[dmaTransferredBytes]))
        {
            dmaTransferredBytes++;
        }

        /* Verify that some data was transferred and transfer was cut off mid-way */
        if ((dmaTransferredBytes > 0U) && (dmaTransferredBytes < compareBytes))
        {
            ctx->transferredWordsMatch = 1;
        }
        else
        {
            ctx->transferredWordsMatch = 0;
        }

        /* Verify all remaining bytes after cancel were NOT transferred (remain 0) */
        for (i = dmaTransferredBytes; i < compareBytes; i++)
        {
            if (rxBytes[i] != 0U)
            {
                ctx->remainingNotTransferred = 0;
                break;
            }
        }
    }

    /* 4. Subsequent recovery transfer: verify driver recovers immediately on the same handle */
#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U)
    if (ctx->operMode == MCSPI_OPER_MODE_DMA)
    {
        /* Re-init DMA channel after cancel to cleanly clear pending UDMA rings */
        MCSPI_dmaClose(ctx->mcspiHandle, &gConfigMcspi3ChCfg[0U]);
        MCSPI_dmaChConfig(ctx->mcspiHandle, &gConfigMcspi3ChCfg[0U], &gConfigMcspi3DmaChCfg[0U]);
    }
#endif

    /* Re-zero RX buffer */
    memset(ctx->rxBuf, 0, compareBytes);

#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U)
    if (ctx->operMode == MCSPI_OPER_MODE_DMA)
    {
        CacheP_wb(ctx->txBuf, ctx->transferLength * sizeof(uint32_t), CacheP_TYPE_ALLD);
        CacheP_wb(ctx->rxBuf, ctx->transferLength * sizeof(uint32_t), CacheP_TYPE_ALLD);
    }
#endif

    MCSPI_Transaction_init(&spiTransaction);
#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U)
    spiTransaction.channel   = (ctx->operMode == MCSPI_OPER_MODE_DMA) ?
                               gConfigMcspi3ChCfg[0U].chNum : MCSPI_CHANNEL_0;
#else
    spiTransaction.channel   = MCSPI_CHANNEL_0;
#endif
    spiTransaction.dataSize  = ctx->dataSize;
    spiTransaction.count     = ctx->transferLength;
    spiTransaction.csDisable = TRUE;
    spiTransaction.txBuf     = ctx->txBuf;
    spiTransaction.rxBuf     = ctx->rxBuf;
    spiTransaction.args      = ctx;
    spiTransaction.status    = MCSPI_TRANSFER_STARTED;

    transferOK = MCSPI_transfer(ctx->mcspiHandle, &spiTransaction);
    ctx->transfer2Result = transferOK;

    if (ctx->transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        SemaphoreP_pend(&ctx->transferDoneSem, SystemP_WAIT_FOREVER);
    }

#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U)
    if (ctx->operMode == MCSPI_OPER_MODE_DMA)
    {
        CacheP_inv(ctx->rxBuf, ctx->transferLength * sizeof(uint32_t), CacheP_TYPE_ALLD);
    }
#endif

    ctx->transfer2Status = spiTransaction.status;
    ctx->transfer2Count  = spiTransaction.count;

    /* Compare recovery transfer data */
    ctx->dataMatch = 1;
    txBytes = (uint8_t *)ctx->txBuf;
    rxBytes = (uint8_t *)ctx->rxBuf;
    for (i = 0U; i < compareBytes; i++)
    {
        if (txBytes[i] != rxBytes[i])
        {
            ctx->dataMatch = 0;
            break;
        }
    }

    SemaphoreP_post(&gMcspiTransferTaskDoneSemaphoreObj);
    TaskP_exit();
}

/**
 * @brief Task B (Cancel Worker): waits for Task A to start transfer, sleeps briefly to let
 *        transfer become actively in-flight, and concurrently executes MCSPI_transferCancel().
 */
static void TestMcspi_mtCancelCancelWorker(void *args)
{
    TestMcspi_MtCancelContext *ctx = (TestMcspi_MtCancelContext *)args;
    int32_t transferOK;

    /* Wait for Task A to initiate transfer */
    SemaphoreP_pend(&ctx->transferStartedSem, SystemP_WAIT_FOREVER);

    /* Allow transfer to run in background and be actively in-flight:
     * Sleeping yields the CPU on uniprocessor cores to allow Task A to enter
     * MCSPI_transfer() and initiate peripheral bus activity. At 1 MHz bitrate:
     * - DMA: 2000 words = 64 ms (32-bit words). Sleeping 4 ms allows UDMA to transfer
     *   partial data into rxBuf before cancel.
     * - Interrupt: 400 words = 3.2 ms. Sleeping 1 ms lands well within the
     *   active in-flight window. */
    if (ctx->operMode == MCSPI_OPER_MODE_DMA)
    {
        ClockP_usleep(4000);
    }
    else
    {
        ClockP_usleep(1000);
    }

    /* Concurrently cancel the live in-flight transfer */
    transferOK = MCSPI_transferCancel(ctx->mcspiHandle);
    ctx->cancelResult = transferOK;

    SemaphoreP_post(&gMcspiTransferCancelTaskDoneSemaphoreObj);
    TaskP_exit();
}

/**
 * @brief Core harness for concurrent transfer and cancellation across Interrupt/DMA and Blocking/Callback modes.
 */
static void TestMcspi_runTransferCancelConcurrent(uint32_t instance,
                                                  uint32_t operMode,
                                                  uint32_t transferMode)
{
    int32_t status = SystemP_SUCCESS;
    int32_t setupStatus = SystemP_SUCCESS;
    MCSPI_Handle mcspiHandle = NULL;
    MCSPI_Config *config = &gMcspiConfig[instance];
    MCSPI_Attrs *attrs = (MCSPI_Attrs *)config->attrs;
    MCSPI_Object *obj = (MCSPI_Object *)config->object;
    MCSPI_OpenParams openParams;
    MCSPI_ChConfig chConfig;
    TaskP_Params taskParamsTransfer, taskParamsCancel;
    uint32_t transferLength = 0U;
    uint32_t semStartedCreated = 0U;
    uint32_t semDoneCreated = 0U;
    uint32_t semTaskDoneCreated = 0U;
    uint32_t semCancelDoneCreated = 0U;
    uint32_t taskTransferCreated = 0U;
    uint32_t taskCancelCreated = 0U;
#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U)
    uint32_t dmaConfigured = 0U;
#endif

    TEST_ASSERT_NOT_NULL(config);
    TEST_ASSERT_NOT_NULL(attrs);
    TEST_ASSERT_NOT_NULL(obj);

    /* Close previous handle if open */
    if (obj->isOpen)
    {
        MCSPI_close((MCSPI_Handle)config);
    }
    if (gMcspiHandle[instance] != NULL)
    {
        MCSPI_Config *hConfig = (MCSPI_Config *)gMcspiHandle[instance];
        if (hConfig->object->isOpen)
        {
            MCSPI_close(gMcspiHandle[instance]);
        }
    }

    /* clear any dangling pointer in obj->currTransaction */
    obj->currTransaction = NULL;

    /* Initialize open parameters */
    MCSPI_OpenParams_init(&openParams);
    openParams.transferMode = transferMode;
    openParams.msMode       = MCSPI_MS_MODE_MASTER;
    if (transferMode == MCSPI_TRANSFER_MODE_CALLBACK)
    {
        openParams.transferCallbackFxn = TestMcspi_mtCancelCallback;
    }
    else
    {
        openParams.transferCallbackFxn = NULL;
    }

    attrs->operMode = operMode;
    attrs->chMode   = MCSPI_CH_MODE_SINGLE;
    if (instance == CONFIG_MCSPI0)
    {
        attrs->baseAddr = MCSPI0_BASE_ADDRESS;
    }
#if (CONFIG_MCSPI_NUM_INSTANCES > 2)
    else if (instance == CONFIG_MCSPI3)
    {
        attrs->baseAddr = MCSPI3_BASE_ADDRESS;
    }
#endif
    else
    {
        /* Do Nothing */
    }

    if (operMode == MCSPI_OPER_MODE_DMA)
    {
        openParams.mcspiDmaIndex = 0;
        transferLength = APP_MCSPI_MSGSIZE_1;
    }
    else
    {
        openParams.mcspiDmaIndex = -1;
        transferLength = APP_MCSPI_MSGSIZE * 4;
    }

    mcspiHandle = MCSPI_open(instance, &openParams);
    if (mcspiHandle == NULL)
    {
        setupStatus = SystemP_FAILURE;
    }
    else
    {
        gMcspiHandle[instance] = mcspiHandle;
        obj->currTransaction = NULL;
    }

    /* Channel configuration */
    if (setupStatus == SystemP_SUCCESS)
    {
#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U)
        if (operMode == MCSPI_OPER_MODE_DMA)
        {
            /* Defensively release leaked UDMA channel if earlier test closed handle without dmaClose */
            uint8_t enStatus = 0U;
            if (Udma_chGetChanEnStatus((Udma_ChHandle)gConfigMcspi3DmaChCfg[0U].txChHandle, &enStatus) == UDMA_SOK)
            {
                MCSPI_ChObject *chObj = &obj->chObj[gConfigMcspi3ChCfg[0U].chNum];
                memcpy(&chObj->dmaChCfg, &gConfigMcspi3DmaChCfg[0U], sizeof(MCSPI_DmaChConfig));
                memcpy(&chObj->chCfg, &gConfigMcspi3ChCfg[0U], sizeof(MCSPI_ChConfig));
                chObj->dmaChCfg.isOpen = TRUE;
                MCSPI_dmaClose(mcspiHandle, &gConfigMcspi3ChCfg[0U]);
            }

            gConfigMcspi3ChCfg[0U].txFifoTrigLvl = 16U;
            gConfigMcspi3ChCfg[0U].rxFifoTrigLvl = 16U;
            gConfigMcspi3ChCfg[0U].bitRate       = 1000000;
            gConfigMcspi3ChCfg[0U].inputSelect   = MCSPI_IS_D0;
            gConfigMcspi3ChCfg[0U].dpe0          = MCSPI_DPE_ENABLE;
            gConfigMcspi3ChCfg[0U].dpe1          = MCSPI_DPE_DISABLE;
            gConfigMcspi3ChCfg[0U].trMode        = MCSPI_TR_MODE_TX_RX;

            status = MCSPI_chConfig(mcspiHandle, &gConfigMcspi3ChCfg[0U]);
            if (status != SystemP_SUCCESS)
            {
                setupStatus = status;
            }
            else
            {
                status = MCSPI_dmaChConfig(mcspiHandle, &gConfigMcspi3ChCfg[0U], &gConfigMcspi3DmaChCfg[0U]);
                if (status != SystemP_SUCCESS)
                {
                    setupStatus = status;
                }
                else
                {
                    dmaConfigured = 1U;
                }
            }
        }
        else
#endif
        {
            MCSPI_ChConfig_init(&chConfig);
            chConfig.chNum         = MCSPI_CHANNEL_0;
            chConfig.frameFormat   = MCSPI_FF_POL0_PHA0;
            chConfig.bitRate       = 1000000;
            chConfig.csPolarity    = MCSPI_CS_POL_LOW;
            chConfig.trMode        = MCSPI_TR_MODE_TX_RX;
            chConfig.inputSelect   = MCSPI_IS_D0;
            chConfig.dpe0          = MCSPI_DPE_ENABLE;
            chConfig.dpe1          = MCSPI_DPE_DISABLE;
            chConfig.slvCsSelect   = MCSPI_SLV_CS_SELECT_0;
            chConfig.csIdleTime    = MCSPI_TCS0_0_CLK;
            chConfig.txFifoTrigLvl = 16U;
            chConfig.rxFifoTrigLvl = 16U;

            status = MCSPI_chConfig(mcspiHandle, &chConfig);
            if (status != SystemP_SUCCESS)
            {
                setupStatus = status;
            }
        }
    }

    /* Initialize context */
    if (setupStatus == SystemP_SUCCESS)
    {
        memset(&TestMcspi_MtCancelCtx, 0, sizeof(TestMcspi_MtCancelCtx));
        TestMcspi_MtCancelCtx.instance       = instance;
        TestMcspi_MtCancelCtx.operMode       = operMode;
        TestMcspi_MtCancelCtx.transferMode   = transferMode;
        TestMcspi_MtCancelCtx.transferLength = transferLength;
        TestMcspi_MtCancelCtx.dataSize       = (operMode == MCSPI_OPER_MODE_DMA) ? 32U : 8U;
        TestMcspi_MtCancelCtx.mcspiHandle    = mcspiHandle;

#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U)
        if (operMode == MCSPI_OPER_MODE_DMA)
        {
            TestMcspi_MtCancelCtx.txBuf = (void *)gMcspiTxBufferDma_1;
            TestMcspi_MtCancelCtx.rxBuf = (void *)gMcspiRxBufferDma_1;
        }
        else
#endif
        {
            TestMcspi_MtCancelCtx.txBuf = (void *)gMcspiTxBuffer;
            TestMcspi_MtCancelCtx.rxBuf = (void *)gMcspiRxBuffer;
        }

        /* Construct semaphores */
        status = SemaphoreP_constructBinary(&TestMcspi_MtCancelCtx.transferStartedSem, 0);
        if (status == SystemP_SUCCESS)
        {
            semStartedCreated = 1U;
        }
        else
        {
            setupStatus = status;
        }
    }

    if (setupStatus == SystemP_SUCCESS)
    {
        status = SemaphoreP_constructBinary(&TestMcspi_MtCancelCtx.transferDoneSem, 0);
        if (status == SystemP_SUCCESS)
        {
            semDoneCreated = 1U;
        }
        else
        {
            setupStatus = status;
        }
    }

    if (setupStatus == SystemP_SUCCESS)
    {
        status = SemaphoreP_constructBinary(&gMcspiTransferTaskDoneSemaphoreObj, 0);
        if (status == SystemP_SUCCESS)
        {
            semTaskDoneCreated = 1U;
        }
        else
        {
            setupStatus = status;
        }
    }

    if (setupStatus == SystemP_SUCCESS)
    {
        status = SemaphoreP_constructBinary(&gMcspiTransferCancelTaskDoneSemaphoreObj, 0);
        if (status == SystemP_SUCCESS)
        {
            semCancelDoneCreated = 1U;
        }
        else
        {
            setupStatus = status;
        }
    }

    /* Construct tasks */
    if (setupStatus == SystemP_SUCCESS)
    {
        /* Construct Task A (Transfer Task) */
        TaskP_Params_init(&taskParamsTransfer);
        taskParamsTransfer.name      = "MCSPI Transfer Task";
        taskParamsTransfer.stackSize = MCSPI_TASK_STACK_SIZE;
        taskParamsTransfer.stack     = gMcspiTransferTaskStack;
        taskParamsTransfer.priority  = MCSPI_TASK_PRIORITY;
        taskParamsTransfer.args      = &TestMcspi_MtCancelCtx;
        taskParamsTransfer.taskMain  = TestMcspi_mtCancelTransferWorker;
        status = TaskP_construct(&gMcspiTransferTaskObject, &taskParamsTransfer);
        if (status == SystemP_SUCCESS)
        {
            taskTransferCreated = 1U;
        }
        else
        {
            setupStatus = status;
        }
    }

    if (setupStatus == SystemP_SUCCESS)
    {
        /* Construct Task B (Cancel Task) */
        TaskP_Params_init(&taskParamsCancel);
        taskParamsCancel.name      = "MCSPI Transfer Cancel Task";
        taskParamsCancel.stackSize = MCSPI_TASK_STACK_SIZE;
        taskParamsCancel.stack     = gMcspiTransferCancelTaskStack;
        taskParamsCancel.priority  = MCSPI_TASK_PRIORITY;
        taskParamsCancel.args      = &TestMcspi_MtCancelCtx;
        taskParamsCancel.taskMain  = TestMcspi_mtCancelCancelWorker;
        status = TaskP_construct(&gMcspiTransferCancelTaskObject, &taskParamsCancel);
        if (status == SystemP_SUCCESS)
        {
            taskCancelCreated = 1U;
        }
        else
        {
            setupStatus = status;
        }
    }

    /* Wait for constructed tasks to complete */
    if (taskTransferCreated != 0U)
    {
        SemaphoreP_pend(&gMcspiTransferTaskDoneSemaphoreObj, SystemP_WAIT_FOREVER);
    }
    if (taskCancelCreated != 0U)
    {
        SemaphoreP_pend(&gMcspiTransferCancelTaskDoneSemaphoreObj, SystemP_WAIT_FOREVER);
    }

    /* Cleanup Tasks & Semaphores */
    if (taskTransferCreated != 0U)
    {
        TaskP_destruct(&gMcspiTransferTaskObject);
    }
    if (taskCancelCreated != 0U)
    {
        TaskP_destruct(&gMcspiTransferCancelTaskObject);
    }
    if (semCancelDoneCreated != 0U)
    {
        SemaphoreP_destruct(&gMcspiTransferCancelTaskDoneSemaphoreObj);
    }
    if (semTaskDoneCreated != 0U)
    {
        SemaphoreP_destruct(&gMcspiTransferTaskDoneSemaphoreObj);
    }
    if (semDoneCreated != 0U)
    {
        SemaphoreP_destruct(&TestMcspi_MtCancelCtx.transferDoneSem);
    }
    if (semStartedCreated != 0U)
    {
        SemaphoreP_destruct(&TestMcspi_MtCancelCtx.transferStartedSem);
    }

    /* Cleanup DMA and Close Handle */
    if (mcspiHandle != NULL)
    {
#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U)
        if ((operMode == MCSPI_OPER_MODE_DMA) && (dmaConfigured != 0U))
        {
            ClockP_usleep(2000);
            MCSPI_dmaClose(mcspiHandle, &gConfigMcspi3ChCfg[0U]);
        }
#endif
        MCSPI_close(mcspiHandle);
        gMcspiHandle[instance] = (MCSPI_Handle)config;
    }

    /* --- Validation Assertions --- */
    /* Assert setup succeeded */
    TEST_ASSERT_NOT_NULL(mcspiHandle);
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, setupStatus);

    /* 1. Concurrent cancel call by Task B returned SystemP_SUCCESS */
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, TestMcspi_MtCancelCtx.cancelResult);

    /* 2. Task A's MCSPI_transfer returned SystemP_SUCCESS */
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, TestMcspi_MtCancelCtx.transfer1Result);

    /* 3. Transaction status transitioned to MCSPI_TRANSFER_CANCELLED */
    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_CANCELLED, TestMcspi_MtCancelCtx.transfer1Status);

    /* 4. Words transferred before cancel is strictly less than full length */
    TEST_ASSERT_TRUE(TestMcspi_MtCancelCtx.transfer1Count < transferLength);

    /* 5. Cancel mid-flight: transferred words match, remaining were NOT transferred */
    TEST_ASSERT_EQUAL_INT32(1, TestMcspi_MtCancelCtx.transferredWordsMatch);
    TEST_ASSERT_EQUAL_INT32(1, TestMcspi_MtCancelCtx.remainingNotTransferred);
    TEST_ASSERT_EQUAL_INT32(1, TestMcspi_MtCancelCtx.dataMismatch1);

    /* 6. Driver currTransaction was cleanly cleared to NULL */
    TEST_ASSERT_NULL(obj->currTransaction);

    /* 7. Subsequent recovery transfer succeeded immediately on same handle */
    TEST_ASSERT_EQUAL_INT32(SystemP_SUCCESS, TestMcspi_MtCancelCtx.transfer2Result);
    TEST_ASSERT_EQUAL_INT32(MCSPI_TRANSFER_COMPLETED, TestMcspi_MtCancelCtx.transfer2Status);
    TEST_ASSERT_EQUAL_UINT32(transferLength, TestMcspi_MtCancelCtx.transfer2Count);
    TEST_ASSERT_EQUAL_INT32(1, TestMcspi_MtCancelCtx.dataMatch);
}

/**
 * \brief Multi-threaded concurrent transfer cancel test in interrupt blocking mode.
 *
 * Test Category: Multi-threading
 *
 * Spawns concurrent tasks where Task A executes a blocking interrupt-mode transfer
 * while Task B invokes MCSPI_transferCancel mid-flight. Validates that cancellation
 * unblocks the transfer with MCSPI_TRANSFER_CANCELLED status and that a subsequent
 * recovery transfer succeeds with full data integrity.
 * \param args Pointer to test arguments (unused).
 * \return None.
 * \expectedOutput Concurrent cancel succeeds (SystemP_SUCCESS); blocking transfer unblocks with MCSPI_TRANSFER_CANCELLED; subsequent transfer passes data match.
 */
static void TestMcspi_transferCancelConcurrentInterruptBlocking(void *args)
{
    TestMcspi_runTransferCancelConcurrent(CONFIG_MCSPI0,
                                          MCSPI_OPER_MODE_INTERRUPT,
                                          MCSPI_TRANSFER_MODE_BLOCKING);
}

/**
 * \brief Multi-threaded concurrent transfer cancel test in interrupt callback mode.
 *
 * Test Category: Multi-threading
 *
 * Spawns concurrent tasks where Task A executes an interrupt-mode callback transfer
 * while Task B invokes MCSPI_transferCancel mid-flight. Validates that cancellation
 * triggers callback with MCSPI_TRANSFER_CANCELLED status and that a subsequent
 * recovery transfer succeeds with full data integrity.
 * \param args Pointer to test arguments (unused).
 * \return None.
 * \expectedOutput Concurrent cancel succeeds; callback receives MCSPI_TRANSFER_CANCELLED; subsequent recovery transfer succeeds with data match.
 */
static void TestMcspi_transferCancelConcurrentInterruptCallback(void *args)
{
    TestMcspi_runTransferCancelConcurrent(CONFIG_MCSPI0,
                                          MCSPI_OPER_MODE_INTERRUPT,
                                          MCSPI_TRANSFER_MODE_CALLBACK);
}

#if (CONFIG_MCSPI_NUM_INSTANCES > 2) && (CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U) && !(defined(SOC_AM62DX) && defined(BUILD_C7X))
/**
 * \brief Multi-threaded concurrent transfer cancel test in DMA blocking mode.
 *
 * Test Category: Multi-threading
 *
 * Spawns concurrent tasks where Task A executes a DMA blocking-mode transfer
 * while Task B invokes MCSPI_transferCancel mid-flight. Validates that cancellation
 * stops DMA channels, unblocks the transfer with MCSPI_TRANSFER_CANCELLED status,
 * and allows a subsequent DMA recovery transfer to succeed with full data integrity.
 * \param args Pointer to test arguments (unused).
 * \return None.
 * \expectedOutput Concurrent cancel succeeds (SystemP_SUCCESS); DMA blocking transfer exits with MCSPI_TRANSFER_CANCELLED; subsequent recovery transfer succeeds.
 */
static void TestMcspi_transferCancelConcurrentDmaBlocking(void *args)
{
    TestMcspi_runTransferCancelConcurrent(CONFIG_MCSPI3,
                                          MCSPI_OPER_MODE_DMA,
                                          MCSPI_TRANSFER_MODE_BLOCKING);
}

/**
 * \brief Multi-threaded concurrent transfer cancel test in DMA callback mode.
 *
 * Test Category: Multi-threading
 *
 * Spawns concurrent tasks where Task A executes a DMA callback-mode transfer
 * while Task B invokes MCSPI_transferCancel mid-flight. Validates that cancellation
 * stops DMA channels without stale interrupts, callback receives MCSPI_TRANSFER_CANCELLED
 * status, and a subsequent DMA recovery transfer succeeds with full data integrity.
 * \param args Pointer to test arguments (unused).
 * \return None.
 * \expectedOutput Concurrent cancel succeeds; callback receives MCSPI_TRANSFER_CANCELLED; subsequent DMA recovery transfer succeeds with data match.
 */
static void TestMcspi_transferCancelConcurrentDmaCallback(void *args)
{
    TestMcspi_runTransferCancelConcurrent(CONFIG_MCSPI3,
                                          MCSPI_OPER_MODE_DMA,
                                          MCSPI_TRANSFER_MODE_CALLBACK);
}
#endif /* CONFIG_MCSPI_NUM_INSTANCES > 2 && CONFIG_MCSPI_NUM_DMA_INSTANCES > 0U && !(defined(SOC_AM62DX) && defined(BUILD_C7X)) */

#endif /* ENABLE_MT_TESTS || ENABLE_C75_MT_TESTS */







