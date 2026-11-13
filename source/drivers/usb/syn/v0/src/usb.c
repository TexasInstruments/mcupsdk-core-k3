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
 *  \file usb.c
 *
 *  \brief USB Device Driver Public API Implementation
 */

#include <drivers/usb.h>
#include <drivers/usb/syn/v0/soc/usb_soc.h>
#include "../include/usb_drv.h"
#include <kernel/dpl/DebugP.h>
#include <kernel/dpl/HwiP.h>
#include <kernel/dpl/SemaphoreP.h>
#include <string.h>

/* ========================================================================== */
/*                           Global Variables                                 */
/* ========================================================================== */

/** \brief Driver object for tracking init state */
typedef struct
{
    void              *lock;
    SemaphoreP_Object  lockObj;
} USB_DrvObj;

static USB_DrvObj gUsbDrvObj =
{
    .lock = NULL,
};

/* ========================================================================== */
/*                          Function Definitions                              */
/* ========================================================================== */

void USB_init(void)
{
    int32_t status;

    /* Initialize driver lock */
    status = SemaphoreP_constructMutex(&gUsbDrvObj.lockObj);
    if (status == SystemP_SUCCESS)
    {
        gUsbDrvObj.lock = &gUsbDrvObj.lockObj;
    }
}

void USB_deinit(void)
{
    /* Delete driver lock */
    if (gUsbDrvObj.lock != NULL)
    {
        SemaphoreP_destruct(&gUsbDrvObj.lockObj);
        gUsbDrvObj.lock = NULL;
    }
}

USB_Handle USB_open(uint32_t index, const USB_Params *params)
{
    int32_t status = SystemP_SUCCESS;
    USB_Handle handle = NULL;
    USB_Config *config = NULL;
    USB_Object *object = NULL;
    USB_HwAttrs *hwAttrs = NULL;
    USB_Params localParams;

    /* Check index */
    if (index >= gUsbConfigNum)
    {
        status = SystemP_FAILURE;
    }

    if (status == SystemP_SUCCESS)
    {
        config = &gUsbConfig[index];
    }

    if (gUsbDrvObj.lock != NULL)
    {
        SemaphoreP_pend(&gUsbDrvObj.lockObj, SystemP_WAIT_FOREVER);
    }

    if (status == SystemP_SUCCESS)
    {
        object = config->object;
        hwAttrs = config->hwAttrs;

        if (object->isOpen != 0)
        {
            /* Handle already opened */
            status = SystemP_FAILURE;
        }
    }

    if (status == SystemP_SUCCESS)
    {
        /* Use provided params or defaults */
        if (params == NULL)
        {
            USB_Params_init(&localParams);
            params = &localParams;
        }

        /* Initialize object */
        memset(object, 0, sizeof(USB_Object));
        object->instNum = index;  /* Store instance number */
        object->drvHandle = (void *)config; /* Store handle back-pointer */
        object->mode = params->transferMode;
        object->deviceClass = params->deviceClass;
        object->transferCompleteCb = params->transferCompleteCb;
        object->transferCbArgs = params->transferCbArgs;

        /* Create mutex for thread safety */
        status = SemaphoreP_constructMutex(&object->mutexLock);
        if (status != SystemP_SUCCESS)
        {
            DebugP_logError("USB_open: Failed to create mutex\r\n");
        }
    }

    if (status == SystemP_SUCCESS)
    {
        /* Create transfer semaphore */
        status = SemaphoreP_constructBinary(&object->transferSem, 0);
        if (status != SystemP_SUCCESS)
        {
            DebugP_logError("USB_open: Failed to create transfer semaphore\r\n");
            SemaphoreP_destruct(&object->mutexLock);
        }
    }

    if (status == SystemP_SUCCESS)
    {
        /* Initialize SOC layer (TISCI, PHY, Wrapper, Interrupts) */
        status = USB_socInit(index, hwAttrs, object);
        if (status != SystemP_SUCCESS)
        {
            DebugP_logError("USB_open: SOC initialization failed\r\n");
            SemaphoreP_destruct(&object->transferSem);
            SemaphoreP_destruct(&object->mutexLock);
        }
    }

    if (status == SystemP_SUCCESS)
    {
        object->isOpen = 1;
        handle = (USB_Handle)config;
    }

    if (gUsbDrvObj.lock != NULL)
    {
        SemaphoreP_post(&gUsbDrvObj.lockObj);
    }

    return handle;
}

void USB_close(USB_Handle handle)
{
    USB_Config *config;
    USB_Object *object;

    if (handle != NULL)
    {
        config = (USB_Config *)handle;
        object = config->object;

        if (gUsbDrvObj.lock != NULL)
        {
            SemaphoreP_pend(&gUsbDrvObj.lockObj, SystemP_WAIT_FOREVER);
        }

        if (object->isOpen != 0)
        {
            /* De-initialize DWC3 controller */
            if (object->dwc3Handle != NULL)
            {
                dwc_usb3_driver_remove();
                object->dwc3Handle = NULL;
            }

            /* De-initialize SOC layer */
            USB_socDeinit(object->instNum, config->hwAttrs);

            /* Destroy synchronization objects */
            SemaphoreP_destruct(&object->transferSem);
            SemaphoreP_destruct(&object->mutexLock);

            /* Mark as closed */
            object->isOpen = 0;
            object->drvHandle = NULL;
        }

        if (gUsbDrvObj.lock != NULL)
        {
            SemaphoreP_post(&gUsbDrvObj.lockObj);
        }
    }
}

USB_Config *USB_getConfig(uint32_t index)
{
    USB_Config *config = NULL;

    if (index < gUsbConfigNum)
    {
        config = &gUsbConfig[index];
    }

    return config;
}

int32_t USB_getStats(USB_Handle handle, uint32_t *transferCount, uint32_t *errorCount)
{
    USB_Config *config;
    USB_Object *object;
    int32_t status = SystemP_FAILURE;

    if (handle != NULL)
    {
        config = (USB_Config *)handle;
        object = config->object;

        if (object->isOpen != 0)
        {
            if (transferCount != NULL)
            {
                *transferCount = object->transferCount;
            }

            if (errorCount != NULL)
            {
                *errorCount = object->errorCount;
            }

            status = SystemP_SUCCESS;
        }
    }

    return status;
}

void USB_processDwcEvents(USB_Handle handle)
{
    USB_Config *config;
    USB_Object *object;

    if (handle != NULL)
    {
        config = (USB_Config *)handle;
        object = config->object;
        if (object != NULL && object->isOpen != 0 && object->dwc3Handle != NULL)
        {
            dwc_usb3_task((dwc_usb3_device_t *)object->dwc3Handle);
        }
    }
}

/**
 * \brief USB interrupt handler
 *
 * Handles USB controller interrupts by invoking the DWC3 IRQ handler
 * and incrementing the transfer count.
 *
 * \param args  Pointer to USB_Object
 */
static void USB_interruptHandler(void *args)
{
    USB_Object *object = (USB_Object *)args;

    if (object != NULL && object->dwc3Handle != NULL)
    {
        dwc_usb3_irq((dwc_usb3_device_t *)object->dwc3Handle, 0);
        object->transferCount++;
    }
}
