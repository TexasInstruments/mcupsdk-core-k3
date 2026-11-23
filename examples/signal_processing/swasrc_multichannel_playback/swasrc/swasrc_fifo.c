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

/**
 * \file   swasrc_fifo.c
 *
 * \brief  Lock-free single-producer / single-consumer byte FIFO, see swasrc_fifo.h.
 */

/* ========================================================================== */
/*                               Include Files                                */
/* ========================================================================== */

#include <string.h>
#include "swasrc_fifo.h"

/* ========================================================================== */
/*                            Function Definitions                            */
/* ========================================================================== */

/**
 * \brief  Sets up an empty FIFO. See swasrc_fifo.h.
 */
void SwAsrcFifo_init(SwAsrcFifo_Obj *pFifo, uint8_t *pBuf, uint32_t sizeBytes)
{
    pFifo->pBuf      = pBuf;
    pFifo->sizeBytes = sizeBytes;
    pFifo->wrBytes   = 0U;
    pFifo->rdBytes   = 0U;
}

/**
 * \brief  Producer side: copies data into the FIFO in up to two parts (before
 *         and after the buffer end), then publishes the new write index.
 *         See swasrc_fifo.h.
 */
bool SwAsrcFifo_write(SwAsrcFifo_Obj *pFifo, const uint8_t *pSrc, uint32_t len)
{
    uint32_t wr = pFifo->wrBytes;
    uint32_t idx, first;

    if (len > (pFifo->sizeBytes - (wr - pFifo->rdBytes)))
    {
        return false;
    }

    idx   = wr & (pFifo->sizeBytes - 1U);
    first = pFifo->sizeBytes - idx;
    if (first > len)
    {
        first = len;
    }
    memcpy(&pFifo->pBuf[idx], pSrc, first);
    if (len > first)
    {
        memcpy(pFifo->pBuf, pSrc + first, len - first);
    }

    SwAsrcFifo_setIndex(&pFifo->wrBytes, wr + len);
    return true;
}

/**
 * \brief  Consumer side: copies data out of the FIFO in up to two parts (before
 *         and after the buffer end), then publishes the new read index.
 *         See swasrc_fifo.h.
 */
bool SwAsrcFifo_read(SwAsrcFifo_Obj *pFifo, uint8_t *pDst, uint32_t len)
{
    uint32_t rd = pFifo->rdBytes;
    uint32_t idx, first;

    if (len > (pFifo->wrBytes - rd))
    {
        return false;
    }

    idx   = rd & (pFifo->sizeBytes - 1U);
    first = pFifo->sizeBytes - idx;
    if (first > len)
    {
        first = len;
    }
    memcpy(pDst, &pFifo->pBuf[idx], first);
    if (len > first)
    {
        memcpy(pDst + first, pFifo->pBuf, len - first);
    }

    SwAsrcFifo_setIndex(&pFifo->rdBytes, rd + len);
    return true;
}
