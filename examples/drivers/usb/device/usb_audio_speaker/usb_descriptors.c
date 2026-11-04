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

#include "usb_descriptors.h"

#define EPNUM_AUDIO_OUT     0x01U
#define EPNUM_AUDIO_FB      0x81U

#define CONFIG_UAC1_TOTAL_LEN    (TUD_CONFIG_DESC_LEN + TUD_AUDIO10_SPEAKER_STEREO_FB_DESC_LEN(2))
#define CONFIG_UAC2_TOTAL_LEN    (TUD_CONFIG_DESC_LEN + TUD_AUDIO20_SPEAKER_STEREO_FB_DESC_LEN)

static uint8_t const gDescFsConfiguration[] =
{
    TUD_CONFIG_DESCRIPTOR(1, ITF_NUM_TOTAL, 0, CONFIG_UAC1_TOTAL_LEN, TUSB_DESC_CONFIG_ATT_REMOTE_WAKEUP, 100),
    TUD_AUDIO10_SPEAKER_STEREO_FB_DESCRIPTOR(ITF_NUM_AUDIO_CONTROL,
                                             AUDIO_STR_INDEX_STREAMING_IF,
                                             CFG_TUD_AUDIO_FUNC_1_N_BYTES_PER_SAMPLE_RX,
                                             CFG_TUD_AUDIO_FUNC_1_RESOLUTION_RX,
                                             EPNUM_AUDIO_OUT,
                                             CFG_TUD_AUDIO_FUNC_1_EP_OUT_SZ_FS,
                                             EPNUM_AUDIO_FB,
                                             CFG_TUD_AUDIO_FUNC_1_MAX_SAMPLE_RATE_FS),
};

#if TUD_OPT_HIGH_SPEED
static uint8_t const gDescHsConfiguration[] =
{
    TUD_CONFIG_DESCRIPTOR(1, ITF_NUM_TOTAL, 0, CONFIG_UAC2_TOTAL_LEN, TUSB_DESC_CONFIG_ATT_REMOTE_WAKEUP, 100),
    TUD_AUDIO20_SPEAKER_STEREO_FB_DESCRIPTOR(ITF_NUM_AUDIO_CONTROL,
                                             AUDIO_STR_INDEX_CONTROL_IF,
                                             CFG_TUD_AUDIO_FUNC_1_N_BYTES_PER_SAMPLE_RX,
                                             CFG_TUD_AUDIO_FUNC_1_RESOLUTION_RX,
                                             EPNUM_AUDIO_OUT,
                                             CFG_TUD_AUDIO_FUNC_1_EP_OUT_SZ_HS,
                                             EPNUM_AUDIO_FB,
                                             4),
};
#endif

uint8_t const *tud_descriptor_configuration_cb(uint8_t index)
{
    (void)index;

#if TUD_OPT_HIGH_SPEED
    return (tud_speed_get() == TUSB_SPEED_HIGH) ? gDescHsConfiguration : gDescFsConfiguration;
#else
    return gDescFsConfiguration;
#endif
}

#if TUD_OPT_HIGH_SPEED
uint8_t const *tud_descriptor_other_speed_configuration_cb(uint8_t index)
{
    (void)index;
    return (tud_speed_get() == TUSB_SPEED_HIGH) ? gDescFsConfiguration : gDescHsConfiguration;
}
#endif