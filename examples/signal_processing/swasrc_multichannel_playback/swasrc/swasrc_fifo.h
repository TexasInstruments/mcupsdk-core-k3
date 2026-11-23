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
 * \file   swasrc_fifo.h
 *
 * \brief  Lock-free single-producer / single-consumer byte FIFO.
 *
 *         SWASRC uses two of them between the McASP callbacks and the
 *         processing task. The FIFO has no dependency on the sample rate
 *         converter and can be used on its own.
 *
 *         The producer only advances wrBytes, the consumer only advances
 *         rdBytes (free running counters, wrapping at 2^32), so no lock is
 *         needed. Payload copies run with interrupts enabled; only the index
 *         update is a short critical section, which is also a compiler barrier
 *         between the copy and the update.
 */

#ifndef SWASRC_FIFO_H_
#define SWASRC_FIFO_H_

/* ========================================================================== */
/*                               Include Files                                */
/* ========================================================================== */

#include <stdint.h>
#include <stdbool.h>
#include <kernel/dpl/HwiP.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ========================================================================== */
/*                             Macros & Typedefs                              */
/* ========================================================================== */

/** \brief FIFO object */
typedef struct
{
    uint8_t          *pBuf;         /**< Buffer, owned by the caller             */
    uint32_t          sizeBytes;    /**< Buffer size, a power of two             */
    volatile uint32_t wrBytes;      /**< Bytes written so far, producer only     */
    volatile uint32_t rdBytes;      /**< Bytes read so far, consumer only        */
} SwAsrcFifo_Obj;

/* ========================================================================== */
/*                           Function Declarations                            */
/* ========================================================================== */

/**
 * \brief  Sets up an empty FIFO on a caller provided buffer.
 *
 * \param  pFifo      FIFO object
 * \param  pBuf       Buffer
 * \param  sizeBytes  Buffer size, must be a power of two
 */
void SwAsrcFifo_init(SwAsrcFifo_Obj *pFifo, uint8_t *pBuf, uint32_t sizeBytes);

/**
 * \brief  Producer side: copies data into the FIFO, all or nothing.
 *
 * \param  pFifo  FIFO object
 * \param  pSrc   Data to write
 * \param  len    Number of bytes
 *
 * \return true if written, false if there was not enough room (nothing written)
 */
bool SwAsrcFifo_write(SwAsrcFifo_Obj *pFifo, const uint8_t *pSrc, uint32_t len);

/**
 * \brief  Consumer side: copies data out of the FIFO, all or nothing.
 *
 * \param  pFifo  FIFO object
 * \param  pDst   Destination
 * \param  len    Number of bytes
 *
 * \return true if read, false if there was not enough data (nothing read)
 */
bool SwAsrcFifo_read(SwAsrcFifo_Obj *pFifo, uint8_t *pDst, uint32_t len);

/* ========================================================================== */
/*                         Static Function Definitions                        */
/* ========================================================================== */

/**
 * \brief  Returns the number of bytes in the FIFO.
 *
 * \param  pFifo  FIFO object
 *
 * \return Bytes that can be read
 */
static inline uint32_t SwAsrcFifo_getFill(const SwAsrcFifo_Obj *pFifo)
{
    return pFifo->wrBytes - pFifo->rdBytes;
}

/**
 * \brief  Returns the free space in the FIFO.
 *
 * \param  pFifo  FIFO object
 *
 * \return Bytes that can be written
 */
static inline uint32_t SwAsrcFifo_getFree(const SwAsrcFifo_Obj *pFifo)
{
    return pFifo->sizeBytes - SwAsrcFifo_getFill(pFifo);
}

/**
 * \brief  Updates a read or write index with interrupts disabled, so the other
 *         side sees the new index only after the payload copy.
 *
 * \param  pIndex  rdBytes or wrBytes
 * \param  value   New value
 */
static inline void SwAsrcFifo_setIndex(volatile uint32_t *pIndex, uint32_t value)
{
    uintptr_t key = HwiP_disable();

    *pIndex = value;
    HwiP_restore(key);
}

/*
 * In-place access, for a side that always moves in the same power-of-two block
 * size. Its position is then always a multiple of the block size, so a block
 * never straddles the FIFO end. The caller checks SwAsrcFifo_getFill() /
 * SwAsrcFifo_getFree() first, works on the data in place, then calls
 * SwAsrcFifo_consume() / SwAsrcFifo_commit().
 */

/**
 * \brief  Returns the address of the next byte to read (in-place access).
 *
 * \param  pFifo  FIFO object
 *
 * \return Read address inside the FIFO buffer
 */
static inline uint8_t *SwAsrcFifo_getReadPtr(const SwAsrcFifo_Obj *pFifo)
{
    return &pFifo->pBuf[pFifo->rdBytes & (pFifo->sizeBytes - 1U)];
}

/**
 * \brief  Returns the address of the next byte to write (in-place access).
 *
 * \param  pFifo  FIFO object
 *
 * \return Write address inside the FIFO buffer
 */
static inline uint8_t *SwAsrcFifo_getWritePtr(const SwAsrcFifo_Obj *pFifo)
{
    return &pFifo->pBuf[pFifo->wrBytes & (pFifo->sizeBytes - 1U)];
}

/**
 * \brief  Releases bytes read in place (consumer side).
 *
 * \param  pFifo  FIFO object
 * \param  len    Number of bytes
 */
static inline void SwAsrcFifo_consume(SwAsrcFifo_Obj *pFifo, uint32_t len)
{
    SwAsrcFifo_setIndex(&pFifo->rdBytes, pFifo->rdBytes + len);
}

/**
 * \brief  Publishes bytes written in place (producer side).
 *
 * \param  pFifo  FIFO object
 * \param  len    Number of bytes
 */
static inline void SwAsrcFifo_commit(SwAsrcFifo_Obj *pFifo, uint32_t len)
{
    SwAsrcFifo_setIndex(&pFifo->wrBytes, pFifo->wrBytes + len);
}

#ifdef __cplusplus
}
#endif

#endif /* SWASRC_FIFO_H_ */
