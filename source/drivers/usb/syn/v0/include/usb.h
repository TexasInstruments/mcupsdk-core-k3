/*
 *  Copyright (C) 2026 Texas Instruments Incorporated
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

/**
 *  \defgroup DRV_USB_MODULE APIs for USB
 *  \ingroup DRV_MODULE
 *
 *  This module contains APIs to program and use the USB module.
 *
 *  @{
 */

/**
 *  \file v0/usb.h
 *
 *  \brief USB Driver Public API
 *
 *  This is the main public header for the USB driver. Applications should
 *  include this file to access USB functionality.
 */

#ifndef USB_H_
#define USB_H_

/* ========================================================================== */
/*                             Include Files                                  */
/* ========================================================================== */

#include <stdint.h>
#include <stdbool.h>
#include <kernel/dpl/SystemP.h>
#include <kernel/dpl/SemaphoreP.h>
#include <kernel/dpl/HwiP.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ========================================================================== */
/*                           Macros & Typedefs                                */
/* ========================================================================== */

/** \brief Forward declaration of USB configuration */
typedef struct USB_Config_s      *USB_Handle;

/** 
 *  \anchor USB_TransferMode
 *  \name USB Transfer Modes
 *  @{
 */
/** \brief USB device mode */
#define USB_MODE_DEVICE                 (0U)
/** \brief USB host mode (not yet supported) */
#define USB_MODE_HOST                   (1U)
/** @} */

/**
 *  \anchor USB_DeviceClass
 *  \name USB Device Classes
 *  @{
 */
/** \brief USB Audio Device Class */
#define USB_CLASS_AUDIO                 (0x01U)
/** \brief USB Communications Device Class (CDC) */
#define USB_CLASS_CDC                   (0x02U)
/** \brief USB Human Interface Device (HID) */
#define USB_CLASS_HID                   (0x03U)
/** \brief USB Mass Storage Class (MSC) */
#define USB_CLASS_MSC                   (0x08U)
/** \brief USB Device Firmware Upgrade (DFU) */
#define USB_CLASS_DFU                   (0xFEU)
/** \brief USB Miscellaneous Device Class (Composite) */
#define USB_CLASS_MISC                  (0xEFU)
/** \brief USB Vendor Specific */
#define USB_CLASS_VENDOR                (0xFFU)
/** @} */

/**
 *  \anchor USB_Speed
 *  \name USB Speeds
 *
 *  These constants match the values from the internal usb_protocol.h
 *  and are provided here for application use with USB_Params.
 *  @{
 */
/** \brief USB Low Speed (1.5 Mbps) */
#ifndef USB_SPEED_LOW
#define USB_SPEED_LOW                   (1U)
#endif
/** \brief USB Full Speed (12 Mbps) */
#ifndef USB_SPEED_FULL
#define USB_SPEED_FULL                  (2U)
#endif
/** \brief USB High Speed (480 Mbps) */
#ifndef USB_SPEED_HIGH
#define USB_SPEED_HIGH                  (3U)
#endif
/** \brief USB Super Speed (5 Gbps) */
#ifndef USB_SPEED_SUPER
#define USB_SPEED_SUPER                 (5U)
#endif
/** @} */

/* ========================================================================== */
/*                         Structure Declarations                             */
/* ========================================================================== */

/**
 * \brief USB driver parameters
 *
 * This structure contains initialization parameters for the USB driver.
 * Initialize with USB_Params_init() before use.
 */
typedef struct
{
    uint32_t    transferMode;               /**< Transfer mode (\ref USB_TransferMode) */
    uint32_t    deviceClass;                /**< USB device class (\ref USB_DeviceClass) */
    uint32_t    speed;                      /**< USB speed (typically USB_SPEED_HIGH) */
    uint16_t    vendorId;                   /**< USB vendor ID */
    uint16_t    productId;                  /**< USB product ID */
    const char *manufacturer;               /**< Manufacturer string */
    const char *product;                    /**< Product string */
    const char *serialNumber;               /**< Serial number string */
    void      (*transferCompleteCb)(void *handle, void *args);  /**< Transfer complete callback */
    void       *transferCbArgs;             /**< Callback arguments */
} USB_Params;

/**
 * \brief USB driver runtime object
 *
 * This structure holds the runtime state of the USB driver.
 * It is allocated per USB instance and initialized during USB_open().
 *
 * \note This is an opaque structure. Applications should not access fields directly.
 */
typedef struct
{
    uint32_t                instNum;                    /**< Instance number */
    uint32_t                isOpen;                     /**< Instance opened flag */
    void                   *drvHandle;                  /**< Handle back-pointer to USB_Config */
    void                   *dwc3Handle;                 /**< DWC3 controller handle */
    uint32_t                mode;                       /**< Transfer mode */
    uint32_t                deviceClass;                /**< Device class */
    void                  (*transferCompleteCb)(void *handle, void *args);  /**< Callback */
    void                   *transferCbArgs;             /**< Callback args */
    uint32_t                transferCount;              /**< Transfer count */
    uint32_t                errorCount;                 /**< Error count */
    SemaphoreP_Object       mutexLock;                  /**< Driver mutex */
    SemaphoreP_Object       transferSem;                /**< Transfer semaphore */
    HwiP_Params             hwiParamsUsb;               /**< Interrupt parameters */
    HwiP_Object             hwiObjUsb;                  /**< Interrupt object */
} USB_Object;

/**
 * \brief USB hardware attributes
 *
 * This structure contains hardware-specific configuration for the USB controller.
 * It is typically populated by SysConfig based on the SOC and core being used.
 *
 * Applications typically do not need to access this structure directly.
 */
typedef struct
{
    uint32_t                baseAddr;                   /**< USB controller base address */
    uint32_t                phyBaseAddr;                /**< USB PHY base address */
    uint32_t                wrapperBaseAddr;            /**< USB wrapper base address */
    uint32_t                tisciDevId;                 /**< TISCI device ID for this USB instance */
    uint32_t                tisciClkBus;                /**< TISCI bus clock ID */
    uint32_t                tisciClkPhyRef;             /**< TISCI PHY reference clock ID */
    uint32_t                intrNum;                    /**< Interrupt number */
    uint32_t                evntNum;                    /**< Event number (C7X CLEC only) */
    uint32_t                intrPriority;               /**< Interrupt priority */
} USB_HwAttrs;

/**
 * \brief USB driver configuration
 *
 * This structure ties together the hardware attributes and runtime object
 * for a USB instance. It is typically generated by SysConfig.
 */
typedef struct USB_Config_s
{
    USB_Object             *object;                     /**< Runtime object */
    USB_HwAttrs            *hwAttrs;                    /**< Hardware attributes */
} USB_Config;

/* ========================================================================== */
/*                          Function Declarations                             */
/* ========================================================================== */

/**
 * \brief Initialize the USB driver
 *
 * This function initializes the USB driver's global state.
 * It should be called once during system initialization before any
 * other USB driver functions.
 *
 * Typically called from System_init() via Drivers_usbInit().
 */
void USB_init(void);

/**
 * \brief Deinitialize the USB driver
 *
 * This function deinitializes the USB driver's global state.
 * Typically called from System_deinit().
 */
void USB_deinit(void);

/**
 * \brief Open a USB instance
 *
 * This function opens and initializes a USB instance. It:
 * - Initializes the SOC-specific hardware (clocks, PHY, wrapper)
 * - Initializes the DWC3 USB controller
 * - Sets up interrupts
 *
 * \param index     Index into gUsbConfig array (typically CONFIG_USB0)
 * \param params    Pointer to USB_Params structure, or NULL for defaults
 *
 * \return USB_Handle on success, NULL on failure
 *
 * \sa USB_close()
 */
USB_Handle USB_open(uint32_t index, const USB_Params *params);

/**
 * \brief Close a USB instance
 *
 * This function closes a USB instance and frees associated resources.
 *
 * \param handle    USB_Handle returned from USB_open()
 *
 * \sa USB_open()
 */
void USB_close(USB_Handle handle);

/**
 * \brief Get USB configuration structure
 *
 * This function returns a pointer to the USB_Config structure for
 * the specified instance.
 *
 * \param index     Index into gUsbConfig array
 *
 * \return Pointer to USB_Config, or NULL if index is invalid
 */
USB_Config *USB_getConfig(uint32_t index);

/**
 * \brief Get USB transfer statistics
 *
 * This function retrieves transfer statistics for a USB instance.
 *
 * \param handle            USB_Handle returned from USB_open()
 * \param transferCount     [OUT] Transfer count (can be NULL)
 * \param errorCount        [OUT] Error count (can be NULL)
 *
 * \return SystemP_SUCCESS on success, SystemP_FAILURE otherwise
 */
int32_t USB_getStats(USB_Handle handle, uint32_t *transferCount, uint32_t *errorCount);

/**
 * \brief Process DWC3 hardware events
 *
 * This function services the Synopsis DWC3 USB controller hardware layer.
 * It must be called periodically (typically from the main loop or an RTOS task)
 * to handle USB hardware interrupts and events.
 *
 * For device mode applications using TinyUSB, call this function along with
 * tud_task() to service both the hardware and stack layers:
 *
 * \code
 * while (1)
 * {
 *     USB_processDwcEvents(gUsbHandle[CONFIG_USB0]);  // Hardware layer
 *     tud_task();                                      // Stack layer
 *     // Application logic here
 * }
 * \endcode
 *
 * \param handle    USB_Handle returned from USB_open()
 *
 * \note This function is non-blocking and returns immediately after processing
 *       pending hardware events.
 */
void USB_processDwcEvents(USB_Handle handle);

/* ========================================================================== */
/*                       External Variable Declarations                       */
/* ========================================================================== */

/**
 * \brief Externally defined driver configuration array
 *
 * This array is typically generated by SysConfig in ti_drivers_config.c
 * It contains one entry per USB instance configured in the system.
 */
extern USB_Config gUsbConfig[];

/**
 * \brief Externally defined driver configuration array size
 *
 * This is typically generated by SysConfig in ti_drivers_config.c
 */
extern uint32_t gUsbConfigNum;

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* USB_H_ */
