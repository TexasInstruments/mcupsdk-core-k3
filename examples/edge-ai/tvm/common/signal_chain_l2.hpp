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

#ifndef SIGNAL_CHAIN_L2_HPP
#define SIGNAL_CHAIN_L2_HPP

/*
 * L2 working copy of a signal chain arena.
 *
 * The signal chains run from one shared buffer in L2SRAM. TVM uses L2SRAM as
 * scratch during inference, so the buffer is lost between messages. The
 * arena in DDR stays the master copy:
 *   - signal_chain_l2_load() before each message copies the arena DDR -> L2
 *   - signal_chain_l2_save() after each message copies a state buffer back
 * Graphs are built on the L2 addresses (signal_chain_l2_addr()). Only one
 * message runs at a time, so all chains share the same L2 buffer.
 */

#include <stdint.h>
#include "signal_chain_arena.hpp"

/* Size of the shared L2 buffer; an arena must fit in it */
#define SIGNAL_CHAIN_L2_BYTES (0x40000u)   /* 256 KB */

/* L2 address of an arena (DDR) buffer */
void *signal_chain_l2_addr(const SignalChainArenaState *state, const void *ddr_buf);

/* Copy the used part of the arena DDR -> L2 */
void signal_chain_l2_load(const SignalChainArenaState *state);

/* Copy one arena buffer L2 -> DDR */
void signal_chain_l2_save(const SignalChainArenaState *state, void *ddr_buf, uint32_t size);

#endif /* SIGNAL_CHAIN_L2_HPP */
