/*
 *  Copyright (C) 2023-2026 Texas Instruments Incorporated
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
 *  \file v1/mcasp_priv.h
 *
 *  \brief MCASP Driver internal file.
 */

#ifndef MCASP_PRIV_H_
#define MCASP_PRIV_H_

/* ========================================================================== */
/*                             Include Files                                  */
/* ========================================================================== */

#include <drivers/mcasp.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ========================================================================== */
/*                             Macro Definitions                              */
/* ========================================================================== */

#define MCASP_TXN_COUNT_OVERRIDE            (0xA5U)
#define MCASP_INVALID_TXN_IDX               (0xDEADBEEFU)

/*
 * Derive the DMA word byte count from XMASK/RMASK.
 * bit=1 in the mask means data bit; popcount gives significant bits.
 * Returns 0 if the mask is 0 (invalid); callers must treat 0 as an error.
 */
static inline uint32_t MCASP_getWordByteCountFromMask(uint32_t mask)
{
    uint32_t wordBits = 0U;
    uint32_t m = mask;
    while (m != 0U)
    {
        wordBits += m & 1U;
        m >>= 1U;
    }
    return (wordBits + 7U) / 8U;
}

/*
 * Per-direction DMA word byte count for an instance. Unpacked instances
 * always move full 32-bit words; packed instances derive it from XMASK/RMASK.
 */
static inline uint32_t MCASP_getTxWordByteCount(const MCASP_Attrs *attrs)
{
    return (0U != attrs->isPackedData) ? MCASP_getWordByteCountFromMask(attrs->hwCfg.tx.mask) : 4U;
}

static inline uint32_t MCASP_getRxWordByteCount(const MCASP_Attrs *attrs)
{
    return (0U != attrs->isPackedData) ? MCASP_getWordByteCountFromMask(attrs->hwCfg.rx.mask) : 4U;
}

/* ========================================================================== */
/*                          Function Declarations */
/* ========================================================================== */

/**
 * \brief   Function for doing the DMA configuration
 *
 * \param config pointer to #MCASP_Config structure of instance being opened.
 * \param dmaChCfg pointer to #MCASP_DmaChConfig structure of DMA channel configuration
 *
 */
int32_t MCASP_openDma(MCASP_Config *config, MCASP_DmaChConfig *dmaChCfg);

/**
 * \brief   Function for releasing the DMA channels being used
 *
 * \param config pointer to #MCASP_Config structure of instance being closed.
 * \param dmaChCfg pointer to #MCASP_DmaChConfig structure of DMA channel configuration
 *
 */
void MCASP_closeDma(MCASP_Config *config, MCASP_DmaChConfig *dmaChCfg);

/**
 * \brief   Function for enabling the dma transfer for transmission
 *
 * \param config pointer to #MCASP_Config.
 *
 */
int32_t MCASP_enableDmaTx(MCASP_Config *config);

/**
 * \brief   Function for enabling the dma transfer for reception
 *
 * \param config pointer to #MCASP_Config.
 *
 */
int32_t MCASP_enableDmaRx(MCASP_Config *config);

/**
 * \brief   Function for disabling the dma transfer for transmission
 *
 * \param config pointer to #MCASP_Config.
 *
 */
void MCASP_disableDmaTx(MCASP_Config *config);

/**
 * \brief   Function for disabling the dma transfer for reception
 *
 * \param config pointer to #MCASP_Config.
 *
 */
void MCASP_disableDmaRx(MCASP_Config *config);

/**
 * \brief   Function for preparing the DMA transfer
 *
 * \param config pointer to #MCASP_Config.
 * \param byteCnt number of bytes to be transferred
 * \param isTx 0 for reception and 1 for transmission
 *
 */
int32_t MCASP_prepareDmaIcnts(MCASP_Handle handle, uint64_t byteCnt, uint8_t isTx);

/**
 * \brief   Read UDMA channel statistics to determine DMA progress within
 *          the currently-executing TX TR slot.
 *
 * \param config                pointer to #MCASP_Config.
 * \param pProcessedBytes [OUT] bytes from TRs (user and loopjob) that completed
 *                              since the last ISR chDecStats but not yet
 *                              acknowledged by the ISR.
 * \param pInFlightBytes        [OUT] bytes DMA has already read from source
 *                              memory in the current active TR (started but
 *                              not yet completed).
 * \param pPacketCnt            [OUT] number of TRs completed since the last
 *                              ISR chDecStats call but not yet acknowledged.
 */
void MCASP_getTxDmaProgress(MCASP_Config *config,
                            uint32_t *pProcessedBytes,
                            uint32_t *pInFlightBytes,
                            uint32_t *pPacketCnt);

#ifdef __cplusplus
}
#endif

#endif /* #ifndef MCASP_PRIV_H_ */

/** @} */
