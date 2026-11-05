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

#include <string.h>
#include <kernel/dpl/DebugP.h>
#include <tusb.h>
#include "ti_drivers_config.h"
#include "ti_drivers_open_close.h"


/* ========================================================================== */
/*                           Macros & Typedefs                                */
/* ========================================================================== */

#define APP_USB_DFU_MANIFEST_DONE       (0x1)
#define APP_USB_DFU_MANIFEST_PENDING    (0x00)
/* max filesize is 4KB */
#define APP_USB_DFU_MAX_FILE_SIZE       (4096)

/* ========================================================================== */
/*                           Global Variables                                 */
/* ========================================================================== */

uint8_t gUsbDfuFileBuf[APP_USB_DFU_MAX_FILE_SIZE];
uint8_t *gUsbDfuFileBufPtr = gUsbDfuFileBuf;

/* Global variable to track received File size */
uint32_t gUsbDfuRecvFileSize = 0;

/* Upload string */
const char* gUsbDfuUploadImage[2]=
{
  "Hello world from DFU! - Partition 0 \r\n",
};

/* flag to indicate manifest done or not */
uint8_t gUsbDfuManifestDone = 0;

/* ========================================================================== */
/*                          Function Definitions                              */
/* ========================================================================== */

void usb_dfu_main(void *args)
{
    (void)args;

    tusb_init();

    DebugP_log("[USB] DFU Device mode example started\r\n");

    for (;;)
    {
        USB_processDwcEvents(gUsbHandle[CONFIG_USB0]);
        tud_task_ext(0, false);

        if(gUsbDfuManifestDone == APP_USB_DFU_MANIFEST_DONE)
        {
            /* send the received file to uart as string */
            DebugP_log("\r\n%s",(char*)gUsbDfuFileBuf);
            gUsbDfuManifestDone = APP_USB_DFU_MANIFEST_PENDING;
            /* reset the buffer */
            (void)memset((void*)gUsbDfuFileBuf, 0, APP_USB_DFU_MAX_FILE_SIZE);
        }
    }
}

uint32_t tud_dfu_get_timeout_cb(uint8_t alt, uint8_t state)
{
    uint8_t timeout = 0U;

    if ( state == DFU_DNBUSY )
    {
        /* return 1ms timeout */
        timeout = (alt == 0) ? 1 : 100;
    }

    return timeout;
}

void tud_dfu_download_cb(uint8_t alt, uint16_t blockNum, uint8_t const *data, uint16_t length)
{
    (void) alt;
    (void) blockNum;

    /* Buffer overflow check */
    if((gUsbDfuRecvFileSize + length) <= APP_USB_DFU_MAX_FILE_SIZE)
    {
        (void)memcpy((void*)gUsbDfuFileBufPtr, (void*)data, length);
        gUsbDfuFileBufPtr += length;
        gUsbDfuRecvFileSize += length;
        tud_dfu_finish_flashing(DFU_STATUS_OK);
    }
    else
    {
        gUsbDfuRecvFileSize = 0;
        tud_dfu_finish_flashing(DFU_STATUS_ERR_FILE);
    }
}

void tud_dfu_manifest_cb(uint8_t alt)
{
    (void) alt;

    /* Indicate the flag that manifest stage has reached */
    gUsbDfuManifestDone = APP_USB_DFU_MANIFEST_DONE;

    /* Reinitialize the same buffer to accept another file */
    gUsbDfuFileBufPtr = gUsbDfuFileBuf;
    gUsbDfuRecvFileSize = 0;

    tud_dfu_finish_flashing(DFU_STATUS_OK);
}

uint16_t tud_dfu_upload_cb(uint8_t alt, uint16_t blockNum, uint8_t *data, uint16_t length)
{
    (void) blockNum;
    (void) length;

    uint16_t const xferLen = (uint16_t) strlen(gUsbDfuUploadImage[alt]);
    (void)memcpy(data, gUsbDfuUploadImage[alt], xferLen);

    return xferLen;
}

void tud_dfu_abort_cb(uint8_t alt)
{

}

void tud_dfu_detach_cb(void)
{
    
}
