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

#include "usb_soc.h"
#include <kernel/dpl/DebugP.h>
#include <kernel/dpl/ClockP.h>

/* ========================================================================== */
/*                           Macros & Definitions                             */
/* ========================================================================== */

/** \brief Maximum number of VBUS poll attempts */
#define USB_VBUS_POLL_COUNT_MAX     (5U)
/** \brief VBUS poll interval in microseconds */
#define USB_VBUS_POLL_INTERVAL_US   (1000U)
/** \brief VBUS valid status bit mask */
#define USB_VBUS_VALID_MASK         (0x1U)

/* ========================================================================== */
/*                           Function Definitions                             */
/* ========================================================================== */

int32_t USB_wrapperInit(const USB_HwAttrs *hwAttrs)
{
    int32_t status = SystemP_SUCCESS;
    CSL_usb2ss_usb2ss_cfgRegs *wrapperRegs;
    CSL_usb2ss_phy2Regs *phyRegs;
    uint32_t regVal;

    if (hwAttrs == NULL)
    {
        DebugP_logError("USB_wrapperInit: hwAttrs is NULL\r\n");
        status = SystemP_FAILURE;
    }

    if (status == SystemP_SUCCESS)
    {
        /* Use instance-specific PHY base address */
        phyRegs = (CSL_usb2ss_phy2Regs *)hwAttrs->phyBaseAddr;
        regVal = phyRegs->PLL_REG12;  // Offset 0x130
        regVal |= CSL_USB2SS_PHY2_PLL_REG12_PLL_LDO_REF_EN_MASK | CSL_USB2SS_PHY2_PLL_REG12_PLL_LDO_REF_EN_EN_MASK;
        phyRegs->PLL_REG12 = regVal;

        /* Use instance-specific wrapper base address */
        wrapperRegs = (CSL_usb2ss_usb2ss_cfgRegs *)hwAttrs->wrapperBaseAddr;

        /*
         * Critical: Set MODE_VALID bit for fixed device role
         * ====================================================
         * From USB2SS_16FFC Module Specification v1.0.10.0, §10.3.1:
         * "For fixed role application, software is expected to set
         *  mode_valid before programming the Controller"
         *
         * Without MODE_VALID=1:
         * - PHY enters L3 powered-off state
         * - DP pull-up resistor remains disabled
         * - USB device enumeration FAILS
         *
         * This is the most critical step for device mode operation.
         */

        /* Set MODE_VALID bit in MODE_CONTROL register */
        CSL_FINS(wrapperRegs->MODE_CONTROL,
                 USB2SS_USB2SS_CFG_MODE_CONTROL_MODE_VALID, 1U);

        uint32_t vbusStatus = wrapperRegs->VBUS_STAT;
        /* Poll VBUS valid for up to 5 ms (1 ms interval) */
        for (uint32_t i = 0U; i < USB_VBUS_POLL_COUNT_MAX; i++)
        {
            vbusStatus = wrapperRegs->VBUS_STAT;
            if ((vbusStatus & USB_VBUS_VALID_MASK) != 0U)
            {
                break;
            }
            ClockP_usleep(USB_VBUS_POLL_INTERVAL_US);
        }

        if ((vbusStatus & USB_VBUS_VALID_MASK) == 0U)
        {
            status = SystemP_FAILURE;
            DebugP_logWarn("  Device may not enumerate. Check VBUS divider circuit.\r\n");
        }
        else
        {
            status = SystemP_SUCCESS;
        }

    }

    return status;
}

