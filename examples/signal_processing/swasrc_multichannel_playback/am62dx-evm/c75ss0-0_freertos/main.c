/*
 *  Copyright (C) 2024-2025 Texas Instruments Incorporated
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

#include <stdlib.h>
#include <kernel/dpl/DebugP.h>
#include "ti_drivers_config.h"
#include "ti_board_config.h"
#include "ti_drivers_open_close.h"
#include "ti_board_open_close.h"
#include "FreeRTOS.h"
#include "task.h"

#define MAIN_TASK_PRI  (configMAX_PRIORITIES-1)
#define MAIN_RX_TASK_PRI    (configMAX_PRIORITIES-5)
/* Ratio control loop and logging run below the ASRC task so a blocking UART
 * log can never delay audio processing. */
#define MAIN_CTRL_TASK_PRI  (configMAX_PRIORITIES-6)

#define MAIN_TASK_SIZE (65536U/sizeof(configSTACK_DEPTH_TYPE))
StackType_t gMainTaskStack[MAIN_TASK_SIZE] __attribute__((aligned(32)));
StackType_t gRxTaskStack[MAIN_TASK_SIZE] __attribute__((aligned(32)));
StackType_t gCtrlTaskStack[MAIN_TASK_SIZE] __attribute__((aligned(32)));


StaticTask_t gMainTaskObj;
StaticTask_t gRxTaskObj;
StaticTask_t gCtrlTaskObj;

TaskHandle_t gMainTask;
TaskHandle_t gRx_Task;
TaskHandle_t gCtrlTask;

/* swasrc_multichannel_playback.c */
void swasrc_init(void *args);
void swasrc_ctrlTask(void *args);
void swasrc_procTask(void *args);

void freertos_main(void *args)
{
    int32_t status = SystemP_SUCCESS;

    /* Open drivers */
    Drivers_open();
    /* Open flash and board drivers */
    status = Board_driversOpen();
    DebugP_assert(status==SystemP_SUCCESS);

    /* Create the SWASRC instance */
    swasrc_init(NULL);

    /* Board bring-up, McASP start and the SWASRC control loop in a low
     * priority task. It never returns, so the drivers stay open for the
     * lifetime of the application. */
    gCtrlTask = xTaskCreateStatic( swasrc_ctrlTask,
                                   "swasrc_ctrl",
                                   MAIN_TASK_SIZE,
                                   NULL,
                                   MAIN_CTRL_TASK_PRI,
                                   gCtrlTaskStack,
                                   &gCtrlTaskObj );
    configASSERT(gCtrlTask != NULL);

    vTaskDelete(NULL);
}


int main()
{
    /* init SOC specific modules */
    System_init();
    Board_init();

    /* This task is created at highest priority, it should create more tasks and then delete itself */
    gMainTask = xTaskCreateStatic( freertos_main,   /* Pointer to the function that implements the task. */
                                  "freertos_main", /* Text name for the task.  This is to facilitate debugging only. */
                                  MAIN_TASK_SIZE,  /* Stack depth in units of StackType_t typically uint32_t on 32b CPUs */
                                  NULL,            /* We are not using the task parameter. */
                                  MAIN_TASK_PRI,   /* task priority, 0 is lowest priority, configMAX_PRIORITIES-1 is highest */
                                  gMainTaskStack,  /* pointer to stack base */
                                  &gMainTaskObj ); /* pointer to statically allocated task object memory */
    configASSERT(gMainTask != NULL);

    /* SWASRC processing task, woken by the McASP RX callback */
    gRx_Task = xTaskCreateStatic( swasrc_procTask,   /* Pointer to the function that implements the task. */
                                "swasrc_proc",   /* Text name for the task.  This is to facilitate debugging only. */
                                 MAIN_TASK_SIZE,  /* Stack depth in units of StackType_t typically uint32_t on 32b CPUs */
                                 NULL,            /* We are not using the task parameter. */
                                 MAIN_RX_TASK_PRI,   /* task priority, 0 is lowest priority, configMAX_PRIORITIES-1 is highest */
                                 gRxTaskStack,  /* pointer to stack base */
                                 &gRxTaskObj ); /* pointer to statically allocated task object memory */
    configASSERT(gRx_Task != NULL);

    /* Start the scheduler to start the tasks executing. */
    vTaskStartScheduler();

    /* The following line should never be reached because vTaskStartScheduler()
    will only return if there was not enough FreeRTOS heap memory available to
    create the Idle and (if configured) Timer tasks.  Heap management, and
    techniques for trapping heap exhaustion, are described in the book text. */
    DebugP_assertNoLog(0);

    return 0;
}
