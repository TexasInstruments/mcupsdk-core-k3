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
 *  \file bootloader_dfu.c
 *
 *  \brief Bootloader DFU Driver API source file.
 */

#include <drivers/bootloader.h>
#include <drivers/bootloader/bootloader_mcelf.h>
#include <drivers/bootloader/bootloader_priv.h>
#include <drivers/bootloader/soc/am275x/bootloader_soc.h>
#include <drivers/bootloader/bootloader_dfu.h>
#include <drivers/bootloader/bootloader_dma.h>
#include <drivers/hw_include/am275x/cslr_soc_defines.h>
#include <string.h>
#include <kernel/dpl/CacheP.h>
#include <drivers/utils/utils.h>

/* ========================================================================== */
/*                           Macros & Typedefs                                */
/* ========================================================================== */

#define BOOTLOADER_MCELF_PACKET_ID            (0xA5U)
#define BOOTLOADER_MCELF_FINAL_PACKET_ID      (0x5AU)

typedef struct
{
    uint32_t noteSegmentSz;
    /**< Size of the note segment */
    uint32_t noteSegmentOffset;
    /**< Offset of the note segment */
    Bootloader_ELFNote *noteSegmentPtr;
    /**< Pointer to store address of note segment */
    uint8_t *noteSegmentMapPtr;
    /**< Pointer to the map type note segment */
} Bootloader_NoteSegInfo;

typedef struct
{
    uint32_t certLength;
    uint32_t numSegments;
    uint8_t elfClass;
    Bootloader_ELFH32 *elfPtr32;
    Bootloader_ELFPH32 *elfPhdrPtr32;
    Bootloader_ELFH64 *elfPtr64;
    Bootloader_ELFPH64 *elfPhdrPtr64;
    Bootloader_NoteSegInfo *noteSegInfo;
} Bootloader_McelfMeta;

typedef struct
{
    Bootloader_McelfMeta *mcelfMetaInfo;
    Bootloader_NoteSegInfo *noteSegInfo;
    uint8_t *initCpuDone;
    Bootloader_DFUSession *session;
    bool isEncrypted;
} Bootloader_DFUSegmentContext;

typedef struct
{
    uint32_t segmentReadSize;
    uint32_t addr;
    uint32_t loadAddr;
} Bootloader_DFUSegmentInfo;

/* ========================================================================== */
/*                          Function Declarations                             */
/* ========================================================================== */

static int32_t DFU_imgOpen(void *args, Bootloader_Params *params);
static int32_t DFU_imgRead(void *dst, uint32_t len, void *args);
static uint32_t DFU_imgGetCurOffset(void *args);
static void DFU_imgSeek(uint32_t location, void *args);
static void DFU_imgClose(void *handle, void *args);

int32_t Bootloader_authCertificate(Bootloader_Config *config, Bootloader_McelfMeta *mcelfMetaInfo);
int32_t Bootloader_parseELFMeta(Bootloader_Handle handle, Bootloader_BootImageInfo *bootImageInfo, Bootloader_McelfMeta *mcelfMetaInfo);
int32_t Bootloader_authUpdate(uint32_t segAddr, uint32_t segSize, uint8_t final_pkt, uint64_t dst);
int32_t Bootloader_authFinish(void);

/* ========================================================================== */
/*                             Global Variables                               */
/* ========================================================================== */

Bootloader_Fxns gBootloaderDFUFxns = {
    .imgOpenFxn   = DFU_imgOpen,
    .imgReadFxn   = DFU_imgRead,
    .imgOffsetFxn = DFU_imgGetCurOffset,
    .imgSeekFxn   = DFU_imgSeek,
    .imgCloseFxn  = DFU_imgClose,
    .imgCustomFxn = NULL,
};

/* ========================================================================== */
/*                             Function Definitions                           */
/* ========================================================================== */

static int32_t DFU_imgOpen(void *args, Bootloader_Params *params)
{
    Bootloader_DFUArgs *dfuArgs = (Bootloader_DFUArgs *)args;
    if(params != 0 && params->bufIoTempBuf != NULL)
    {
        dfuArgs->metadataBuf = params->bufIoTempBuf;
        dfuArgs->metadataBufSize = params->bufIoTempBufSize;
    }
    dfuArgs->curOffset = 0U;
    return SystemP_SUCCESS;
}

static int32_t DFU_imgRead(void *dst, uint32_t len, void *args)
{
    Bootloader_DFUArgs *dfuArgs = (Bootloader_DFUArgs *)args;

    if((dfuArgs->enableDmaTransfer == TRUE) && (dfuArgs->isDmaOpen == TRUE))
    {
        Bootloader_dmaCopy((BootloaderDma_UdmaArgs*) dfuArgs->bootloaderDmaUdmaArgs, dst, (void *)(dfuArgs->appImageBaseAddr + dfuArgs->curOffset), len);
    }
    else
    {
        Utils_memcpyWord((void *)(dfuArgs->appImageBaseAddr + dfuArgs->curOffset), dst, len);
        CacheP_wbInv(dst, len, CacheP_TYPE_ALL);
    }
    dfuArgs->curOffset += len;
    return SystemP_SUCCESS;
}

static uint32_t DFU_imgGetCurOffset(void *args)
{
    Bootloader_DFUArgs *dfuArgs = (Bootloader_DFUArgs *)args;
    return dfuArgs->curOffset;
}

static void DFU_imgSeek(uint32_t location, void *args)
{
    Bootloader_DFUArgs *dfuArgs = (Bootloader_DFUArgs *)args;
    dfuArgs->curOffset = location;
    return;
}

static void DFU_imgClose(void *handle, void *args)
{
    return;
}

static void Bootloader_DFUResetCurrentObject(Bootloader_DFUArgs *dfuArgs, uint32_t resetMetadata)
{
    if(dfuArgs != NULL)
    {
        (void)memset(&dfuArgs->currentHeader, 0, sizeof(dfuArgs->currentHeader));
        dfuArgs->headerBytesReceived = 0U;
        dfuArgs->payloadBytesReceived = 0U;
        dfuArgs->currentChunkSize = 0U;

        if(resetMetadata != 0U)
        {
            dfuArgs->metadataOffset = 0U;
        }
    }
}

static int32_t Bootloader_DFUGetSegmentInfo(
    Bootloader_Handle handle,
    Bootloader_BootImageInfo *bootImageInfo,
    Bootloader_DFUSegmentContext const *context,
    SblDfuHeader const *hdr,
    Bootloader_DFUSegmentInfo *segmentInfo)
{
    int32_t status = SystemP_SUCCESS;
    Bootloader_McelfMeta *mcelfMetaInfo = NULL;
    Bootloader_NoteSegInfo *noteSegInfo = NULL;
    uint8_t *initCpuDone = NULL;
    Bootloader_DFUSession *session = NULL;
    bool isEncrypted = false;
    uint32_t *segmentReadSize = NULL;
    uint32_t *addr = NULL;
    uint32_t *loadAddr = NULL;
    uint32_t segmentId = 0U;
    uint32_t rsSizeForDecryp = 0U;
    uint32_t cslCoreId = 0U;
    uint32_t mcelfCoreId = 0U;
    uint32_t programHeaderCount = 0U;
    Bootloader_resMemSections *resMem = NULL;
    uint32_t resSectionCnt = 0U;
    uint32_t start = 0U;
    uint32_t end = 0U;
    uint32_t segmentEnd = 0U;

    if((context == NULL) || (context->mcelfMetaInfo == NULL) ||
       (context->noteSegInfo == NULL) || (context->initCpuDone == NULL) ||
       (context->session == NULL) || (hdr == NULL) || (segmentInfo == NULL))
    {
        status = SystemP_FAILURE;
    }
    else
    {
        mcelfMetaInfo = context->mcelfMetaInfo;
        noteSegInfo = context->noteSegInfo;
        initCpuDone = context->initCpuDone;
        session = context->session;
        isEncrypted = context->isEncrypted;
        segmentReadSize = &segmentInfo->segmentReadSize;
        addr = &segmentInfo->addr;
        loadAddr = &segmentInfo->loadAddr;
        segmentId = hdr->segmentId;

        if(session->sessionActive == 0U)
        {
            status = SystemP_FAILURE;
        }
        else if(hdr->sessionId != session->sessionId)
        {
            status = SystemP_FAILURE;
        }
        else if(hdr->imageId != session->currentImageId)
        {
            status = SystemP_FAILURE;
        }
        else if(hdr->segmentId >= mcelfMetaInfo->numSegments)
        {
            status = SystemP_FAILURE;
        }
        else if((session->expectedSegmentsMask & (1U << segmentId)) == 0U)
        {
            status = SystemP_FAILURE;
        }
        else if((session->receivedSegmentsMask & (1U << segmentId)) != 0U)
        {
            status = SystemP_FAILURE;
        }
        else
        {
            if(mcelfMetaInfo->elfClass == ELFCLASS_32)
            {
                programHeaderCount = mcelfMetaInfo->elfPtr32->ePhnum;
                *segmentReadSize = mcelfMetaInfo->elfPhdrPtr32[segmentId].filesz;

                if(segmentId == (programHeaderCount - 1U))
                {
                    rsSizeForDecryp = isEncrypted ? 32U : 0U;
                    *segmentReadSize += rsSizeForDecryp;
                }

                if((hdr->segmentSize != *segmentReadSize) ||
                   (hdr->loadAddr != mcelfMetaInfo->elfPhdrPtr32[segmentId].vaddr))
                {
                    status = SystemP_FAILURE;
                }
            }
            if(mcelfMetaInfo->elfClass == ELFCLASS_64)
            {
                programHeaderCount = mcelfMetaInfo->elfPtr64->ePhnum;
                *segmentReadSize = mcelfMetaInfo->elfPhdrPtr64[segmentId].filesz;

                if(segmentId == (programHeaderCount - 1U))
                {
                    rsSizeForDecryp = isEncrypted ? 32U : 0U;
                    *segmentReadSize += rsSizeForDecryp;
                }

                if((hdr->segmentSize != *segmentReadSize) ||
                   (hdr->loadAddr != (uint32_t)mcelfMetaInfo->elfPhdrPtr64[segmentId].vaddr))
                {
                    status = SystemP_FAILURE;
                }
            }
        }
    }

    if(status == SystemP_SUCCESS)
    {
        if((noteSegInfo == NULL) ||
           (noteSegInfo->noteSegmentMapPtr == NULL) ||
           (segmentId == 0U) ||
           (segmentId >= programHeaderCount))
        {
            status = SystemP_FAILURE;
        }
        else
        {
            mcelfCoreId = *(noteSegInfo->noteSegmentMapPtr + (segmentId - 1U));
            if(hdr->coreId != mcelfCoreId)
            {
                status = SystemP_FAILURE;
            }
            else
            {
                cslCoreId = Bootloader_socElfToCslCoreId(mcelfCoreId);

                if(cslCoreId >= CSL_CORE_ID_MAX)
                {
                    status = SystemP_FAILURE;
                }
                else if(initCpuDone[cslCoreId] == 0U)
                {
                    status = Bootloader_initCpu(handle, &bootImageInfo->cpuInfo[cslCoreId]);
                    initCpuDone[cslCoreId] = 1U;
                }
            }
        }
    }

    if(status == SystemP_SUCCESS)
    {
        if(mcelfMetaInfo->elfClass == ELFCLASS_32)
        {
            if((mcelfMetaInfo->elfPhdrPtr32[segmentId].filesz != 0U) &&
               (mcelfMetaInfo->elfPhdrPtr32[segmentId].type == PT_LOAD))
            {
                *addr = Bootloader_socTranslateSectionAddr(cslCoreId, mcelfMetaInfo->elfPhdrPtr32[segmentId].vaddr);
                *loadAddr = *addr;

                segmentEnd = *addr + *segmentReadSize - 1U;
                resMem = Bootloader_socGetSBLMem();
                for(resSectionCnt = 0U; resSectionCnt < resMem->numSections; resSectionCnt++)
                {
                    start = resMem->memSection[resSectionCnt].memStart;
                    end = resMem->memSection[resSectionCnt].memEnd;
                    if((*addr < end) && (segmentEnd >= start))
                    {
                        status = SystemP_FAILURE;
                        DebugP_log("Application image range (0x%08X-0x%08X) overlaps SBL reserved memory!!\r\n", *addr, segmentEnd);
                        break;
                    }
                }

                if((status == SystemP_SUCCESS) && (cslCoreId == CSL_CORE_ID_WKUP_R5FSS0_0))
                {
                    *loadAddr = mcelfMetaInfo->elfPhdrPtr32[segmentId].paddr;
                }
            }
            else
            {
                status = SystemP_FAILURE;
            }
        }
        else if(mcelfMetaInfo->elfClass == ELFCLASS_64)
        {
            if((mcelfMetaInfo->elfPhdrPtr64[segmentId].filesz != 0U) &&
               (mcelfMetaInfo->elfPhdrPtr64[segmentId].type == PT_LOAD))
            {
                *addr = Bootloader_socTranslateSectionAddr(cslCoreId, (uint32_t)mcelfMetaInfo->elfPhdrPtr64[segmentId].vaddr);
                *loadAddr = *addr;

                if((*segmentReadSize != 0U) &&
                   (*segmentReadSize > ((uint32_t)-1U) - *addr))
                {
                    status = SystemP_FAILURE;
                }

                if(status == SystemP_SUCCESS)
                {
                    segmentEnd = *addr + *segmentReadSize - 1U;
                    resMem = Bootloader_socGetSBLMem();
                    for(resSectionCnt = 0U; resSectionCnt < resMem->numSections; resSectionCnt++)
                    {
                        start = resMem->memSection[resSectionCnt].memStart;
                        end = resMem->memSection[resSectionCnt].memEnd;
                        if((*addr < end) && (segmentEnd >= start))
                        {
                            status = SystemP_FAILURE;
                            DebugP_log("Application image range (0x%08X-0x%08X) overlaps SBL reserved memory!!\r\n", *addr, segmentEnd);
                            break;
                        }
                    }
                }

                if((status == SystemP_SUCCESS) && (cslCoreId == CSL_CORE_ID_WKUP_R5FSS0_0))
                {
                    *loadAddr = mcelfMetaInfo->elfPhdrPtr64[segmentId].paddr;
                }
            }
            else
            {
                status = SystemP_FAILURE;
            }
        }
    }

    return status;
}

int32_t Bootloader_DFUParseAndLoadMultiCoreELF(Bootloader_Handle handle, Bootloader_BootImageInfo *bootImageInfo)
{
    int32_t status = SystemP_SUCCESS;
    uint8_t isFinalPkt;
    uint32_t programHeaderCount = 0U;
    static uint32_t certLen = 0U;
    static bool isEncrypted = false;


    static Bootloader_ELFPH32 *elfPhdrPtr32 = NULL;
    static Bootloader_ELFPH64 *elfPhdrPtr64 = NULL;

    static Bootloader_NoteSegInfo noteSegInfo =
    {
        .noteSegmentSz = 0U,
        .noteSegmentOffset = 0U,
        .noteSegmentPtr = NULL,
        .noteSegmentMapPtr = NULL,
    };

    static Bootloader_McelfMeta mcelfMetaInfo=
    {
        .certLength = 0U,
        .elfClass = ELFCLASS_32,
        .numSegments = 0U,
        .elfPtr32 = NULL,
        .elfPtr64 = NULL,
        .elfPhdrPtr32 = NULL,
        .elfPhdrPtr64 = NULL,
        .noteSegInfo = &noteSegInfo,
    };

    /* Array to check if core is initialized */
    static uint8_t initCpuDone[CSL_CORE_ID_MAX] = {0U};

    SblDfuHeader *hdr = NULL;
    Bootloader_DFUArgs *dfuArgs = NULL;
    Bootloader_DFUSession *session = NULL;
    uint32_t chunkSize = 0U;
    uint32_t copy_len = 0U;
    uint32_t remaining = 0U;
    uint32_t i = 0U;
    uint32_t expectedMask = 0U;
    uint32_t segmentReadSize = 0U;
    uint32_t addr = 0U;
    uint32_t loadAddr = 0U;
    uint32_t destination;

    Bootloader_Config *config = (Bootloader_Config *)handle;

    if(config == NULL)
    {
        status = SystemP_FAILURE;
    }
    else
    {
        if((config->fxns == NULL) || (config->fxns->imgReadFxn == NULL) || (config->fxns->imgSeekFxn == NULL))
        {
            status = SystemP_FAILURE;
        }
        else
        {
            dfuArgs = (Bootloader_DFUArgs *)config->args;
            session = &dfuArgs->session;
            chunkSize = dfuArgs->currentChunkSize;
            config->fxns->imgSeekFxn(0U, config->args);
        }
    }

    if((status == SystemP_SUCCESS) && ((config->fxns == NULL) || (config->fxns->imgReadFxn == NULL) || (config->fxns->imgSeekFxn == NULL)))
    {
        status = SystemP_FAILURE;
    }

    if((status == SystemP_SUCCESS) && (dfuArgs->processingPhase == BOOTLOADER_DFU_PHASE_DOWNLOAD))
    {
        remaining = chunkSize;

        /* Check the header prefix to identify each DFU Object */
        if(dfuArgs->headerBytesReceived < sizeof(SblDfuHeader))
        {
            copy_len = sizeof(SblDfuHeader) - dfuArgs->headerBytesReceived;
            if(copy_len > remaining)
            {
                copy_len = remaining;
            }

            /* Copy the DFU Object Header */
            config->fxns->imgReadFxn(((uint8_t *)&dfuArgs->currentHeader) + dfuArgs->headerBytesReceived, copy_len, config->args);
            dfuArgs->headerBytesReceived += copy_len;
            remaining -= copy_len;

            if(dfuArgs->headerBytesReceived == sizeof(SblDfuHeader))
            {
                if(dfuArgs->currentHeader.magic != SBL_DFU_MAGIC)
                {
                    status = SystemP_FAILURE;
                }
                else if(dfuArgs->currentHeader.msgType == SBL_DFU_MSG_METADATA)
                {
                    dfuArgs->metadataOffset = 0U;
                }
            }
        }

        if((status == SystemP_SUCCESS) && (dfuArgs->headerBytesReceived == sizeof(SblDfuHeader)))
        {
            hdr = &dfuArgs->currentHeader;

            if((dfuArgs->payloadBytesReceived + remaining) > hdr->segmentSize)
            {
                status = SystemP_FAILURE;
            }
            else
            {
                switch(hdr->msgType)
                {
                    case SBL_DFU_MSG_METADATA:
                    {
                        if((dfuArgs->metadataOffset > dfuArgs->metadataBufSize) ||
                           (remaining > (dfuArgs->metadataBufSize - dfuArgs->metadataOffset)))
                        {
                            status = SystemP_FAILURE;
                        }
                        else
                        {
                            config->fxns->imgReadFxn((dfuArgs->metadataBuf + dfuArgs->metadataOffset), remaining, config->args);
                            dfuArgs->metadataOffset += remaining;
                            dfuArgs->payloadBytesReceived += remaining;
                        }
                        break;
                    }

                    case SBL_DFU_MSG_SEGMENT:
                    {
                        Bootloader_DFUSegmentContext segmentContext =
                        {
                            .mcelfMetaInfo = &mcelfMetaInfo,
                            .noteSegInfo = &noteSegInfo,
                            .initCpuDone = initCpuDone,
                            .session = session,
                            .isEncrypted = isEncrypted,
                        };
                        Bootloader_DFUSegmentInfo segmentInfo = {0U};

                        status = Bootloader_DFUGetSegmentInfo(
                            handle,
                            bootImageInfo,
                            &segmentContext,
                            hdr,
                            &segmentInfo);

                        segmentReadSize = segmentInfo.segmentReadSize;
                        addr = segmentInfo.addr;
                        loadAddr = segmentInfo.loadAddr;

                        if(status == SystemP_SUCCESS)
                        {
                            if((dfuArgs->payloadBytesReceived > segmentReadSize) ||
                               (remaining > (segmentReadSize - dfuArgs->payloadBytesReceived)))
                            {
                                status = SystemP_FAILURE;
                            }
                            else
                            {
                                destination = loadAddr + dfuArgs->payloadBytesReceived;
                                config->fxns->imgReadFxn((void *)(uintptr_t)destination, remaining, config->args);
                                dfuArgs->payloadBytesReceived += remaining;
                            }
                        }
                        break;
                    }
                    case SBL_DFU_MSG_IMG_TRANSFER_DONE:
                    case SBL_DFU_MSG_TRANSFER_COMPLETED:
                    {
                        if(remaining != 0U)
                        {
                            status = SystemP_FAILURE;
                        }
                        break;
                    }

                    default:
                    {
                        status = SystemP_FAILURE;
                        break;
                    }
                }
            }
        }
    }

    /* Manifest state is reached, when one logical object is finished receiving like META, SEGMENT, IMG TRANSFER, COMPLETE TRANSFER */
    if((status == SystemP_SUCCESS) && (dfuArgs->processingPhase == BOOTLOADER_DFU_PHASE_MANIFEST))
    {
        if(dfuArgs->headerBytesReceived != sizeof(SblDfuHeader))
        {
            status = SystemP_FAILURE;
        }
        else
        {
            hdr = &dfuArgs->currentHeader;

            if(dfuArgs->payloadBytesReceived != hdr->segmentSize)
            {
                status = SystemP_FAILURE;
            }
        }
    }

    if((status == SystemP_SUCCESS) && (dfuArgs->processingPhase == BOOTLOADER_DFU_PHASE_MANIFEST))
    {
        switch(hdr->msgType)
        {
            case SBL_DFU_MSG_METADATA:
            {
                if(dfuArgs->metadataOffset != hdr->segmentSize)
                {
                    status = SystemP_FAILURE;
                }

                if(status == SystemP_SUCCESS)
                {
                    session->sessionId = hdr->sessionId;
                    session->expectedSegmentsMask = 0U;
                    session->receivedSegmentsMask = 0U;
                }

                if((status == SystemP_SUCCESS) && (hdr->imageId >= 32U))
                {
                    status = SystemP_FAILURE;
                }

                if((status == SystemP_SUCCESS) && ((session->receivedImageMask & (1U << hdr->imageId)) != 0U))
                {
                    status = SystemP_FAILURE;
                }

                if(status == SystemP_SUCCESS)
                {
                    session->sessionActive = 1U;
                    session->currentImageId = hdr->imageId;
                    session->receivedSegmentsMask = 0U;

                    CacheP_wb((void *)(dfuArgs->metadataBuf), dfuArgs->metadataBufSize, CacheP_TYPE_ALL);
                }

                if(Bootloader_socIsAuthRequired() == (uint32_t)1U)
                {
                    dfuArgs->appImageBaseAddr = (uint32_t)dfuArgs->metadataBuf;
                    dfuArgs->curOffset = 0U;

                    status = Bootloader_authCertificate(config, &mcelfMetaInfo);
                    certLen = mcelfMetaInfo.certLength;

                    if(status == SystemP_SUCCESS)
                    {
                        status = Bootloader_parseELFMeta(handle, bootImageInfo, &mcelfMetaInfo);
                    }

                    if(status == SystemP_SUCCESS)
                    {
                        /* Determine once whether image is encrypted */
                        uint32_t certStartAddr = (uint32_t)(dfuArgs->metadataBuf);

                        isEncrypted = Bootloader_mcelfIsEncrypted(certStartAddr, certLen);

                        if(mcelfMetaInfo.elfClass == ELFCLASS_32)
                        {
                            elfPhdrPtr32 = mcelfMetaInfo.elfPhdrPtr32;
                        }
                        else if(mcelfMetaInfo.elfClass == ELFCLASS_64)
                        {
                            elfPhdrPtr64 = mcelfMetaInfo.elfPhdrPtr64;
                        }
                    }
                }
                else
                {
                    dfuArgs->appImageBaseAddr = (uint32_t)dfuArgs->metadataBuf;
                    dfuArgs->curOffset = 0U;

                    status = Bootloader_parseELFMeta(handle, bootImageInfo, &mcelfMetaInfo);

                    if(status == SystemP_SUCCESS)
                    {
                        isEncrypted = false;

                        if(mcelfMetaInfo.elfClass == ELFCLASS_32)
                        {
                            elfPhdrPtr32 = mcelfMetaInfo.elfPhdrPtr32;
                        }
                        else if(mcelfMetaInfo.elfClass == ELFCLASS_64)
                        {
                            elfPhdrPtr64 = mcelfMetaInfo.elfPhdrPtr64;
                        }
                    }
                }

                if(status == SystemP_SUCCESS)
                {
                    if(mcelfMetaInfo.numSegments > 32U)
                    {
                        status = SystemP_FAILURE;
                    }

                    if(status == SystemP_SUCCESS)
                    {
                        for(i = 0U; i < mcelfMetaInfo.numSegments; i++)
                        {
                            if(mcelfMetaInfo.elfClass == ELFCLASS_32)
                            {
                                if((elfPhdrPtr32[i].type == PT_LOAD) &&
                                   (elfPhdrPtr32[i].filesz != 0U))
                                {
                                    session->expectedSegmentsMask |= (1U << i);
                                }
                            }
                            else if(mcelfMetaInfo.elfClass == ELFCLASS_64)
                            {
                                if((elfPhdrPtr64[i].type == PT_LOAD) &&
                                   (elfPhdrPtr64[i].filesz != 0U))
                                {
                                    session->expectedSegmentsMask |= (1U << i);
                                }
                            }
                        }
                    }
                }
                break;
            }

            case SBL_DFU_MSG_SEGMENT:
            {
                Bootloader_DFUSegmentContext segmentContext =
                {
                    .mcelfMetaInfo = &mcelfMetaInfo,
                    .noteSegInfo = &noteSegInfo,
                    .initCpuDone = initCpuDone,
                    .session = session,
                    .isEncrypted = isEncrypted,
                };
                Bootloader_DFUSegmentInfo segmentInfo = {0U};

                status = Bootloader_DFUGetSegmentInfo(
                    handle,
                    bootImageInfo,
                    &segmentContext,
                    hdr,
                    &segmentInfo);

                segmentReadSize = segmentInfo.segmentReadSize;
                addr = segmentInfo.addr;
                loadAddr = segmentInfo.loadAddr;

                if(status == SystemP_SUCCESS)
                {
                    if(Bootloader_socIsAuthRequired() == (uint32_t)1U)
                    {
                        isFinalPkt = BOOTLOADER_MCELF_PACKET_ID;
                        programHeaderCount = 0U;

                        if(mcelfMetaInfo.elfClass == ELFCLASS_32)
                        {
                            programHeaderCount = mcelfMetaInfo.elfPtr32->ePhnum;
                        }
                        else
                        {
                            programHeaderCount = mcelfMetaInfo.elfPtr64->ePhnum;
                        }

                        if((programHeaderCount != 0U) &&
                           (hdr->segmentId == (programHeaderCount - 1U)))
                        {
                            isFinalPkt = BOOTLOADER_MCELF_FINAL_PACKET_ID;
                        }

                        status = Bootloader_authUpdate(addr, segmentReadSize, isFinalPkt, (uint64_t)addr);
                    }
                }

                if(status == SystemP_SUCCESS)
                {
                    if(mcelfMetaInfo.elfClass == ELFCLASS_32)
                    {
                        ((Bootloader_Config *)handle)->bootImageSize += elfPhdrPtr32[hdr->segmentId].filesz;
                    }
                    else if(mcelfMetaInfo.elfClass == ELFCLASS_64)
                    {
                        ((Bootloader_Config *)handle)->bootImageSize += elfPhdrPtr64[hdr->segmentId].filesz;
                    }
                    session->receivedSegmentsMask |= (1U << hdr->segmentId);
                }
                break;
            }

            case SBL_DFU_MSG_IMG_TRANSFER_DONE:
            {
                if(session->sessionActive == 0U)
                {
                    status = SystemP_FAILURE;
                }

                if((status == SystemP_SUCCESS) && (hdr->sessionId != session->sessionId))
                {
                    status = SystemP_FAILURE;
                }

                if((status == SystemP_SUCCESS) &&
                   (hdr->imageId != session->currentImageId))
                {
                    status = SystemP_FAILURE;
                }

                if(status == SystemP_SUCCESS)
                {
                    expectedMask = session->expectedSegmentsMask;

                    /* Not all segments of current image received */
                    if(session->receivedSegmentsMask != expectedMask)
                    {
                        status = SystemP_FAILURE;
                    }
                }

                if(status == SystemP_SUCCESS)
                {
                    if(Bootloader_socIsAuthRequired() == (uint32_t)1U)
                    {
                        status = Bootloader_authFinish();
                    }

                    /* Reset the session variables across each objects */
                    if(status == SystemP_SUCCESS)
                    {
                        session->sessionActive = 0;
                        session->receivedImageMask |= (1U << hdr->imageId);
                        session->currentImageId = 0U;
                        session->expectedSegmentsMask = 0U;
                        session->receivedSegmentsMask = 0U;

                        certLen = 0U;
                        isEncrypted = false;

                        elfPhdrPtr32 = NULL;
                        elfPhdrPtr64 = NULL;

                        noteSegInfo = (Bootloader_NoteSegInfo)
                        {
                            .noteSegmentSz = 0U,
                            .noteSegmentOffset = 0U,
                            .noteSegmentPtr = NULL,
                            .noteSegmentMapPtr = NULL,
                        };

                        mcelfMetaInfo = (Bootloader_McelfMeta)
                        {
                            .certLength = 0U,
                            .elfClass = ELFCLASS_32,
                            .numSegments = 0U,
                            .elfPtr32 = NULL,
                            .elfPtr64 = NULL,
                            .elfPhdrPtr32 = NULL,
                            .elfPhdrPtr64 = NULL,
                            .noteSegInfo = &noteSegInfo,
                        };
                    }
                }
                break;
            }

            case SBL_DFU_MSG_TRANSFER_COMPLETED:
            {
                uint32_t expectedImageMask = 0U;

                if(hdr->sessionId != session->sessionId)
                {
                    status = SystemP_FAILURE;
                }
                else if(hdr->args > 32U)
                {
                    status = SystemP_FAILURE;
                }
                else
                {
                    expectedImageMask = (hdr->args == 32U) ? 0xFFFFFFFFU : ((1U << hdr->args) - 1U);

                    if(session->receivedImageMask != expectedImageMask)
                    {
                        status = SystemP_FAILURE;
                    }
                }

                if(status == SystemP_SUCCESS)
                {
                    /* All images received, do nothing */
                    session->sessionActive = 0U;
                    session->sessionId = 0U;
                    session->transferCompleted = 1U;
                    session->receivedImageMask = 0U;
                }
                break;
            }

            default:
            {
                status = SystemP_FAILURE;
                break;
            }
        }
    }

    if((dfuArgs != NULL) && (dfuArgs->processingPhase == BOOTLOADER_DFU_PHASE_MANIFEST))
    {
        Bootloader_DFUResetCurrentObject(dfuArgs, 0U);
    }

    if(dfuArgs != NULL)
    {
        if((config != NULL) && (config->fxns != NULL) && (config->fxns->imgSeekFxn != NULL))
        {
            config->fxns->imgSeekFxn(0U, config->args);
        }
        else
        {
            dfuArgs->curOffset = 0U;
        }

        if(status != SystemP_SUCCESS)
        {
            Bootloader_DFUResetCurrentObject(dfuArgs, (hdr != NULL && hdr->msgType == SBL_DFU_MSG_METADATA) ? 1U : 0U);
        }
    }
    return status;

}
