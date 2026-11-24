/*
 * The MIT License (MIT)
 *
 * Copyright (c) 2018, hathach (tinyusb.org)
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 *
 * This file is part of the TinyUSB stack.
 */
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

/* Adapted by TI for running on its platform and SDK */

/* ========================================================================== */
/*                             Include Files                                  */
/* ========================================================================== */

#include <drivers/usb/syn/v0/include/usb.h>
#include "tusb_option.h"
#include <stdarg.h>
#include <stdio.h>
#include "device/dcd.h"
#include "usb_drv.h"
#include <kernel/dpl/DebugP.h>
#include <kernel/dpl/CacheP.h>
#include <kernel/nortos/dpl/common/printf.h>

/* ========================================================================== */
/*                          Function Declarations                             */
/* ========================================================================== */

/**
 * \brief Get USB instance 0 object
 *
 * \return Pointer to USB_Object for instance 0, or NULL if not configured
 */
static inline USB_Object *usbTinyUsbGetInstance0Obj(void)
{
    USB_Config *cfg = USB_getConfig(0U);
    return (cfg != NULL) ? cfg->object : NULL;
}

/**
 * \brief Get USB hardware attributes for a given port
 *
 * \param rhport  Root hub port number
 *
 * \return Pointer to USB_HwAttrs, or NULL if not configured
 */
static inline USB_HwAttrs *usbTinyUsbGetHwAttrs(uint8_t rhport)
{
    USB_Config *cfg = USB_getConfig(rhport);
    return (cfg != NULL) ? cfg->hwAttrs : NULL;
}

/* ========================================================================== */
/*                      Device API Function Definitions                       */
/* ========================================================================== */

/* Initialize controller to device mode */
bool dcd_init (uint8_t rhport, const tusb_rhport_init_t* rh_init)
{
    bool status = false;
    USB_Object *obj;
    USB_Config *config;
    uint32_t baseAddr = 0U;

    TU_LOG2("[dcd_init]\n");

    /* Use instance 0 - AM275x has only one USB instance */
    obj = usbTinyUsbGetInstance0Obj();

    if (obj != NULL)
    {
        /* Get base address from hardware attributes */
        if (obj->instNum == 0U && obj->drvHandle != NULL)
        {
            config = (USB_Config *)obj->drvHandle;
            if (config->hwAttrs != NULL)
            {
                baseAddr = config->hwAttrs->baseAddr;
            }
        }

        /* Initialize DWC3 driver */
        obj->dwc3Handle = NULL;
        obj->dwc3Handle = dwc_usb3_driver_init(baseAddr);

        if (obj->dwc3Handle != NULL)
        {
            status = true;
        }
    }

    return status;
}

/* Enable device interrupt */
void dcd_int_enable (uint8_t rhport)
{
    USB_HwAttrs *hwAttrs;

    hwAttrs = usbTinyUsbGetHwAttrs(rhport);
    if (hwAttrs != NULL)
    {
        HwiP_enableInt(hwAttrs->intrNum);
    }
    (void) rhport;
}

/* Disable device interrupt */
void dcd_int_disable (uint8_t rhport)
{
    USB_HwAttrs *hwAttrs;

    hwAttrs = usbTinyUsbGetHwAttrs(rhport);
    if (hwAttrs != NULL)
    {
        HwiP_disableInt(hwAttrs->intrNum);
    }
    (void) rhport;
}

/* Receive Set Address request, mcu port must also include status IN response */
void dcd_set_address (uint8_t rhport, uint8_t dev_addr)
{
    /* Not needed - peripheral automatically changes address during enumeration */
}

/* Wake up host */
void dcd_remote_wakeup (uint8_t rhport)
{
    TU_LOG2("[dcd_remote_wakeup]\n");
    (void) rhport;
}

/* Connect by enabling internal pull-up resistor on D+/D- */
void dcd_connect(uint8_t rhport)
{
}

/* Disconnect by disabling internal pull-up resistor on D+/D- */
void dcd_disconnect(uint8_t rhport)
{
}

void dcd_sof_enable(uint8_t rhport, bool en)
{

}
/* ========================================================================== */
/*                      Endpoint API Function Definitions                     */
/* ========================================================================== */

/* Configure endpoint's registers according to descriptor */
bool dcd_edpt_open (uint8_t rhport, tusb_desc_endpoint_t const * ep_desc)
{
    bool status = false;
    usb_ep_t *ep;
    USB_Object *obj;

    TU_LOG2("[dcd_edpt_open] ep_addr=%d\n", ep_desc->bEndpointAddress);

    obj = usbTinyUsbGetInstance0Obj();

    if (obj != NULL && obj->dwc3Handle != NULL)
    {
        /* Open the specific endpoint according to descriptor */
        ep = dwc_usb3_ep_enable((dwc_usb3_device_t *)obj->dwc3Handle, ep_desc, NULL);
        if (ep != NULL)
        {
            status = true;
        }
    }

    return status;
}

bool dcd_edpt_iso_alloc(uint8_t rhport, uint8_t ep_addr, uint16_t largest_packet_size)
{
    tusb_desc_endpoint_t desc_ep = { 0 };

    desc_ep.bLength = sizeof(tusb_desc_endpoint_t);
    desc_ep.bDescriptorType = TUSB_DESC_ENDPOINT;
    desc_ep.bEndpointAddress = ep_addr;
    desc_ep.bmAttributes.xfer = TUSB_XFER_ISOCHRONOUS;
    desc_ep.wMaxPacketSize = tu_htole16(largest_packet_size);
    desc_ep.bInterval = 1U;

    return dcd_edpt_open(rhport, &desc_ep);
}

bool dcd_edpt_iso_activate(uint8_t rhport, tusb_desc_endpoint_t const *ep_desc)
{
    (void)rhport;
    (void)ep_desc;

    return true;
}

void dcd_edpt_close_all (uint8_t rhport)
{
  (void) rhport;
  /* TODO implement dcd_edpt_close_all() */
}

void epXferCmplCb(usb_ep_t *ep, usb_request_t *req) {
    uint8_t dir   = tu_edpt_dir(ep->address);

    TU_LOG2("[epXferCmplCb] EP:%02X req(0x%08X) buf(0x%08X) status(%d) length(%d) actual(%d)\n",
            ep->address, (uintptr_t) req, (uintptr_t)req->buf, req->status, req->length, req->actual);

    if (dir == TUSB_DIR_IN) {
        /* inform the tud_task the transfer is completed */
        dcd_event_t event = { .rhport = 0, .event_id = DCD_EVENT_XFER_COMPLETE };
        event.xfer_complete.ep_addr = ep->address;
        event.xfer_complete.len     = req->actual;
        event.xfer_complete.result  = req->status;
        dcd_event_handler(&event, true);
        req->complete = 0;
    }
    else {
        /* buf and dma point at the same caller-supplied buffer (zero-copy);
         * invalidate so the CPU observes what the DMA engine just wrote */
        CacheP_inv((void *)req->buf, req->actual, CacheP_TYPE_ALL);

        /* inform the tud_task the transfer is completed */
        dcd_event_t event = { .rhport = 0, .event_id = DCD_EVENT_XFER_COMPLETE };
        event.xfer_complete.ep_addr = ep->address;
        event.xfer_complete.len     = req->actual;
        event.xfer_complete.result  = req->status;
        dcd_event_handler(&event, true);
        req->complete = 0;
    }
    USB_Object *obj = usbTinyUsbGetInstance0Obj();
    if (obj != NULL && obj->dwc3Handle != NULL)
    {
        dwc_usb3_free_request((dwc_usb3_device_t *)obj->dwc3Handle, ep, req);
    }
}

void inEp0XferCmplCb(usb_ep_t *ep, usb_request_t *req) {

    TU_LOG2("[inEp0XferCmplCb] EP:%02X req(0x%08X) buf(0x%08X) status(%d) length(%d) actual(%d)\n",
            0x80, (uintptr_t) req, (uintptr_t)req->buf, req->status, req->length, req->actual);
    /* inform the tud_task the transfer is completed */
    dcd_event_t event = { .rhport = 0, .event_id = DCD_EVENT_XFER_COMPLETE };
    event.xfer_complete.ep_addr = 0x80;
    event.xfer_complete.len     = req->actual;
    event.xfer_complete.result  = req->status;
    dcd_event_handler(&event, true);
    req->complete = 0;
}

void outEp0XferCmplCb(usb_ep_t *ep, usb_request_t *req) {

    TU_LOG2("[outEp0XferCmplCb] EP:%02X req(0x%08X) buf(0x%08X) status(%d) length(%d) actual(%d)\n",
            ep->address, (uintptr_t) req, (uintptr_t)req->buf, req->status, req->length, req->actual);

    TU_LOG2("[outEp0XferCmplCb] memcpy: from (0x%08X) to (0x%08X) redIdx(%d) (%d)bytes \n",
        (uintptr_t)req->dma, (uintptr_t)req->buf, 0x80, req->actual);
    /* Invalidate cache before reading DMA buffer to ensure we see actual USB data */
    CacheP_inv((void *)req->dma, req->actual, CacheP_TYPE_ALL);
    /* copy the received data from completed request buffer to TinyUSB buffer */
    memcpy((void *)req->buf, (void *)req->dma, req->actual);
    /* inform the tud_task the transfer is completed */
    dcd_event_t event = { .rhport = 0, .event_id = DCD_EVENT_XFER_COMPLETE };
    event.xfer_complete.ep_addr = 0;
    event.xfer_complete.len     = req->actual;
    event.xfer_complete.result  = req->status;
    dcd_event_handler(&event, true);
    req->complete = 0;
}

/* Submit a transfer, When complete dcd_event_xfer_complete() is invoked to notify the stack */
bool dcd_edpt_xfer (uint8_t rhport, uint8_t ep_addr, uint8_t * buffer, uint16_t total_bytes)
{
    uint8_t epnum = tu_edpt_number(ep_addr);
    uint8_t dir   = tu_edpt_dir(ep_addr);
    USB_Object *obj = usbTinyUsbGetInstance0Obj();
    if (obj == NULL || obj->dwc3Handle == NULL)
    {
        return false;
    }

    dwc_usb3_pcd_t *pcd = &((dwc_usb3_device_t *)obj->dwc3Handle)->pcd;
    dwc_usb3_pcd_ep_t  *pcd_ep = dwc_usb3_pcd_get_ep_by_addr(pcd, ep_addr);
    TU_LOG2("[dcd_edpt_xfer] ep:%02x \n", ep_addr);
    bool ret = true;

    if (epnum == 0){
        if (dir == TUSB_DIR_IN)
        {
            char *local_buf = (char *)pcd->ep0_status_buf;
            memcpy(local_buf, buffer, total_bytes);
            pcd_ep->dwc_ep.is_in = 1;
            if(total_bytes == 0){
                pcd->ep0state = EP0_IN_WAIT_NRDY;   // the host via setup_in_status_phase()
                                                   // the response can be seen on sniffer
                dcd_event_t event = { .rhport = 0, .event_id = DCD_EVENT_XFER_COMPLETE };
                event.xfer_complete.ep_addr = ep_addr;
                event.xfer_complete.len     = total_bytes;
                event.xfer_complete.result  = 0;
                dcd_event_handler(&event, true);
            }
            else {
                /* Writeback cache so DMA can read the data we just copied */
                CacheP_wb((void *)pcd->ep0_status_buf, total_bytes, CacheP_TYPE_ALL);

                pcd->ep0state = EP0_IN_DATA_PHASE;
                pcd->ep0_req->dwc_req.length = total_bytes;
                pcd->ep0_status_pending = 1;
                pcd->ep0_req->dwc_req.buf[0] = (char *)pcd->ep0_status_buf;
                pcd->ep0_req->dwc_req.bufdma[0] = pcd->ep0_status_buf_dma;
                pcd->ep0_req->dwc_req.actual = 0;
                pcd->ep0_req->usb_req.complete = inEp0XferCmplCb;
                dwc_usb3_pcd_ep0_start_transfer(pcd, pcd->ep0_req);
            }
        }
        else
        {
            pcd_ep->dwc_ep.is_in = 0;
            if(total_bytes == 0){
                       // this two lines trigger a response to
                pcd->ep0state = EP0_OUT_WAIT_NRDY;   // the host via setup_in_status_phase()
                                                   // the response can be seen on sniffer
                dcd_event_t event = { .rhport = 0, .event_id = DCD_EVENT_XFER_COMPLETE };
                event.xfer_complete.ep_addr = ep_addr;
                event.xfer_complete.len     = total_bytes;
                event.xfer_complete.result  = 0;
                dcd_event_handler(&event, true);
            }
            else
            {
                pcd->ep0state = EP0_OUT_DATA_PHASE;
                pcd->ep0_req->dwc_req.length = total_bytes;
                pcd->ep0_status_pending = 1;
                pcd->ep0->dwc_ep.send_zlp = 0;
                pcd->ep0_req->dwc_req.buf[0] = (char *)pcd->ep0_status_buf_dma;
                pcd->ep0_req->dwc_req.bufdma[0] = pcd->ep0_status_buf_dma;
                pcd->ep0_req->dwc_req.actual = 0;
                pcd->ep0_req->usb_req.buf = buffer;
                pcd->ep0_req->usb_req.dma = pcd->ep0_status_buf_dma;
                pcd->ep0_req->usb_req.complete = outEp0XferCmplCb;
                dwc_usb3_pcd_ep0_start_transfer(pcd, pcd->ep0_req);
            }
        }
    }
    else
    {
        usb_request_t * usb_req = dwc_usb3_alloc_request((dwc_usb3_device_t *)obj->dwc3Handle, &pcd_ep->usb_ep);
        if(usb_req==NULL)
        {
            /* pointer to usb_req was NULL pointer */
            ret = false;
        }
        else
        {
            usb_req->length = total_bytes;
            usb_req->actual = 0;
            usb_req->complete = epXferCmplCb;
            if (dir == TUSB_DIR_IN)
            {
                /* Zero-copy: DMA reads straight from the caller's buffer.
                 * Write back dirty cache lines first so the DMA engine sees
                 * committed data instead of stale RAM. */
                CacheP_wb((void *)buffer, total_bytes, CacheP_TYPE_ALL);
                usb_req->buf = (char *) buffer;
                usb_req->dma = (dwc_dma_t) buffer;
                dwc_usb3_ep_queue((dwc_usb3_device_t *)obj->dwc3Handle, &pcd_ep->usb_ep, usb_req);
            }
            else
            {
                /* Zero-copy: DMA writes straight into the caller's buffer.
                 * Cache invalidation happens on completion in epXferCmplCb()
                 * once the actual transfer length is known. */
                usb_req->buf = (char *) buffer;
                usb_req->dma = (dwc_dma_t) buffer;
                dwc_usb3_ep_queue((dwc_usb3_device_t *)obj->dwc3Handle, &pcd_ep->usb_ep, usb_req);
            }
        }
    }
    return ret;
}

/* Stall endpoint */
void dcd_edpt_stall (uint8_t rhport, uint8_t ep_addr)
{
    TU_LOG2("[dcd_edpt_stall] ep_addr=%d\n", ep_addr);
    USB_Object *obj = usbTinyUsbGetInstance0Obj();
    if (obj == NULL || obj->dwc3Handle == NULL)
    {
        return;
    }

    dwc_usb3_pcd_t *pcd = &((dwc_usb3_device_t *)obj->dwc3Handle)->pcd;
    dwc_usb3_pcd_ep_t *ep = dwc_usb3_pcd_get_ep_by_addr(pcd, ep_addr);
    dwc_usb3_pcd_ep_set_halt(pcd, ep, 1);
}

/* clear stall, data toggle is also reset to DATA0 */
void dcd_edpt_clear_stall (uint8_t rhport, uint8_t ep_addr)
{
    TU_LOG2("[dcd_edpt_clear_stall] ep_addr=%d\n", ep_addr);
    USB_Object *obj = usbTinyUsbGetInstance0Obj();
    if (obj == NULL || obj->dwc3Handle == NULL)
    {
        return;
    }

    dwc_usb3_pcd_t *pcd = &((dwc_usb3_device_t *)obj->dwc3Handle)->pcd;
    dwc_usb3_pcd_ep_t *ep = dwc_usb3_pcd_get_ep_by_addr(pcd, ep_addr);
    dwc_usb3_pcd_ep_set_halt(pcd, ep, 0);
}

/*------------------------------------------------------------------*/
/* Callback Functions - Called by Synopsys Driver
 * These functions bridge between the Synopsys driver and TinyUSB
 *------------------------------------------------------------------*/

/**
 * @brief Connect callback - Called by Synopsys driver when device connects
 *
 * This replaces the old TINYUSB_INTEGRATION code that was in dwc3_gadget.c
 */
void dwc_usb3_function_connect(dwc_usb3_device_t *usb3_dev, int speed)
{
    tusb_speed_t t_speed;

    /* Convert Synopsys speed to TinyUSB speed */
    switch (speed) {
        case USB_SPEED_LOW:
            t_speed = TUSB_SPEED_LOW;
            break;
        case USB_SPEED_FULL:
            t_speed = TUSB_SPEED_FULL;
            break;
        case USB_SPEED_HIGH:
            t_speed = TUSB_SPEED_HIGH;
            break;
        case USB_SPEED_SUPER:
            /* TinyUSB doesn't support SuperSpeed, fall back to High Speed */
            t_speed = TUSB_SPEED_HIGH;
            break;
        default:
            t_speed = TUSB_SPEED_HIGH;
            break;
    }

    TU_LOG2("[DCD] USB connected at speed %d\r\n", t_speed);

    /* Send bus reset event to TinyUSB stack */
    dcd_event_bus_reset(0, t_speed, true);
}

/**
 * @brief Disconnect callback - Called by Synopsys driver when device disconnects
 */
void dwc_usb3_function_disconnect(dwc_usb3_device_t *usb3_dev)
{
    TU_LOG2("[DCD] USB disconnected\r\n");

    /* Send unplugged event to TinyUSB stack */
    dcd_event_bus_signal(0, DCD_EVENT_UNPLUGGED, true);
}

/**
 * @brief Suspend callback - Called by Synopsys driver on USB suspend
 */
void dwc_usb3_function_suspend(dwc_usb3_device_t *usb3_dev)
{
    TU_LOG2("[DCD] USB suspend\r\n");

    /* Send suspend event to TinyUSB stack */
    dcd_event_bus_signal(0, DCD_EVENT_SUSPEND, true);
}

/**
 * @brief Resume callback - Called by Synopsys driver on USB resume
 */
void dwc_usb3_function_resume(dwc_usb3_device_t *usb3_dev)
{
    TU_LOG2("[DCD] USB resume\r\n");

    /* Send resume event to TinyUSB stack */
    dcd_event_bus_signal(0, DCD_EVENT_RESUME, true);
}

/**
 * @brief Setup callback - Called by Synopsys driver when setup packet received
 *
 * This replaces the old TINYUSB_INTEGRATION code that was in dwc3_gadget.c
 */
void dwc_usb3_no_os_setup(dwc_usb3_pcd_t *pcd, usb_device_request_t *ctrl)
{
    TU_LOG2("[DCD] Setup: %02x %02x %04x %04x %04x\r\n",
            ctrl->bmRequestType,
            ctrl->bRequest,
            UGETW(ctrl->wValue),
            UGETW(ctrl->wIndex),
            UGETW(ctrl->wLength));

    /* Send setup received event to TinyUSB stack */
    dcd_event_setup_received(0, (uint8_t*)ctrl, true);
}


#ifdef CFG_TUSB_DEBUG
int CFG_TUSB_DEBUG_PRINTF(const char *format, ...)
{
	va_list va;
	va_start(va,format);
	printf_("[TUSB MSG]");
	vprintf_(format,va);
	va_end(va);
	return 0 ;
}
#endif