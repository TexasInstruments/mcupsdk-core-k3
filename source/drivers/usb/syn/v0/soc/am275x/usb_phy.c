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
#include <kernel/dpl/AddrTranslateP.h>
#include <kernel/dpl/ClockP.h>
#include <kernel/dpl/DebugP.h>
#include <drivers/soc.h>

/* ========================================================================== */
/*                             Macros & Definitions                           */
/* ========================================================================== */

/* PHY configuration values from Cadence PHY User Guide */
#define USB_PHY_CLKSEL_HFOSO            (0x0U)     /* HFOSO clock source */
#define USB_PHY_PLL_REF_SEL_25MHZ       (0x6U)     /* 25MHz reference clock */
#define USB_PHY_PLL_REF_SEL_MASK        (0xFU)     /* PLL_REF_SEL[3:0] mask */

/* ========================================================================== */
/*                           Function Definitions                             */
/* ========================================================================== */

int32_t USB_phyInit(const USB_HwAttrs *hwAttrs)
{
    int32_t status = SystemP_SUCCESS;
    uint32_t wkupCtrlBase;
    volatile uint32_t *phyCtrlReg;
    volatile uint32_t *clkSelReg;
    uint32_t regVal;

    if (hwAttrs == NULL)
    {
        DebugP_logError("USB_phyInit: hwAttrs is NULL\r\n");
        status = SystemP_FAILURE;
    }

    if (status == SystemP_SUCCESS)
    {
        /* Configure SOC MMR registers (USB_PHY_CTRL, USB_CLKSEL) */
        wkupCtrlBase = CSL_WKUP_CTRL_MMR0_CFG0_BASE;

        /* Unlock WKUP MMR partition 1 (USB_PHY_CTRL is in partition 1) */
        SOC_controlModuleUnlockMMR(SOC_DOMAIN_ID_WKUP, 1);

        /* Configure USB_CLKSEL for HFOSO clock
         * Note: For multi-instance, offset would be calculated based on hwAttrs
         * Currently AM275x has only USB0, so using USB0 offset */
        clkSelReg = (volatile uint32_t *)(wkupCtrlBase + CSL_WKUP_CTRL_MMR_CFG0_USB0_CLKSEL);
        *clkSelReg = USB_PHY_CLKSEL_HFOSO;

        /* Configure USB_PHY_CTRL register for 25MHz reference clock
         * Note: For multi-instance, offset would be calculated based on hwAttrs
         * Currently AM275x has only USB0, so using USB0 offset */
        phyCtrlReg = (volatile uint32_t *)(wkupCtrlBase + CSL_WKUP_CTRL_MMR_CFG0_USB0_PHY_CTRL);
        regVal = *phyCtrlReg;

        /* Set PLL_REF_SEL[3:0] for 25MHz reference clock (from Cadence PHY guide) */
        regVal &= ~USB_PHY_PLL_REF_SEL_MASK;
        regVal |= USB_PHY_PLL_REF_SEL_25MHZ;

        *phyCtrlReg = regVal;

        /*
         * Cadence USB2 PHY performs automatic initialization:
         * - Calibrates using external 500Ω resistor on REXT pin
         * - Configures PLL for 60MHz UTMI clock from reference
         * - PLL locks automatically in ~150µs
         */
    }

    return status;
}

