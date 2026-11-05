/*
 * Copyright (C) 2026 Texas Instruments Incorporated
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 *   Redistributions of source code must retain the above copyright
 *   notice, this list of conditions and the following disclaimer.
 *
 *   Redistributions in binary form must reproduce the above copyright
 *   notice, this list of conditions and the following disclaimer in the
 *   documentation and/or other materials provided with the
 *   distribution.
 *
 *   Neither the name of Texas Instruments Incorporated nor the names of
 *   its contributors may be used to endorse or promote products derived
 *   from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
 * A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 * OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/**
 * \file    mmcsd_shared_emmc_fat_smp.c
 *
 * \brief FreeRTOS SMP shared eMMC FAT-volume access example.
 *
 * Two FreeRTOS tasks, pinned to A53 cores 0 and 1, use separate files on
 * the same eMMC FAT volume. An application mutex serializes each
 * write/read/verify cycle because the FreeRTOS+FAT locking hooks used by
 * this SDK are no-ops. The example checks the volume and creates and formats
 * a 128 MiB FAT partition if it is missing, inconsistent, or has less than
 * 1 MiB of free space.
 *
 * The output reports the core used by each task and its latency, including
 * time spent waiting for the application mutex.
 */

/* ======================================================================== */
/*                              Include Files                               */
/* ======================================================================== */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "ti_drivers_open_close.h"
#include "ti_board_open_close.h"
#include <kernel/dpl/CacheP.h>
#include <kernel/dpl/ClockP.h>
#include <kernel/dpl/DebugP.h>
#include <kernel/dpl/SemaphoreP.h>
#include <kernel/dpl/SystemP.h>
#include <kernel/dpl/TaskP.h>

/* ======================================================================== */
/*                                 Defines                                  */
/* ======================================================================== */

#define MMCSD_FAT_PARTITION_SIZE   (128U * 1024U * 1024U)
#define MMCSD_SIZE_64K             (64U * 1024U)
#define MMCSD_MIN_FREE_KB          (1024U)
#define MMCSD_ITERATIONS           (10U)
#define MMCSD_TASK_PRIORITY        (3U)
#define MMCSD_TASK_STACK_SIZE      (20U * 1024U)
#define MMCSD_NUM_TASKS            (2U)
#define MMCSD_TASK1_IDX            (0U)
#define MMCSD_TASK2_IDX            (1U)
#define MMCSD_CORE0_MASK           (1U << 0U)
#define MMCSD_CORE1_MASK           (1U << 1U)
#define MMCSD_CORE2_MASK           (1U << 2U)
#define MMCSD_CORE3_MASK           (1U << 3U)
#define MMCSD_MAX_RUNS             (4U)
#define MMCSD_PATTERN_RANGE        (256U)
#define MMCSD_BUF_ALIGN            (128U)
#define MMCSD_STACK_ALIGN          (32U)
#define MMCSD_USEC_PER_MS          (1000U)
#define MMCSD_TASK_TIMEOUT_MS      (60U * 1000U)
#define MMCSD_LOG_SLICE_MS         (5U * 1000U)
#define MMCSD_TASKLIST_SIZE        (512U)

/* Step of the write/read/verify cycle that failed, for diagnostics */
#define MMCSD_FAIL_NONE            (0U)
#define MMCSD_FAIL_OPEN_WRITE      (1U)
#define MMCSD_FAIL_WRITE           (2U)
#define MMCSD_FAIL_OPEN_READ       (3U)
#define MMCSD_FAIL_READ            (4U)
#define MMCSD_FAIL_COMPARE         (5U)

/* Step in progress, reported when the tasks time out */
#define MMCSD_STEP_WAIT_LOCK       (1U)
#define MMCSD_STEP_OPEN_WRITE      (2U)
#define MMCSD_STEP_WRITE           (3U)
#define MMCSD_STEP_CLOSE_WRITE     (4U)
#define MMCSD_STEP_OPEN_READ       (5U)
#define MMCSD_STEP_READ            (6U)
#define MMCSD_STEP_CLOSE_READ      (7U)
#define MMCSD_STEP_REMOVE          (8U)
#define MMCSD_STEP_DONE            (9U)

#if (configNUMBER_OF_CORES < 4)
    #error This test uses cores 0 to 3 and needs at least 4 cores.
#endif

#if (configMAX_PRIORITIES <= (configNUMBER_OF_CORES + 2))
    #error configMAX_PRIORITIES must exceed configNUMBER_OF_CORES + 2.
#endif

/* ======================================================================== */
/*                                 Typedefs                                 */
/* ======================================================================== */

struct Mmcsd_TaskObj_;

/*!
 * \brief One write, read back and verify cycle of a task.
 */
typedef int32_t (*Mmcsd_CycleFxn)(struct Mmcsd_TaskObj_ *taskObj);

/*!
 * \brief Per-task state, work item, and results.
 */
typedef struct Mmcsd_TaskObj_
{
    Mmcsd_CycleFxn cycleFxn;    /*!< Cycle run in every iteration */
    const char        *fileName;    /*!< FAT: file used by the task */
    MMCSD_Handle       handle;      /*!< Raw: device used by the task */
    uint32_t           startBlk;    /*!< Raw: first block of the region */
    uint32_t           numBlks;     /*!< Raw: number of blocks per cycle */
    uint8_t           *wBuf;        /*!< Pattern written to the device */
    uint8_t           *rBuf;        /*!< Buffer the data is read back into */
    SemaphoreP_Object *appLock;     /*!< Application mutex, NULL if unused */
    uint32_t           coreId;      /*!< Core the task ran on */
    uint32_t           totalUsec;   /*!< Total time for all iterations */
    uint32_t           maxIterUsec; /*!< Longest single iteration */
    int32_t            status;      /*!< SystemP_SUCCESS if all passed */
    uint32_t           failStage;   /*!< MMCSD_FAIL_* that failed */
    uint32_t           failIter;    /*!< Iteration that failed */
    uint32_t           failCount;   /*!< Bytes returned by failing I/O */
    int32_t            failErrno;   /*!< FAT errno or raw driver status */
    uint32_t           mismatchIdx; /*!< First byte that differs */
    uint32_t           mismatchRead;/*!< Value read at that byte */
    uint32_t           mismatchExp; /*!< Value expected at that byte */
    uint32_t           mismatchCnt; /*!< Number of bytes that differ */
    uint32_t           numRuns;     /*!< Number of runs of differing bytes */
    uint32_t           runStart[MMCSD_MAX_RUNS]; /*!< Start of a run */
    uint32_t           runLen[MMCSD_MAX_RUNS];   /*!< Length of a run */
    bool               isInvOk;     /*!< Raw: data matched after invalidate */
    bool               rereadOk;    /*!< Raw: a second read matched */
    volatile uint32_t  curIter;     /*!< Iteration in progress */
    volatile uint32_t  curStep;     /*!< MMCSD_STEP_* in progress */
} Mmcsd_TaskObj;

/* ======================================================================== */
/*                                 Globals                                  */
/* ======================================================================== */

static SemaphoreP_Object Mmcsd_doneSem;
static SemaphoreP_Object Mmcsd_exitSem;
static SemaphoreP_Object Mmcsd_appLock;

static uint8_t Mmcsd_task1Stack[MMCSD_TASK_STACK_SIZE]
    __attribute__((aligned(MMCSD_STACK_ALIGN)));
static uint8_t Mmcsd_task2Stack[MMCSD_TASK_STACK_SIZE]
    __attribute__((aligned(MMCSD_STACK_ALIGN)));

static TaskP_Object Mmcsd_task1TaskP;
static TaskP_Object Mmcsd_task2TaskP;

static Mmcsd_TaskObj Mmcsd_taskObj[MMCSD_NUM_TASKS];

static uint8_t Mmcsd_task1WBuf[MMCSD_SIZE_64K]
    __attribute__((aligned(MMCSD_BUF_ALIGN)));
static uint8_t Mmcsd_task1RBuf[MMCSD_SIZE_64K]
    __attribute__((aligned(MMCSD_BUF_ALIGN)));
static uint8_t Mmcsd_task2WBuf[MMCSD_SIZE_64K]
    __attribute__((aligned(MMCSD_BUF_ALIGN)));
static uint8_t Mmcsd_task2RBuf[MMCSD_SIZE_64K]
    __attribute__((aligned(MMCSD_BUF_ALIGN)));

static const char Mmcsd_stepLegend[] =
    "1=wait lock, 2=open w, 3=write, 4=close w, 5=open r, 6=read, "
    "7=close r, 8=remove, 9=done";

static const char Mmcsd_failLegend[] =
    "1=open w, 2=write, 3=open r, 4=read, 5=compare";

/* ======================================================================== */
/*                          Function Declarations                           */
/* ======================================================================== */

static void Mmcsd_setupWrBuffer(void);
static void Mmcsd_findMismatch(Mmcsd_TaskObj *taskObj);
static void Mmcsd_setupTasks(void);
static void Mmcsd_setupFatTasks(const char *file1, const char *file2);

static void Mmcsd_setupVolume(FF_Disk_t *disk,
                                  const MMCSD_Handle handle,
                                  char *mountPoint);
static int32_t Mmcsd_runWriteReadVerify(Mmcsd_TaskObj *taskObj);
static int32_t Mmcsd_runRawWriteRead(Mmcsd_TaskObj *taskObj);
static void Mmcsd_runIterations(Mmcsd_TaskObj *taskObj);
static void Mmcsd_runWorkerTask(void *args);
static void Mmcsd_runConcurrent(const uint32_t core1Mask,
                                    const uint32_t core2Mask,
                                    const bool useAppLock);
static void Mmcsd_putTaskResult(const char *name,
                                    const Mmcsd_TaskObj *taskObj);
static void Mmcsd_putResults(const char *title);
static void Mmcsd_putStuckState(const uint32_t waitedMs);

/* ======================================================================== */
/*                           Function Definitions                           */
/* ======================================================================== */

/*
 * Fill the write buffers with a different pattern per task, so that data
 * mixed up between the tasks is detected by the compare.
 */
static void Mmcsd_setupWrBuffer(void)
{
    uint32_t i;

    /*
     * Each byte is its index modulo the pattern range, shifted by one for
     * task 2.
     */
    for(i = 0U; i < MMCSD_SIZE_64K; i++)
    {
        Mmcsd_task1WBuf[i] = (uint8_t)(i % MMCSD_PATTERN_RANGE);
        Mmcsd_task2WBuf[i] =
            (uint8_t)((i + 1U) % MMCSD_PATTERN_RANGE);
    }

    return;
}

/*
 * Record where the read buffer differs from the write buffer, to tell a
 * stale or empty buffer from a few corrupted bytes.
 */
static void Mmcsd_findMismatch(Mmcsd_TaskObj *taskObj)
{
    uint32_t i;
    bool isInRun = false;

    /*
     * Count the differing bytes, remember the first one and the first runs
     * of consecutive differing bytes.
     */
    taskObj->mismatchCnt = 0U;
    taskObj->numRuns = 0U;

    for(i = 0U; i < MMCSD_SIZE_64K; i++)
    {
        if(taskObj->rBuf[i] != taskObj->wBuf[i])
        {
            if(taskObj->mismatchCnt == 0U)
            {
                taskObj->mismatchIdx = i;
                taskObj->mismatchRead = taskObj->rBuf[i];
                taskObj->mismatchExp = taskObj->wBuf[i];
            }

            taskObj->mismatchCnt++;

            /*
             * A new run starts at the first differing byte after a match.
             */
            if(!isInRun)
            {
                isInRun = true;

                if(taskObj->numRuns < MMCSD_MAX_RUNS)
                {
                    taskObj->runStart[taskObj->numRuns] = i;
                    taskObj->runLen[taskObj->numRuns] = 0U;
                }

                taskObj->numRuns++;
            }

            if(taskObj->numRuns <= MMCSD_MAX_RUNS)
            {
                taskObj->runLen[taskObj->numRuns - 1U]++;
            }
        }
        else
        {
            isInRun = false;
        }
    }

    return;
}

/*
 * Clear task state from previous test runs, give each task its own buffers
 * and prepare the data patterns.
 */
static void Mmcsd_setupTasks(void)
{
    /*
     * Clear results and settings from previous test runs.
     */
    (void)memset(Mmcsd_taskObj, 0, sizeof(Mmcsd_taskObj));

    /*
     * Each task has its own write and read buffer, so the tasks never share
     * data.
     */
    Mmcsd_taskObj[MMCSD_TASK1_IDX].wBuf = Mmcsd_task1WBuf;
    Mmcsd_taskObj[MMCSD_TASK1_IDX].rBuf = Mmcsd_task1RBuf;
    Mmcsd_taskObj[MMCSD_TASK2_IDX].wBuf = Mmcsd_task2WBuf;
    Mmcsd_taskObj[MMCSD_TASK2_IDX].rBuf = Mmcsd_task2RBuf;

    Mmcsd_setupWrBuffer();

    return;
}

/*
 * Set up two tasks that use a file each on a FAT volume.
 */
static void Mmcsd_setupFatTasks(const char *file1, const char *file2)
{
    /*
     * Common setup first, then the file and the cycle of each task.
     */
    Mmcsd_setupTasks();

    Mmcsd_taskObj[MMCSD_TASK1_IDX].fileName = file1;
    Mmcsd_taskObj[MMCSD_TASK1_IDX].cycleFxn =
        &Mmcsd_runWriteReadVerify;
    Mmcsd_taskObj[MMCSD_TASK2_IDX].fileName = file2;
    Mmcsd_taskObj[MMCSD_TASK2_IDX].cycleFxn =
        &Mmcsd_runWriteReadVerify;

    return;
}

/*
 * Set up two tasks that use MMCSD_write and MMCSD_read directly on a block
 * region each. The regions are far above the FAT partitions, so the raw
 * writes never touch the file systems. Must be called from the Unity test
 * task only, since it uses ASSERT.
 */
static void Mmcsd_setupRawTasks(const MMCSD_Handle handle1,
                                    const MMCSD_Handle handle2,
                                    const uint32_t startBlk1,
                                    const uint32_t startBlk2)
{
    uint32_t blockSize;
    uint32_t i;
    const MMCSD_Handle handles[MMCSD_NUM_TASKS] = {handle1, handle2};
    const uint32_t startBlks[MMCSD_NUM_TASKS] = {startBlk1, startBlk2};

    /*
     * Common setup first.
     */
    Mmcsd_setupTasks();

    for(i = 0U; i < MMCSD_NUM_TASKS; i++)
    {
        /*
         * Convert the transfer size to blocks of this device.
         */
        DebugP_assert(handles[i] != NULL);
        blockSize = MMCSD_getBlockSize(handles[i]);
        DebugP_assert(blockSize != 0U);

        Mmcsd_taskObj[i].handle = handles[i];
        Mmcsd_taskObj[i].startBlk = startBlks[i];
        Mmcsd_taskObj[i].numBlks = MMCSD_SIZE_64K / blockSize;
        Mmcsd_taskObj[i].cycleFxn = &Mmcsd_runRawWriteRead;

        /*
         * The region must be above the FAT partition and inside the device.
         */
        DebugP_assert((startBlks[i] * blockSize) >=
                      MMCSD_FAT_PARTITION_SIZE);
        DebugP_assert(MMCSD_getBlockCount(handles[i]) >
                      (startBlks[i] + Mmcsd_taskObj[i].numBlks));
    }

    return;
}

/*
 * Create, format and mount a FAT partition if the disk has none yet, or if
 * the existing one is full or inconsistent. A healthy volume is never
 * reformatted, because repeated format and mount of an already mounted
 * volume hung. Must be called from the Unity test task only, since it uses
 * ASSERT.
 */
static void Mmcsd_setupVolume(FF_Disk_t *disk,
                                  const MMCSD_Handle handle,
                                  char *mountPoint)
{
    FF_MMCSD_PartitionDetails partitionDetails;
    FF_Error_t errVal;
    uint32_t blockSize;
    uint32_t partSectorCount;
    bool isFormatNeeded;

    /*
     * Read the current partition state and log it, so that a full or
     * inconsistent volume is visible in the test output.
     */
    FF_MMCSDGetPartitionDetails(disk, &partitionDetails);
    DebugP_log("%s: sectors %u, size %u KB, free %u KB\r\n",
               mountPoint,
               partitionDetails.sectorCount,
               partitionDetails.partitionSize,
               partitionDetails.partitionFreeSize);

    /*
     * A volume needs formatting if it has no partition, reports more free
     * space than its size, or has too little free space for the test files.
     */
    isFormatNeeded = ((partitionDetails.sectorCount == 0U) ||
                      (partitionDetails.partitionFreeSize >
                       partitionDetails.partitionSize) ||
                      (partitionDetails.partitionFreeSize <
                       MMCSD_MIN_FREE_KB));

    if(isFormatNeeded)
    {
        /*
         * Create a 128 MiB test partition, format it, and mount it.
         */
        blockSize = MMCSD_getBlockSize(handle);
        partSectorCount = MMCSD_FAT_PARTITION_SIZE / blockSize;

        DebugP_log("%s: creating and formatting the partition\r\n",
                   mountPoint);

        errVal = FF_MMCSDCreateAndFormatPartition(disk, partSectorCount);
        DebugP_assert(errVal == FF_ERR_NONE);

        errVal = FF_MMCSDMountPartition(disk, mountPoint);
        DebugP_assert(errVal == FF_ERR_NONE);

        /*
         * Check that the new partition is visible.
         */
        errVal = FF_MMCSDGetPartitionDetails(disk, &partitionDetails);
        DebugP_assert(errVal == pdPASS);
        DebugP_assert(partitionDetails.sectorCount != 0U);
    }

    return;
}

/*
 * One write, read back, verify and remove cycle. It runs in a worker task,
 * so errors are reported through the return value and the task object
 * instead of ASSERT.
 */
static int32_t Mmcsd_runWriteReadVerify(Mmcsd_TaskObj *taskObj)
{
    int32_t status = SystemP_FAILURE;
    FF_FILE *filePtr;
    size_t count = 0U;

    /*
     * Clear the read buffer, so stale data cannot make the compare pass.
     */
    (void)memset(taskObj->rBuf, 0, MMCSD_SIZE_64K);

    /*
     * Create the file, replacing any leftover from an earlier run.
     */
    taskObj->curStep = MMCSD_STEP_OPEN_WRITE;
    filePtr = ff_fopen(taskObj->fileName, "w+");

    if(filePtr == NULL)
    {
        taskObj->failStage = MMCSD_FAIL_OPEN_WRITE;
    }
    else
    {
        /*
         * Write the pattern and close the file, which flushes it to the
         * device.
         */
        taskObj->curStep = MMCSD_STEP_WRITE;
        count = ff_fwrite(taskObj->wBuf, 1U, MMCSD_SIZE_64K, filePtr);
        taskObj->curStep = MMCSD_STEP_CLOSE_WRITE;
        (void)ff_fclose(filePtr);

        if(count != MMCSD_SIZE_64K)
        {
            taskObj->failStage = MMCSD_FAIL_WRITE;
        }
        else
        {
            /*
             * Open the file again for reading, so the data comes from the
             * device and not from an open handle.
             */
            taskObj->curStep = MMCSD_STEP_OPEN_READ;
            filePtr = ff_fopen(taskObj->fileName, "r");

            if(filePtr == NULL)
            {
                taskObj->failStage = MMCSD_FAIL_OPEN_READ;
            }
            else
            {
                /*
                 * Read the data back and close the file.
                 */
                taskObj->curStep = MMCSD_STEP_READ;
                count = ff_fread(taskObj->rBuf, 1U, MMCSD_SIZE_64K,
                                 filePtr);
                taskObj->curStep = MMCSD_STEP_CLOSE_READ;
                (void)ff_fclose(filePtr);

                /*
                 * The cycle passes if the full size was read and it matches
                 * what was written.
                 */
                if(count != MMCSD_SIZE_64K)
                {
                    taskObj->failStage = MMCSD_FAIL_READ;
                }
                else if(memcmp(taskObj->rBuf, taskObj->wBuf,
                               MMCSD_SIZE_64K) != 0)
                {
                    taskObj->failStage = MMCSD_FAIL_COMPARE;
                    Mmcsd_findMismatch(taskObj);
                }
                else
                {
                    status = SystemP_SUCCESS;
                }
            }
        }
    }

    /*
     * Record the byte count and the FAT errno for the failure report, then
     * remove the file so the volume stays empty.
     */
    taskObj->failCount = (uint32_t)count;

    if(status != SystemP_SUCCESS)
    {
        taskObj->failErrno = stdioGET_ERRNO();
    }

    taskObj->curStep = MMCSD_STEP_REMOVE;
    (void)ff_remove(taskObj->fileName);

    return(status);
}

/*
 * One raw write, read back and verify cycle on the block region of the
 * task, using the MMCSD driver directly. It runs in a worker task, so
 * errors are reported through the return value and the task object instead
 * of ASSERT. The driver status is kept in failErrno.
 */
static int32_t Mmcsd_runRawWriteRead(Mmcsd_TaskObj *taskObj)
{
    int32_t status = SystemP_FAILURE;
    int32_t driverStatus;

    /*
     * Clear the read buffer, so stale data cannot make the compare pass.
     */
    (void)memset(taskObj->rBuf, 0, MMCSD_SIZE_64K);

    /*
     * Write the pattern to the region of this task.
     */
    taskObj->curStep = MMCSD_STEP_WRITE;
    driverStatus = MMCSD_write(taskObj->handle, taskObj->wBuf,
                               taskObj->startBlk, taskObj->numBlks);

    if(driverStatus != SystemP_SUCCESS)
    {
        taskObj->failStage = MMCSD_FAIL_WRITE;
    }
    else
    {
        /*
         * Read the same blocks back from the device.
         */
        taskObj->curStep = MMCSD_STEP_READ;
        driverStatus = MMCSD_read(taskObj->handle, taskObj->rBuf,
                                  taskObj->startBlk, taskObj->numBlks);

        /*
         * The cycle passes if the read succeeded and the data matches what
         * was written.
         */
        if(driverStatus != SystemP_SUCCESS)
        {
            taskObj->failStage = MMCSD_FAIL_READ;
        }
        else if(memcmp(taskObj->rBuf, taskObj->wBuf,
                       MMCSD_SIZE_64K) != 0)
        {
            /*
             * Record where the data differs. Then invalidate the read
             * buffer and compare again without a new transfer, which tells
             * a stale cache from wrong data in memory. Finally read the
             * blocks a second time to tell a read problem from wrong data
             * on the device.
             */
            taskObj->failStage = MMCSD_FAIL_COMPARE;
            Mmcsd_findMismatch(taskObj);

            CacheP_inv(taskObj->rBuf, MMCSD_SIZE_64K, CacheP_TYPE_ALLD);
            taskObj->isInvOk = (memcmp(taskObj->rBuf, taskObj->wBuf,
                                       MMCSD_SIZE_64K) == 0);

            (void)memset(taskObj->rBuf, 0, MMCSD_SIZE_64K);
            driverStatus = MMCSD_read(taskObj->handle, taskObj->rBuf,
                                      taskObj->startBlk, taskObj->numBlks);
            taskObj->rereadOk = ((driverStatus == SystemP_SUCCESS) &&
                                 (memcmp(taskObj->rBuf, taskObj->wBuf,
                                         MMCSD_SIZE_64K) == 0));
        }
        else
        {
            status = SystemP_SUCCESS;
        }
    }

    /*
     * Keep the driver status for the failure report.
     */
    taskObj->failErrno = driverStatus;

    return(status);
}

/*
 * Run the write, read back and verify cycle for all iterations, optionally
 * serialized by the application mutex, and record the latency.
 */
static void Mmcsd_runIterations(Mmcsd_TaskObj *taskObj)
{
    uint64_t startUsec;
    uint64_t iterUsec;
    uint32_t loopVar;

    /*
     * Reset the results and record the core the task runs on.
     */
    taskObj->coreId = (uint32_t)portGET_CORE_ID();
    taskObj->status = SystemP_SUCCESS;
    taskObj->totalUsec = 0U;
    taskObj->maxIterUsec = 0U;

    for(loopVar = 0U;
        (loopVar < MMCSD_ITERATIONS) &&
        (taskObj->status == SystemP_SUCCESS);
        loopVar++)
    {
        /*
         * Start timing before the lock is taken, so the time spent waiting
         * for the other task is part of the measured latency.
         */
        startUsec = ClockP_getTimeUsec();
        taskObj->curIter = loopVar;
        taskObj->curStep = MMCSD_STEP_WAIT_LOCK;

        if(taskObj->appLock != NULL)
        {
            (void)SemaphoreP_pend(taskObj->appLock, SystemP_WAIT_FOREVER);
        }

        /*
         * Run one cycle and remember the iteration if it failed.
         */
        taskObj->status = taskObj->cycleFxn(taskObj);

        if(taskObj->status != SystemP_SUCCESS)
        {
            taskObj->failIter = loopVar;
        }

        if(taskObj->appLock != NULL)
        {
            SemaphoreP_post(taskObj->appLock);
        }

        /*
         * Accumulate the total and keep the longest iteration.
         */
        iterUsec = ClockP_getTimeUsec() - startUsec;
        taskObj->totalUsec += (uint32_t)iterUsec;

        if((uint32_t)iterUsec > taskObj->maxIterUsec)
        {
            taskObj->maxIterUsec = (uint32_t)iterUsec;
        }
    }

    taskObj->curStep = MMCSD_STEP_DONE;

    return;
}

/*
 * Worker task: run all iterations, report completion and wait to be
 * deleted by the caller.
 */
static void Mmcsd_runWorkerTask(void *args)
{
    /*
     * Run the work, then signal that this task is done.
     */
    Mmcsd_runIterations((Mmcsd_TaskObj *)args);
    SemaphoreP_post(&Mmcsd_doneSem);

    /*
     * A FreeRTOS task must not return, so block until it is deleted.
     */
    (void)SemaphoreP_pend(&Mmcsd_exitSem, SystemP_WAIT_FOREVER);

    return;
}

/*
 * Log the latency of one task and, if it failed, where and why.
 */
static void Mmcsd_putTaskResult(const char *name,
                                    const Mmcsd_TaskObj *taskObj)
{
    uint32_t i;
    /*
     * Always log the core and the latency numbers.
     */
    DebugP_log("  %s: core %u, %s, total %u us, avg %u us/iter, "
               "max %u us/iter\r\n",
               name,
               taskObj->coreId,
               (taskObj->status == SystemP_SUCCESS) ? "PASS" : "FAIL",
               taskObj->totalUsec,
               taskObj->totalUsec / MMCSD_ITERATIONS,
               taskObj->maxIterUsec);

    /*
     * For a failure, log the iteration, the step, the byte count and errno.
     */
    if(taskObj->status != SystemP_SUCCESS)
    {
        DebugP_log("    failed at iteration %u, step %u (%s), count %u, "
                   "errno %d\r\n",
                   taskObj->failIter,
                   taskObj->failStage,
                   Mmcsd_failLegend,
                   taskObj->failCount,
                   taskObj->failErrno);

        /*
         * For a data mismatch, log where it starts and how much differs.
         */
        if(taskObj->failStage == MMCSD_FAIL_COMPARE)
        {
            DebugP_log("    first mismatch at byte %u (read 0x%02x, "
                       "expected 0x%02x), %u bytes differ\r\n",
                       taskObj->mismatchIdx,
                       taskObj->mismatchRead,
                       taskObj->mismatchExp,
                       taskObj->mismatchCnt);

            /*
             * Log the first runs of differing bytes, which show if the
             * start of the buffer or scattered bytes are affected.
             */
            for(i = 0U; (i < taskObj->numRuns) && (i < MMCSD_MAX_RUNS);
                i++)
            {
                DebugP_log("    run %u: start %u, length %u\r\n",
                           i, taskObj->runStart[i], taskObj->runLen[i]);
            }

            /*
             * Only raw tasks check the cache and read a second time.
             */
            if(taskObj->handle != NULL)
            {
                DebugP_log("    after cache invalidate %s, second read %s\r\n",
                           taskObj->isInvOk ? "matched" : "did not match",
                           taskObj->rereadOk ? "matched" : "did not match");
            }
        }
    }

    return;
}

/*
 * Log the results of both tasks under a title.
 */
static void Mmcsd_putResults(const char *title)
{
    /*
     * One block per task, in task order.
     */
    DebugP_log("%s\r\n", title);
    Mmcsd_putTaskResult("task 1",
                            &Mmcsd_taskObj[MMCSD_TASK1_IDX]);
    Mmcsd_putTaskResult("task 2",
                            &Mmcsd_taskObj[MMCSD_TASK2_IDX]);

    return;
}

/*
 * Log where the tasks are and the MMCSD driver flags, for a hang report.
 */
static void Mmcsd_putStuckState(const uint32_t waitedMs)
{
    static const uint32_t instances[] = {CONFIG_MMCSD_SD, CONFIG_MMCSD_EMMC};
    static const char *names[] = {"SD", "eMMC"};
    MMCSD_Object *obj;
    uint32_t i;

    /*
     * Log the progress of each task, which shows what it waits for.
     */
    DebugP_log("  waited %u ms\r\n", waitedMs);

    for(i = 0U; i < MMCSD_NUM_TASKS; i++)
    {
        DebugP_log("  task %u: iteration %u, step %u (%s)\r\n",
                   i + 1U,
                   Mmcsd_taskObj[i].curIter,
                   Mmcsd_taskObj[i].curStep,
                   Mmcsd_stepLegend);
    }

    /*
     * Log the driver flags of both controllers, which show if a transfer
     * is pending or has failed.
     */
    for(i = 0U; i < MMCSD_NUM_TASKS; i++)
    {
        obj = ((MMCSD_Config *)gMmcsdHandle[instances[i]])->object;
        DebugP_log("  %s: cmdComp %u xferComp %u xferInProgress %u "
                   "cmdErr %u cmdTimeout %u xferTimeout %u dataCRC %u "
                   "dataTimeout %u adma %u\r\n",
                   names[i],
                   obj->cmdComp,
                   obj->xferComp,
                   obj->xferInProgress,
                   obj->cmdError,
                   obj->cmdTimeout,
                   obj->xferTimeout,
                   obj->dataCRCError,
                   obj->dataTimeoutError,
                   obj->admaError);
    }

#if (configUSE_TRACE_FACILITY == 1)
#if (configUSE_STATS_FORMATTING_FUNCTIONS == 1)
    {
        static char taskList[MMCSD_TASKLIST_SIZE];

        /*
         * Log the FreeRTOS task states, which show if a task is running,
         * ready or blocked.
         */
        vTaskList(taskList);
        DebugP_log("  Name State Prio Stack Num\r\n%s\r\n", taskList);
    }
#endif
#endif

    return;
}

/*
 * Run a worker task on each of the given cores and wait for both. The task
 * objects must be set up before. With useAppLock set, every cycle is
 * serialized by an application level mutex.
 */
static void Mmcsd_runConcurrent(const uint32_t core1Mask,
                                    const uint32_t core2Mask,
                                    const bool useAppLock)
{
    TaskP_Params taskParams;
    int32_t status;
    uint32_t i;
    uint32_t waitedMs;
    uint32_t sliceTicks;

    /*
     * The done semaphore counts finished tasks and the exit semaphore keeps
     * finished tasks blocked until the caller deletes them.
     */
    status = SemaphoreP_constructCounting(&Mmcsd_doneSem, 0U,
                                          MMCSD_NUM_TASKS);
    DebugP_assert(status == SystemP_SUCCESS);
    status = SemaphoreP_constructCounting(&Mmcsd_exitSem, 0U,
                                          MMCSD_NUM_TASKS);
    DebugP_assert(status == SystemP_SUCCESS);

    /*
     * Share one application mutex between the tasks if requested.
     */
    if(useAppLock)
    {
        status = SemaphoreP_constructMutex(&Mmcsd_appLock);
        DebugP_assert(status == SystemP_SUCCESS);
        Mmcsd_taskObj[MMCSD_TASK1_IDX].appLock = &Mmcsd_appLock;
        Mmcsd_taskObj[MMCSD_TASK2_IDX].appLock = &Mmcsd_appLock;
    }

    /*
     * Create task 1, pinned to the first core.
     */
    TaskP_Params_init(&taskParams);
    taskParams.priority = MMCSD_TASK_PRIORITY;
    taskParams.stack = Mmcsd_task1Stack;
    taskParams.stackSize = sizeof(Mmcsd_task1Stack);
    taskParams.args = &Mmcsd_taskObj[MMCSD_TASK1_IDX];
    taskParams.name = "MmcsdThread1";
    taskParams.taskMain = &Mmcsd_runWorkerTask;
    taskParams.coreAffinity = core1Mask;
    status = TaskP_construct(&Mmcsd_task1TaskP, &taskParams);
    DebugP_assert(status == SystemP_SUCCESS);

    /*
     * Create task 2, pinned to the second core, so both run in parallel.
     */
    TaskP_Params_init(&taskParams);
    taskParams.priority = MMCSD_TASK_PRIORITY;
    taskParams.stack = Mmcsd_task2Stack;
    taskParams.stackSize = sizeof(Mmcsd_task2Stack);
    taskParams.args = &Mmcsd_taskObj[MMCSD_TASK2_IDX];
    taskParams.name = "MmcsdThread2";
    taskParams.taskMain = &Mmcsd_runWorkerTask;
    taskParams.coreAffinity = core2Mask;
    status = TaskP_construct(&Mmcsd_task2TaskP, &taskParams);
    DebugP_assert(status == SystemP_SUCCESS);

    /*
     * Wait for both tasks. The wait is done in slices, and the state is
     * logged after each slice that timed out, so a hang can be analyzed.
     */
    sliceTicks = (uint32_t)ClockP_usecToTicks((uint64_t)
                 (MMCSD_LOG_SLICE_MS * MMCSD_USEC_PER_MS));

    for(i = 0U; i < MMCSD_NUM_TASKS; i++)
    {
        waitedMs = 0U;
        status = SystemP_TIMEOUT;

        while((status != SystemP_SUCCESS) &&
              (waitedMs < MMCSD_TASK_TIMEOUT_MS))
        {
            status = SemaphoreP_pend(&Mmcsd_doneSem, sliceTicks);

            if(status != SystemP_SUCCESS)
            {
                waitedMs += MMCSD_LOG_SLICE_MS;
                Mmcsd_putStuckState(waitedMs);
            }
        }

        /*
         * On timeout the tasks may still use the shared objects, so they
         * are left in place and the test fails here.
         */
        DebugP_assert(status == SystemP_SUCCESS);
    }

    /*
     * Both tasks are done, so delete them and release the semaphores.
     */
    TaskP_destruct(&Mmcsd_task1TaskP);
    TaskP_destruct(&Mmcsd_task2TaskP);
    SemaphoreP_destruct(&Mmcsd_doneSem);
    SemaphoreP_destruct(&Mmcsd_exitSem);

    if(useAppLock)
    {
        SemaphoreP_destruct(&Mmcsd_appLock);
    }

    /*
     * Log the results, then check that both tasks passed and that they ran
     * on different cores, otherwise the test would not be parallel.
     */
    Mmcsd_putResults(useAppLock ? "Shared volume, application mutex" :
                                      "Results");

    DebugP_assert(SystemP_SUCCESS == Mmcsd_taskObj[MMCSD_TASK1_IDX].status);
    DebugP_assert(SystemP_SUCCESS == Mmcsd_taskObj[MMCSD_TASK2_IDX].status);
    DebugP_assert(((1U << Mmcsd_taskObj[MMCSD_TASK1_IDX].coreId) &
                      core1Mask) != 0U);
    DebugP_assert(((1U << Mmcsd_taskObj[MMCSD_TASK2_IDX].coreId) &
                      core2Mask) != 0U);

    return;
}

/**
 * \brief Validates serialized, concurrent file I/O on one eMMC volume.
 *
 *  Category: Functionality
 *
 * Both tasks, pinned to cores 0 and 1, use distinct files on the same eMMC
 * volume. Because the FreeRTOS+FAT locking hooks in this SDK are no-ops,
 * every write, read, and verify sequence is serialized with an application
 * mutex. Per-iteration timings include time spent waiting for that mutex.
 *
 * \param args Unused.
 */
void mmcsd_shared_emmc_fat_smp_main(void *args)
{
    /*
     * Make sure the eMMC volume exists and has free space.
     */
    DebugP_log("Starting MMCSD SMP shared eMMC volume with application "
               "mutex test case\r\n");

    Mmcsd_setupVolume(&gFFDisks[FF_PARTITION_EMMC0],
                          gMmcsdHandle[CONFIG_MMCSD_EMMC], "/emmc0");

    /*
     * Both tasks share one volume, so the mutex is used. The tasks run on
     * cores 0 and 1.
     */
    Mmcsd_setupFatTasks("/emmc0/smp1.txt", "/emmc0/smp2.txt");
    Mmcsd_runConcurrent(MMCSD_CORE0_MASK, MMCSD_CORE1_MASK,
                            true);

    DebugP_log("All tests have passed!!\r\n");
    
    return;
}
