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

/* ========================================================================== */
/*                             Include Files                                  */
/* ========================================================================== */

#include "usb_soc.h"
#include "../../include/usb_drv.h"
#include <drivers/sciclient.h>
#include <drivers/soc.h>
#include <kernel/dpl/ClockP.h>
#include <kernel/dpl/DebugP.h>
#include <kernel/dpl/AddrTranslateP.h>

/* ========================================================================== */
/*                             Macro Definitions                              */
/* ========================================================================== */

#define USB_GSBUSCFG0_HBURSTLEN_MASK            (0x000000FFU)
#define USB_GSBUSCFG0_HBURSTLEN_INCR128         (127U)

/* ========================================================================== */
/*                                Function Declarations                       */
/* ========================================================================== */

static void usbdIntrConfig(USB_Object *obj, USB_HwAttrs *hwAttrs);
static void usbCoreIntrHandler(void *args);
static void USB_applyControllerRequirements(uint32_t controllerBaseAddr);

/* ========================================================================== */
/*                      API Function Definitions                              */
/* ========================================================================== */

static void USB_applyControllerRequirements(uint32_t controllerBaseAddr)
{
    CSL_usb2ss_gblRegs *globalRegs = (CSL_usb2ss_gblRegs *)(controllerBaseAddr + CSL_USB2SS_GBL_GSBUSCFG0);
    uint32_t gctlReg;
    uint32_t gfladjReg;
    uint32_t usb2PhycfgReg = 0;
    uint32_t gsbuscfg0Reg;
    uint32_t hburstLen;
    uint32_t u2FreeclkExists;

    /* Use UTMI timing only for SOF and disable refclk LPM selection. */
    gctlReg = globalRegs->GCTL;
    if ((gctlReg & CSL_USB2SS_GBL_GCTL_SOFITPSYNC_MASK) != 0U)
    {
        DebugP_logError(
            "  Requirement not met: GCTL.SOFITPSYNC must be 0 (GCTL=0x%08x)\r\n",
            gctlReg);
    }
    gctlReg &= ~CSL_USB2SS_GBL_GCTL_SOFITPSYNC_MASK;
    globalRegs->GCTL = gctlReg;

    gfladjReg = globalRegs->GFLADJ;
    if ((gfladjReg & CSL_USB2SS_GBL_GFLADJ_GFLADJ_REFCLK_LPM_SEL_MASK) != 0U)
    {
        DebugP_logError(
            "  Requirement not met: GFLADJ.REFCLK_LPM_SEL must be 0 (GFLADJ=0x%08x)\r\n",
            gfladjReg);
    }
    gfladjReg &= ~CSL_USB2SS_GBL_GFLADJ_GFLADJ_REFCLK_LPM_SEL_MASK;
    globalRegs->GFLADJ = gfladjReg;

    /* Keep the USB2 PHY active for device-mode endpoint programming */
    usb2PhycfgReg = globalRegs->GPHY.GUSB2PHYCFG;
    u2FreeclkExists = (usb2PhycfgReg & CSL_USB2SS_GBL_GPHY_GUSB2PHYCFG_U2_FREECLK_EXISTS_MASK) >>
        CSL_USB2SS_GBL_GPHY_GUSB2PHYCFG_U2_FREECLK_EXISTS_SHIFT;

    if (u2FreeclkExists != 0U)
    {
        DebugP_logError("USB: GUSB2PHYCFG.U2_FREECLK_EXISTS must be 0 (current=0x%08x)\r\n",
            usb2PhycfgReg);
    }

    usb2PhycfgReg &= ~CSL_USB2SS_GBL_GPHY_GUSB2PHYCFG_U2_FREECLK_EXISTS_MASK;
    globalRegs->GPHY.GUSB2PHYCFG = usb2PhycfgReg;

    /* The integration guide limits the maximum burst length to INCR128. */
    gsbuscfg0Reg = globalRegs->GSBUSCFG0;
    hburstLen = gsbuscfg0Reg & USB_GSBUSCFG0_HBURSTLEN_MASK;
    if (hburstLen > USB_GSBUSCFG0_HBURSTLEN_INCR128)
    {
        DebugP_logError("USB: GSBUSCFG0.HBURSTLEN must be <= %u (current=%u, correcting)\r\n",
            USB_GSBUSCFG0_HBURSTLEN_INCR128, hburstLen);

        gsbuscfg0Reg &= ~USB_GSBUSCFG0_HBURSTLEN_MASK;
        gsbuscfg0Reg |= USB_GSBUSCFG0_HBURSTLEN_INCR128;
        globalRegs->GSBUSCFG0 = gsbuscfg0Reg;
    }
}

int32_t USB_socInit(uint32_t instNum, USB_HwAttrs *hwAttrs, USB_Object *obj)
{
    int32_t status = SystemP_SUCCESS;
    uint64_t currentFreq = 0;

    /* Validate instance number */
    if (instNum >= USB_MAX_INSTANCES)
    {
        DebugP_logError("USB_socInit: Invalid instance number %d (max=%d)\r\n",
                        instNum, USB_MAX_INSTANCES);
        status = SystemP_FAILURE;
    }

    if (status == SystemP_SUCCESS && hwAttrs == NULL)
    {
        DebugP_logError("USB_socInit: Null hwAttrs for instance %d\r\n", instNum);
        status = SystemP_FAILURE;
    }

    if (status == SystemP_SUCCESS)
    {
        /* Reset the controller */
        CSL_usb2ss_devRegs *devRegs = (CSL_usb2ss_devRegs *)(hwAttrs->baseAddr + CSL_USB2SS_DEV_DCFG);
        devRegs->DCTL |= CSL_USB2SS_DEV_DCTL_CSFTRST_MASK;

        /* Initialize the PHY */
        status = USB_phyInit(hwAttrs);
    }

    if (status == SystemP_SUCCESS)
    {
        status = SOC_moduleClockEnable(TISCI_DEV_MAIN_USB0_ISO_VD, 1);

        /* Enable USB module clock using instance-specific TISCI device ID */
        status = SOC_moduleClockEnable(hwAttrs->tisciDevId, 1);
    }

    if (status == SystemP_SUCCESS)
    {
        /* Configure bus clock (250 MHz) if needed - using instance-specific TISCI IDs */
        status = Sciclient_pmGetModuleClkFreq(
            hwAttrs->tisciDevId,
            hwAttrs->tisciClkBus,
            &currentFreq,
            SystemP_WAIT_FOREVER
        );

        if (status == SystemP_SUCCESS && currentFreq != USB_BUS_CLOCK_HZ)
        {
            status = SOC_moduleSetClockFrequency(
                hwAttrs->tisciDevId,
                hwAttrs->tisciClkBus,
                USB_BUS_CLOCK_HZ
            );

            if (status != SystemP_SUCCESS)
            {
                DebugP_logError("USB_socInit: Failed to set bus clock to 250MHz\r\n");
            }
        }
    }

    if (status == SystemP_SUCCESS)
    {
        /* Configure PHY reference clock (25 MHz) if needed - using instance-specific TISCI IDs */
        currentFreq = 0;
        status = Sciclient_pmGetModuleClkFreq(
            hwAttrs->tisciDevId,
            hwAttrs->tisciClkPhyRef,
            &currentFreq,
            SystemP_WAIT_FOREVER
        );

        if (status == SystemP_SUCCESS && currentFreq != USB_PHY_REF_CLOCK_HZ)
        {
            status = SOC_moduleSetClockFrequency(
                hwAttrs->tisciDevId,
                hwAttrs->tisciClkPhyRef,
                USB_PHY_REF_CLOCK_HZ
            );
        }
    }

    if (status == SystemP_SUCCESS)
    {
        obj->hwiParamsUsb.args = obj;
        obj->hwiParamsUsb.callback = usbCoreIntrHandler;
        obj->hwiParamsUsb.intNum = hwAttrs->intrNum;
        obj->hwiParamsUsb.priority = hwAttrs->intrPriority;
    }

    if (status == SystemP_SUCCESS)
    {
        USB_applyControllerRequirements(hwAttrs->baseAddr);
    }

    /* Initialize wrapper using instance-specific configuration */
    if (status == SystemP_SUCCESS)
    {
        status = USB_wrapperInit(hwAttrs);

        if (status != SystemP_SUCCESS)
        {
            DebugP_logError("USB_socInit: Wrapper initialization failed\r\n");
        }
    }

    /* Configure interrupts for this instance */
    if (status == SystemP_SUCCESS)
    {
        usbdIntrConfig(obj, hwAttrs);
    }

    return status;
}

int32_t USB_socDeinit(uint32_t instNum, USB_HwAttrs *hwAttrs)
{
    int32_t status = SystemP_SUCCESS;

    /* Validate instance number */
    if (instNum >= USB_MAX_INSTANCES)
    {
        DebugP_logError("USB_socDeinit: Invalid instance number %d (max=%d)\r\n",
                        instNum, USB_MAX_INSTANCES);
        return SystemP_FAILURE;
    }

    /* Disable interrupt for this instance */
    if (hwAttrs != NULL)
    {
        HwiP_disableInt(hwAttrs->intrNum);
    }

    /* Disable USB module clock using instance-specific TISCI device ID */
    if (hwAttrs != NULL)
    {
        status = SOC_moduleClockEnable(hwAttrs->tisciDevId, 0);

        if (status != SystemP_SUCCESS)
        {
            DebugP_logError("USB_socDeinit: Failed to disable USB module clock\r\n");
        }
    }

    return status;
}

void USB_dwcTask(USB_Object *obj)
{
    if ((obj != NULL) && (obj->dwc3Handle != NULL))
    {
        dwc_usb3_task((dwc_usb3_device_t *)obj->dwc3Handle);
    }
}

static void usbdIntrConfig(USB_Object *obj, USB_HwAttrs *hwAttrs)
{
    /* Configure interrupt from attributes */
    HwiP_Params_init(&obj->hwiParamsUsb);
    obj->hwiParamsUsb.intNum = hwAttrs->intrNum;
    obj->hwiParamsUsb.priority = hwAttrs->intrPriority;
    obj->hwiParamsUsb.callback = usbCoreIntrHandler;
    obj->hwiParamsUsb.args = obj;  /* Pass USB object to ISR */

#if defined(__C7504__) || defined(__C7524__)
    /* C7X CLEC event mapping */
    obj->hwiParamsUsb.eventId = hwAttrs->evntNum + USB_CLEC_OFFSET;
#endif

    HwiP_construct(&obj->hwiObjUsb, &obj->hwiParamsUsb);

    /* Enable interrupt */
    HwiP_enableInt(hwAttrs->intrNum);
}

/* Main entry point for DWC core interrupt handler
 * Matching interrupt callback function API */
static void usbCoreIntrHandler(void *args)
{
    USB_Object *obj = (USB_Object *)args;

    /* Call device interrupt handler for this instance */
    if ((obj != NULL) && (obj->dwc3Handle != NULL))
    {
        dwc_usb3_irq((dwc_usb3_device_t *)obj->dwc3Handle, 0xdd);
    }
}

void USB_Params_init(USB_Params *params)
{
    if (params != NULL)
    {
        memset(params, 0, sizeof(USB_Params));

        /* Set defaults */
        params->transferMode = USB_MODE_DEVICE;
        params->deviceClass = USB_CLASS_CDC;
        params->speed = USB_SPEED_HIGH;
        params->vendorId = 0x0451;  /* Texas Instruments */
        params->productId = 0x0000;
        params->manufacturer = "Texas Instruments";
        params->product = "AM275x USB Device";
        params->serialNumber = "000000000001";
        params->transferCompleteCb = NULL;
        params->transferCbArgs = NULL;
    }
}