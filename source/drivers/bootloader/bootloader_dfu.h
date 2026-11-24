/*
 *  Copyright (C) 2024 Texas Instruments Incorporated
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

#ifndef BOOTLOADER_DFU_H
#define BOOTLOADER_DFU_H

/* DFU object protocol commands */
#define SBL_DFU_MAGIC                              (0xBF0000BFU)
#define SBL_DFU_MSG_METADATA                       (0x01U)
#define SBL_DFU_MSG_SEGMENT                        (0x02U)
#define SBL_DFU_MSG_IMG_TRANSFER_DONE              (0x03U)
#define SBL_DFU_MSG_TRANSFER_COMPLETED             (0x04U)

#ifdef __cplusplus
extern "C"
{
#endif

/* Forward declaration to avoid circular includes */
typedef struct Bootloader_BootImageInfo_s Bootloader_BootImageInfo;

#include <drivers/bootloader/bootloader_dma.h>

/**
 * \brief Arguments to be passed to driver implementation callbacks when boot media is SOC memory
 */

typedef struct Bootloader_DFUSession_s
{
    uint32_t sessionActive;
    uint32_t sessionId;
    uint32_t transferCompleted;
    uint32_t currentImageId;
    uint32_t expectedSegmentsMask;
    uint32_t receivedSegmentsMask;
    uint32_t receivedImageMask;
} Bootloader_DFUSession;

typedef struct __attribute__((packed)) SblDfuHeader_s
{
	uint32_t magic;
	uint32_t msgType;
    uint32_t sessionId;
    uint32_t segmentId;
    uint32_t segmentSize;
	uint32_t imageId;
	uint32_t coreId;
	uint32_t loadAddr;
    uint32_t args;
} SblDfuHeader;

typedef enum Bootloader_DFUProcessingPhase_e
{
    BOOTLOADER_DFU_PHASE_DOWNLOAD = 0U,
    BOOTLOADER_DFU_PHASE_MANIFEST = 1U,
} Bootloader_DFUProcessingPhase;

typedef struct Bootloader_DFUArgs_s
{
    uint32_t curOffset;
    uint32_t appImageBaseAddr;
    uint32_t currentChunkSize;
    uint32_t enableDmaTransfer;
    BootloaderDma_UdmaArgs* bootloaderDmaUdmaArgs;
    uint32_t isDmaOpen;
    Bootloader_DFUSession session;
    uint8_t *metadataBuf;
    uint32_t metadataBufSize;
    uint32_t metadataOffset;
    SblDfuHeader currentHeader;
    uint32_t headerBytesReceived;
    uint32_t payloadBytesReceived;
    uint32_t processingPhase;
} Bootloader_DFUArgs;

/**
 * \brief Parse and load DFU multicore ELF images
 *
 * Unified DFU processing API that handles both download and manifest phases.
 * Called from USB DFU callbacks to process one logical DFU object.
 *
 * For download phase:
 * - METADATA objects are copied into metadataBuf
 * - SEGMENT objects are validated and can be written directly to load address
 *
 * For manifest phase:
 * - Uses state captured in Bootloader_DFUArgs to parse buffered metadata
 * - Finalizes image/session state for completed logical objects
 *
 * \param handle         Bootloader handle
 * \param bootImageInfo  Boot image info structure to populate
 *
 * \return SystemP_SUCCESS on success, error code on failure
 */
int32_t Bootloader_DFUParseAndLoadMultiCoreELF(Bootloader_Handle handle, Bootloader_BootImageInfo *bootImageInfo);

extern Bootloader_Fxns gBootloaderDFUFxns;

#ifdef __cplusplus
}
#endif

#endif  /* BOOTLOADER_DFU_H */