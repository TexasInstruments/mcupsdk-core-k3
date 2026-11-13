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

#ifndef USB_SOC_AM275X_H_
#define USB_SOC_AM275X_H_

/* ========================================================================== */
/*                             Include Files                                  */
/* ========================================================================== */

#include <drivers/usb.h>
#include <stdint.h>
#include <drivers/hw_include/cslr_soc.h>
#include <drivers/hw_include/am275x/csl_usb2ss.h>
#include <drivers/hw_include/am275x/cslr_soc_baseaddress.h>
#include <kernel/dpl/SystemP.h>
#include <kernel/dpl/HwiP.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ========================================================================== */
/*                           Macros & Typedefs                                */
/* ========================================================================== */

/* Clock Frequencies */
#define USB_BUS_CLOCK_HZ        (250000000ULL)
#define USB_PHY_REF_CLOCK_HZ    (25000000ULL)

/* Maximum number of USB instances supported */
#define USB_MAX_INSTANCES   (1U)

/* ========================================================================== */
/*                         Structure Declarations                             */
/* ========================================================================== */

/* ========================================================================== */
/*                          Function Declarations                             */
/* ========================================================================== */

/**
 * \brief Initialize USB SOC-specific hardware
 *
 * This function performs AM275x-specific initialization:
 * - Enables USB module clocks via TISCI
 * - Configures clock frequencies (250MHz bus, 25MHz PHY ref)
 * - Initializes USB PHY
 * - Configures USB2SS wrapper
 * - Sets up interrupts
 *
 * \param instNum   Instance number (0-based)
 * \param hwAttrs   Pointer to hardware attributes (base addresses, interrupts)
 * \param obj       Pointer to USB object for storing runtime data
 *
 * \return SystemP_SUCCESS on success, SystemP_FAILURE otherwise
 */
int32_t USB_socInit(uint32_t instNum, USB_HwAttrs *hwAttrs, USB_Object *obj);

/**
 * \brief Deinitialize USB SOC-specific hardware
 *
 * This function performs AM275x-specific deinitialization:
 * - Disables USB interrupts
 * - Disables USB module clocks
 *
 * \param instNum   Instance number (0-based)
 * \param hwAttrs   Pointer to hardware attributes
 *
 * \return SystemP_SUCCESS on success, SystemP_FAILURE otherwise
 */
int32_t USB_socDeinit(uint32_t instNum, USB_HwAttrs *hwAttrs);

/* Internal SOC functions (not part of public API) */

/**
 * \brief Initialize AM275x USB PHY
 *
 * \param hwAttrs  Hardware attributes containing PHY base address and instance config
 *
 * \return SystemP_SUCCESS on success, SystemP_FAILURE otherwise
 */
int32_t USB_phyInit(const USB_HwAttrs *hwAttrs);

/**
 * \brief Initialize AM275x USB2SS wrapper
 *
 * \param hwAttrs  Hardware attributes containing wrapper and PHY base addresses
 *
 * \return SystemP_SUCCESS on success, SystemP_FAILURE otherwise
 */
int32_t USB_wrapperInit(const USB_HwAttrs *hwAttrs);

/**
 * \brief USB DWC3 task function
 *
 * Called periodically to process DWC3 events.
 *
 * \param obj   USB object for the instance being serviced
 */
void USB_dwcTask(USB_Object *obj);

/**
 * \brief Configure USB interrupt
 *
 * \param intr  Interrupt configuration register address
 */
void USB_configureInterrupt(uint32_t intr);

/**
 * \brief Disable USB interrupt
 *
 * \param intr  Interrupt configuration register address
 */
void USB_disableInterrupt(uint32_t intr);

/**
 * \brief Clear USB interrupt status
 */
void USB_clearInterrupt(void);

/**
 * \brief Initialize USB parameters to default values
 *
 * This function initializes a USB_Params structure to default values:
 * - transferMode: USB_MODE_DEVICE
 * - deviceClass: USB_CLASS_CDC
 * - speed: USB_SPEED_HIGH
 * - vendorId: 0x0451 (Texas Instruments)
 * - productId: 0x0000
 * - manufacturer: "Texas Instruments"
 * - product: "AM275x USB Device"
 * - serialNumber: "000000000001"
 * - Callbacks: NULL
 *
 * \param params    [OUT] Pointer to USB_Params structure to initialize
 */
void USB_Params_init(USB_Params *params);

/* ========================================================================== */
/*                       External Variable Declarations                       */
/* ========================================================================== */

/* Forward declaration for DWC3 device type (defined in usb_drv.h) */
struct dwc_usb3_device;
typedef struct dwc_usb3_device dwc_usb3_device_t;

/* Global EP buffers (defined in usb_dwc3.c) */
extern uint8_t ep_in_buf[][2048];
extern uint8_t ep_out_buf[][2048];

#ifdef __cplusplus
}
#endif

#endif /* USB_SOC_AM275X_H_ */
