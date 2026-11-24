/*
 *  Copyright (C) 2024-2026 Texas Instruments Incorporated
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

/* ========================================================================== */
/*                             Include Files                                  */
/* ========================================================================== */

#include "ti_drivers_config.h"
#include "ti_drivers_open_close.h"
#include <drivers/device_manager/sciclient.h>
#include <drivers/bootloader.h>
#include <drivers/bootloader/bootloader_dfu.h>
#include "tusb.h"
#include "class/dfu/dfu_device.h"
#include "FreeRTOS.h"
#include "task.h"

/* ========================================================================== */
/*                           Macros & Typedefs                                */
/* ========================================================================== */

#define METADATA_BUFFER_SIZE                         (0x2000U) 

/* ========================================================================== */
/*                            Global Variables                                */
/* ========================================================================== */

uint8_t gMetadataBuf[METADATA_BUFFER_SIZE] __attribute__((aligned(128), section(".bss.filebuf")));
uint32_t coresPresentMap = 0U;
Bootloader_Handle bootHandle;
Bootloader_CpuInfo bootCpuInfo[CSL_CORE_ID_MAX];
Bootloader_BootImageInfo gBootImageInfo;
volatile bool gTransferComplete = false;
volatile bool gTransferError = false;
uint32_t gTotalImagesReceived = 0U;

/* ========================================================================== */
/*                          Function Definitions                              */
/* ========================================================================== */

void App_driversOpen()
{
    /* Open UART */
    gUartHandle[CONFIG_UART_SBL] = NULL;

    gUartHandle[CONFIG_UART_SBL] = UART_open(CONFIG_UART_SBL, &gUartParams[CONFIG_UART_SBL]);
    if(NULL == gUartHandle[CONFIG_UART_SBL])
    {
        DebugP_logError("UART open failed for instance %d !!!\r\n", CONFIG_UART_SBL);
    }

    /* Open USB */
    gUsbHandle[CONFIG_USB0] = USB_open(CONFIG_USB0, &gUsbParams[CONFIG_USB0]);
    if(gUsbHandle[CONFIG_USB0] == NULL)
    {
        DebugP_logError("USB open failed for instance %d !!!\r\n", CONFIG_USB0);
    }

    /* Init tinyusb */
    tusb_init();
}

void App_driversClose()
{
    if(gUsbHandle[CONFIG_USB0] != NULL)
    {
        USB_close(gUsbHandle[CONFIG_USB0]);
        gUsbHandle[CONFIG_USB0] = NULL;
    }

    if(gUartHandle[CONFIG_UART_SBL] != NULL)
    {
        UART_close(gUartHandle[CONFIG_UART_SBL]);
        gUartHandle[CONFIG_UART_SBL] = NULL;
    }
}

int32_t App_runCpus(Bootloader_Handle bootHandle, Bootloader_BootImageInfo *bootImageInfo)
{
    int32_t status = SystemP_SUCCESS;
    uint8_t cpuId;

    for(cpuId = 0; cpuId < CSL_CORE_ID_MAX; cpuId++)
    {
        if(coresPresentMap & (0x1<<cpuId))
        {
            bootCpuInfo[cpuId] = bootImageInfo->cpuInfo[cpuId];
            status = Bootloader_runCpu(bootHandle, &bootCpuInfo[cpuId]);

            if(status != SystemP_SUCCESS)
            {
                DebugP_logError("App_runCpus failed for %s !!!\r\n", Bootloader_socGetCoreName(cpuId));
            }
        }
        else
        {
            Bootloader_powerOffCpu(bootHandle, &bootCpuInfo[cpuId]);
        }
    }

    return status;
}

/* TinyUSB DFU callbacks */

/* Invoked when received DFU_DNLOAD (wBlockNum = 0..N) */
/* Transfer data from host to device */
/* Return DFU_STATUS_OK on success, error status otherwise */

void tud_dfu_download_cb(uint8_t alt, uint16_t block_num, uint8_t const *data, uint16_t length)
{
    int32_t status = SystemP_SUCCESS;

    (void)alt;
    (void)block_num;

    if(gTransferError)
    {
        /* Already in error state, reject further data */
        return;
    }

    /* Store the current chunk details in DFU args */
    gBootloader0Args.appImageBaseAddr = (uint32_t)data;
    gBootloader0Args.currentChunkSize = length;
    gBootloader0Args.processingPhase = BOOTLOADER_DFU_PHASE_DOWNLOAD;

    CacheP_wb((void *)(uintptr_t)data, (uint32_t)length, CacheP_TYPE_ALL);

    /* Call the DFU parser to handle this chunk */
    status = Bootloader_DFUParseAndLoadMultiCoreELF(bootHandle, &gBootImageInfo);

    if(status != SystemP_SUCCESS)
    {
        gTransferError = true;
        tud_dfu_finish_flashing(DFU_STATUS_ERR_UNKNOWN);
    }
    else
    {
        tud_dfu_finish_flashing(DFU_STATUS_OK);
    }
}

/* Invoked when download completes and device expects manifesting */
/* phase is DFU_DNLOAD_SYNC (waiting for host to finish download) */
/* Firmware should perform self-validation and finalization */
/* Return DFU_STATUS_OK if successful, error status otherwise */

void tud_dfu_manifest_cb(uint8_t alt)
{
    int32_t status = SystemP_SUCCESS;
    SblDfuHeader completedHeader;
    (void)alt;

    if(gTransferError)
    {
        tud_dfu_finish_flashing(DFU_STATUS_ERR_UNKNOWN);
        status = SystemP_FAILURE;
    }

    if(status == SystemP_SUCCESS)
    {
        completedHeader = gBootloader0Args.currentHeader;

        gBootloader0Args.processingPhase = BOOTLOADER_DFU_PHASE_MANIFEST;
        gBootloader0Args.currentChunkSize = 0U;

        /* Finalize the DFU transfer - this validates and completes the loading */
        status = Bootloader_DFUParseAndLoadMultiCoreELF(bootHandle, &gBootImageInfo);
    }

    if(status == SystemP_SUCCESS)
    {
        if(completedHeader.msgType == SBL_DFU_MSG_TRANSFER_COMPLETED)
        {
            gTransferComplete = true;
            gTotalImagesReceived = completedHeader.args;
        }
        tud_dfu_finish_flashing(DFU_STATUS_OK);
    }
    else
    {
        gTransferError = true;
        tud_dfu_finish_flashing(DFU_STATUS_ERR_UNKNOWN);
    }
}

/* Invoked when the Host has sent ABORT or DETACH */
void tud_dfu_abort_cb(uint8_t alt)
{
    (void)alt;
    gTransferError = true;
}

/* TinyUSB DFU Timeout Callback */
uint32_t tud_dfu_get_timeout_cb(uint8_t alt, uint8_t state)
{
  (void) alt;
  if (state == DFU_DNBUSY)
  {
      return 1;
  }
  return 0;
}

void App_bootDFU()
{
    int32_t status;

    DebugP_log("\r\n");
    DebugP_log("Starting DFU Bootloader ... \r\n");

    Module_clockSBLEnable();
    Module_clockSBLSetFrequency();

    App_driversOpen();
    Bootloader_profileAddProfilePoint("SBL Drivers_open");

    status = Sciclient_getVersionCheck(1);
    Bootloader_profileAddProfilePoint("Sciclient Get Version");

    if(SystemP_SUCCESS == status)
    {
        Bootloader_Params bootParams;

        Bootloader_BootImageInfo_init(&gBootImageInfo);
        Bootloader_Params_init(&bootParams);

        /* Setup bootloader parameters */
        bootParams.bufIoTempBuf = &gMetadataBuf[0];
        bootParams.bufIoTempBufSize = METADATA_BUFFER_SIZE;

        bootHandle = Bootloader_open(CONFIG_BOOTLOADER_APP, &bootParams);

        if(bootHandle == NULL)
        {
            status = SystemP_FAILURE;
            DebugP_logError("DFU bootloader initialization failed\r\n");
        }

        Bootloader_profileAddProfilePoint("USB Init");

        DebugP_log("Waiting for USB DFU connection...\r\n");

        /* Main USB task loop - wait for DFU transfer to complete */
        while(!gTransferComplete && !gTransferError)
        {
            USB_processDwcEvents(gUsbHandle[CONFIG_USB0]);
            tud_task();
        }

        if(gTransferComplete)
        {
            DebugP_log("DFU transfer completed successfully\r\n");
            DebugP_log("Total images received: %d\r\n", gTotalImagesReceived);

            /* Get cores present map from bootloader config */
            Bootloader_Config *config = (Bootloader_Config *)bootHandle;
            coresPresentMap = config->coresPresentMap;

            /* Run CPUs */
            status = App_runCpus(bootHandle, &gBootImageInfo);
            Bootloader_close(bootHandle);
            
            Bootloader_profileUpdateMediaAndClk(BOOTLOADER_MEDIA_DFU, 0);

            if(status == SystemP_SUCCESS)
            {
                Bootloader_profileAddProfilePoint("SBL End");

                /* Print SBL log */
                Bootloader_profilePrintProfileLog();

                DebugP_log("Image loading done, switching to application ...\r\n");
                UART_flushTxFifo(gUartHandle[CONFIG_UART_SBL]);

                /* Restore CONFIG_UART_APP (WKUP_UART) for application logs */
                DebugP_uartSetDrvIndex(CONFIG_UART_APP);
            }
        }
        else
        {
            DebugP_logError("DFU transfer failed!\r\n");
            status = SystemP_FAILURE;
        }
    }

    if(status != SystemP_SUCCESS)
    {
        DebugP_log("Some tests have failed!!\r\n");
    }
}

void sbl_dfu_main(void * args)
{
    App_bootDFU();

    vTaskDelete(NULL);
}
