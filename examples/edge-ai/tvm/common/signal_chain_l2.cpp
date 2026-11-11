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

#include <string.h>
#include <c7x.h>
#include <c7x_scalable.h>
#include <kernel/dpl/DebugP.h>
#include "signal_chain_l2.hpp"

static uint8_t g_signal_chain_l2[SIGNAL_CHAIN_L2_BYTES]
    __attribute__((section(".bss:signal_chain_l2"), aligned(128)));

/* Copy with streaming engine 0: reads DDR in long bursts, much faster than
 * memcpy from non-cacheable memory. Whole vectors through the SE, the tail
 * (less than one vector) with memcpy. dst must be vector aligned (the L2
 * buffer and the arena buffers are 128-byte aligned). Runs between graph
 * executions, when no kernel has SE0 open. */
static void signal_chain_l2_copy(void *dst, const void *src, uint32_t bytes)
{
    typedef c7x::uint_vec vec;
    uint32_t num_vecs = bytes / (uint32_t)sizeof(vec);
    uint32_t vec_bytes = num_vecs * (uint32_t)sizeof(vec);

    if (num_vecs > 0u)
    {
        __SE_TEMPLATE_v1 seParams = __gen_SE_TEMPLATE_v1();
        vec *out = (vec *)dst;

        seParams.ELETYPE = c7x::se_eletype<vec>::value;
        seParams.VECLEN  = c7x::se_veclen<vec>::value;
        seParams.DIMFMT  = __SE_DIMFMT_1D;
        seParams.ICNT0   = num_vecs * (uint32_t)c7x::element_count_of<vec>::value;

        __memory_fence(__MFENCE_ALL_COLORS);   /* earlier CPU writes to src land before the SE reads */
        __SE0_OPEN(src, seParams);
        for (uint32_t i = 0; i < num_vecs; i++)
        {
            out[i] = c7x::strm_eng<0, vec>::get_adv();
        }
        __SE0_CLOSE();
    }

    if (vec_bytes < bytes)
    {
        memcpy((uint8_t *)dst + vec_bytes, (const uint8_t *)src + vec_bytes, bytes - vec_bytes);
    }
}

void *signal_chain_l2_addr(const SignalChainArenaState *state, const void *ddr_buf)
{
    uint32_t offset = (uint32_t)((const uint8_t *)ddr_buf - state->arena.base);

    DebugP_assert(offset < state->arena.offset);   /* ddr_buf must be inside the arena */
    return &g_signal_chain_l2[offset];
}

void signal_chain_l2_load(const SignalChainArenaState *state)
{
    signal_chain_l2_copy(g_signal_chain_l2, state->arena.base, state->arena.offset);
}

void signal_chain_l2_save(const SignalChainArenaState *state, void *ddr_buf, uint32_t size)
{
    signal_chain_l2_copy(ddr_buf, signal_chain_l2_addr(state, ddr_buf), size);
}
