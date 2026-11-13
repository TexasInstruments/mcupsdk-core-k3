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
#include <string.h>
#include "ti_drivers_config.h"
#include "ti_drivers_open_close.h"
#include "ti_board_open_close.h"
#include <drivers/soc.h>
#include <drivers/pinmux.h>
#include <drivers/device_manager/sciclient.h>
#include <drivers/bootloader.h>
#include <drivers/bootloader/bootloader_xmodem.h>
#include <drivers/bootloader/bootloader_uniflash.h>
#include <kernel/dpl/DebugP.h>
#include <kernel/dpl/CacheP.h>
#include <tusb.h>


/* ========================================================================== */
/*                           Macros & Typedefs                                */
/* ========================================================================== */

#define BOOTLOADER_UNIFLASH_MAX_FILE_SIZE (0x200000) /* This has to match the size of section in linker.cmd */
#define BOOTLOADER_UNIFLASH_VERIFY_BUF_MAX_SIZE (0x200000)

/* ========================================================================== */
/*                           Global Variables                                 */
/* ========================================================================== */

uint8_t gUniflashFileBuf[BOOTLOADER_UNIFLASH_MAX_FILE_SIZE] __attribute__((aligned(128), section(".bss.filebuf")));
uint8_t gUniflashVerifyBuf[BOOTLOADER_UNIFLASH_VERIFY_BUF_MAX_SIZE] __attribute__((aligned(128), section(".bss.filebuf")));

/* global pointer to point the filebuf */
uint8_t *gFileBufPtr = gUniflashFileBuf - sizeof(Bootloader_UniflashResponseHeader);

/* global variable to track received File size */
uint32_t gRecvFileSize = 0;

/* ========================================================================== */
/*                              Function Declaration                          */
/* ========================================================================== */

inline uint8_t parseUniRespHeader(Bootloader_UniflashResponseHeader* respHeader);


/* ========================================================================== */
/*                          Function Definitions                              */
/* ========================================================================== */

/* call this API to stop the booting process and spin, do that you can connect
 * debugger, load symbols and then make the 'loop' variable as 0 to continue execution
 * with debugger connected.
 */
void loop_forever()
{
    volatile uint32_t loop = 1;
    while(loop)
        ;
}

/* Main DFU task */
int dfu_task(void)
{
    while (1)
    {
	    USB_processDwcEvents(gUsbHandle[CONFIG_USB0]);
        tud_task();    /* tinyusb device task */
    }
    return 0;
}

int main()
{
    int32_t status = SystemP_SUCCESS;

    Bootloader_socWaitForFWBoot();

    System_init();
    status = Bootloader_socOpenFirewalls();
    DebugP_assertNoLog(status == SystemP_SUCCESS);

    Board_init();

    Drivers_open();

    status = Board_driversOpen();
    DebugP_assert(status == SystemP_SUCCESS);

    DebugP_log("Uniflash Started\r\n");

    tusb_init();

    DebugP_log("[USB][DFU] Device mode started\r\n");

    dfu_task();

    Drivers_close();
    Board_deinit();
    System_deinit();

    return 0;
}

/* ========================================================================== */
/*                             DFU callbacks                                  */
/* ========================================================================== */
/* Note: alt is used as the partition number, in order to support multiple partitions like FLASH, EEPROM, etc. */

/* Invoked right before tud_dfu_download_cb() (state=DFU_DNBUSY) or tud_dfu_manifest_cb() (state=DFU_MANIFEST)
* Application return timeout in milliseconds (bwPollTimeout) for the next download/manifest operation.
* During this period, USB host won't try to communicate with us. */

uint32_t tud_dfu_get_timeout_cb(uint8_t alt, uint8_t state)
{
  if ( state == DFU_DNBUSY )
  {
	  return 1;
  }

  return 0;
}

/* Invoked when received DFU_DNLOAD (wLength>0) following by DFU_GETSTATUS (state=DFU_DNBUSY) requests
* This callback could be returned before flashing op is complete (async).
* Once finished flashing, application must call tud_dfu_finish_flashing() */

void tud_dfu_download_cb(uint8_t alt, uint16_t block_num, uint8_t const* data, uint16_t length)
{
  (void) alt;
  (void) block_num;

  /* buffer overflow check */
  if((gRecvFileSize + length) <= BOOTLOADER_UNIFLASH_MAX_FILE_SIZE)
  {
	  memcpy((void*)gFileBufPtr, (void*)data, length);
	  gFileBufPtr += length;
	  gRecvFileSize += length;
	  tud_dfu_finish_flashing(DFU_STATUS_OK);
  }
  else
  {
      gFileBufPtr = gUniflashFileBuf - sizeof(Bootloader_UniflashResponseHeader);
	  gRecvFileSize = 0;
	  tud_dfu_finish_flashing(DFU_STATUS_ERR_FILE);
  }
}

/* Invoked when download process is complete, received DFU_DNLOAD (wLength=0) following by DFU_GETSTATUS (state=Manifest)
 * Application can do checksum, or actual flashing if buffered entire image previously.
 * Once finished flashing, application must call tud_dfu_finish_flashing() */

void tud_dfu_manifest_cb(uint8_t alt)
{
	(void) alt;
    uint8_t dfu_status = DFU_STATUS_OK;
    Bootloader_UniflashConfig uniflashConfig;
    Bootloader_UniflashResponseHeader respHeader;
    Bootloader_UniflashFileHeader fileHeader;

    memcpy(&fileHeader, gUniflashFileBuf - sizeof(Bootloader_UniflashResponseHeader), sizeof(Bootloader_UniflashFileHeader));

	/* Parse file buffer */
    uniflashConfig.flashIndex = Flash_getFlashInterfaceIndex(fileHeader.flashType);
    uniflashConfig.buf = gUniflashFileBuf - sizeof(Bootloader_UniflashResponseHeader);
    uniflashConfig.bufSize = 0; /* Actual fileSize will be parsed from the header */
    uniflashConfig.verifyBuf = gUniflashVerifyBuf;
    uniflashConfig.verifyBufSize = 0;

	/* Process the flash commands and return a response */
	Bootloader_uniflashProcessFlashCommands(&uniflashConfig, &respHeader);

	/* Parse response header */
	dfu_status = parseUniRespHeader(&respHeader);

	/* Reinitialize the same buffer to accept another file */
    gFileBufPtr = gUniflashFileBuf - sizeof(Bootloader_UniflashResponseHeader);
	gRecvFileSize = 0;

	/* update status */
	tud_dfu_finish_flashing(dfu_status);
}

uint8_t parseUniRespHeader(Bootloader_UniflashResponseHeader* respHeader)
{
	uint8_t dfu_status = DFU_STATUS_OK;

	/* Map error codes from Uniflash to DFU status codes */
	switch(respHeader->statusCode)
	{
		case BOOTLOADER_UNIFLASH_STATUSCODE_SUCCESS:
			dfu_status = DFU_STATUS_OK;
			break;

		case BOOTLOADER_UNIFLASH_STATUSCODE_MAGIC_ERROR:
			dfu_status = DFU_STATUS_ERR_UNKNOWN;
			break;

		case BOOTLOADER_UNIFLASH_STATUSCODE_OPTYPE_ERROR:
			dfu_status = DFU_STATUS_ERR_UNKNOWN;
			break;

		case BOOTLOADER_UNIFLASH_STATUSCODE_FLASH_ERROR:
			dfu_status = DFU_STATUS_ERR_WRITE;
			break;

		case BOOTLOADER_UNIFLASH_STATUSCODE_FLASH_VERIFY_ERROR:
			dfu_status = DFU_STATUS_ERR_VERIFY;
			break;

		case BOOTLOADER_UNIFLASH_STATUSCODE_FLASH_ERASE_ERROR:
			dfu_status = DFU_STATUS_ERR_ERASE;
			break;

		default:
			dfu_status = DFU_STATUS_ERR_UNKNOWN;
			break;
	}
	return dfu_status;
}

void tud_dfu_abort_cb(uint8_t alt)
{
    DebugP_log("[USB][DFU] Abort alt=%u\r\n", alt);
}

void tud_dfu_detach_cb(void)
{
    DebugP_log("[USB][DFU] Detach\r\n");
}
