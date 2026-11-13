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
 * @file   usb_drv.h
 *
 * @brief  USB Driver Master Include File (Internal)
 */

#ifndef USB_DRV_H_
#define USB_DRV_H_

/* Core OS and type definitions */
#include "usb_os_defs.h"

/* USB protocol definitions (structures, constants) */
#include "usb_protocol.h"

/* Hardware register definitions */
#include "usb_dwc3_hw.h"

/* Protocol Control Driver definitions (has dwc_usb3_pcd struct) */
#include "usb_dwc3_pcd.h"

/* Device structures (uses dwc_usb3_pcd) */
#include "usb_dev.h"

/* OS-specific device layer (defines dwc_rd32/dwc_wr32) */
#include "usb_os_dev.h"

/* Core Interface Layer (uses dwc_rd32, so comes after os_dev.h) */
#include "usb_dwc3_cil.h"

#endif /* USB_DRV_H_ */
