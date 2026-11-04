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
#include <kernel/dpl/ClockP.h>
#include <kernel/dpl/DebugP.h>
#include <tusb.h>
#include "ti_drivers_config.h"
#include "ti_drivers_open_close.h"
#include "usb_descriptors.h"

/* ========================================================================== */
/*                           Macros & Typedefs                                */
/* ========================================================================== */

#define APP_USB_AUDIO_VOLUME_MIN_DB_256     (-90 * 256)
#define APP_USB_AUDIO_VOLUME_MAX_DB_256     (30 * 256)
#define APP_USB_AUDIO_VOLUME_RES_DB_256     (256)
#define APP_USB_AUDIO_BUF_PERIOD            (8U) /* 8ms of audio data per buffer */
#define APP_USB_AUDIO_BUF_SIZE_8_MS         ((CFG_TUD_AUDIO_FUNC_1_MAX_SAMPLE_RATE_FS / 1000U) * \
                                            CFG_TUD_AUDIO_FUNC_1_N_BYTES_PER_SAMPLE_TX * \
                                            CFG_TUD_AUDIO_FUNC_1_N_CHANNELS_TX * APP_USB_AUDIO_BUF_PERIOD)
#define APP_MCASP_AUDIO_BUFF_COUNT          (4U)

/* ========================================================================== */
/*                           Global Variables                                 */
/* ========================================================================== */

static bool gUsbAudioMute[CFG_TUD_AUDIO_FUNC_1_N_CHANNELS_TX + 1U];
static int16_t gUsbAudioVolume[CFG_TUD_AUDIO_FUNC_1_N_CHANNELS_TX + 1U];
static uint32_t gUsbAudioSampleRate = CFG_TUD_AUDIO_FUNC_1_MAX_SAMPLE_RATE_FS;
static uint8_t gUsbAudioClkValid = 1U;
uint8_t gMcaspAudioBufferRx[APP_MCASP_AUDIO_BUFF_COUNT][APP_USB_AUDIO_BUF_SIZE_8_MS] __attribute__((aligned(256)));

/* ========================================================================== */
/*                              Function Declaration                          */
/* ========================================================================== */

void usb_mcasp_playback_main(void *args);

/* ========================================================================== */
/*                          Function Definitions                              */
/* ========================================================================== */

static uint16_t usb_audio_getFrameByteCount(void)
{
    return (uint16_t)((gUsbAudioSampleRate / 1000U) * CFG_TUD_AUDIO_FUNC_1_N_BYTES_PER_SAMPLE_TX * CFG_TUD_AUDIO_FUNC_1_N_CHANNELS_TX);
}

static void usb_audio_serviceData(void)
{
    static uint64_t lastServiceTimeUs = 0U;
    static uint32_t bufIndex = 0U;
    static uint32_t bufOffset = 0U;
    static uint32_t count = 0U;
    uint64_t nowUs;
    uint16_t bytesToWrite;

    nowUs = ClockP_getTimeUsec();
    if ((nowUs - lastServiceTimeUs) < 1000U)
    {
        return;
    }

    lastServiceTimeUs = nowUs;

    if (!tud_audio_mounted())
    {
        return;
    }

    bytesToWrite = usb_audio_getFrameByteCount();

    /* Write 1ms length of data from McASP Rx Buffer */
    (void)tud_audio_write(&gMcaspAudioBufferRx[bufIndex][bufOffset], bytesToWrite);

    /* Increment the buf offset */
    bufOffset =  (bufOffset + bytesToWrite) % APP_USB_AUDIO_BUF_SIZE_8_MS;
    count = count + 1;

    /* Advance the buffer if finished */
    if(count == APP_USB_AUDIO_BUF_PERIOD)
    {
        bufIndex = (bufIndex + 1U) % APP_MCASP_AUDIO_BUFF_COUNT;
        count = 0U;
    }
}

static bool usb_audio20_clockGetRequest(uint8_t rhport, audio20_control_request_t const *request)
{
    if ((request->bEntityID == 0x04U) && (request->bControlSelector == AUDIO20_CS_CTRL_SAM_FREQ))
    {
        if (request->bRequest == AUDIO20_CS_REQ_CUR)
        {
            audio20_control_cur_4_t cur = { .bCur = (int32_t)tu_htole32(gUsbAudioSampleRate) };
            return tud_audio_buffer_and_schedule_control_xfer(rhport, (tusb_control_request_t const *)request, &cur, sizeof(cur));
        }

        if (request->bRequest == AUDIO20_CS_REQ_RANGE)
        {
            audio20_control_range_4_n_t(1) range =
            {
                .wNumSubRanges = tu_htole16(1),
                .subrange =
                {
                    { .bMin = tu_htole32(CFG_TUD_AUDIO_FUNC_1_MAX_SAMPLE_RATE_FS), .bMax = tu_htole32(CFG_TUD_AUDIO_FUNC_1_MAX_SAMPLE_RATE_FS), .bRes = 0 },
                },
            };
            return tud_audio_buffer_and_schedule_control_xfer(rhport, (tusb_control_request_t const *)request, &range, sizeof(range));
        }
    }

    if ((request->bEntityID == 0x04U) && (request->bControlSelector == AUDIO20_CS_CTRL_CLK_VALID) && (request->bRequest == AUDIO20_CS_REQ_CUR))
    {
        audio20_control_cur_1_t valid = { .bCur = gUsbAudioClkValid };
        return tud_audio_buffer_and_schedule_control_xfer(rhport, (tusb_control_request_t const *)request, &valid, sizeof(valid));
    }

    return false;
}

static bool usb_audio20_clockSetRequest(audio20_control_request_t const *request, uint8_t const *buffer)
{
    if ((request->bEntityID == 0x04U) && (request->bControlSelector == AUDIO20_CS_CTRL_SAM_FREQ) && (request->bRequest == AUDIO20_CS_REQ_CUR))
    {
        gUsbAudioSampleRate = (uint32_t)((audio20_control_cur_4_t const *)buffer)->bCur;
        return true;
    }

    return false;
}

static bool usb_audio20_featureUnitGetRequest(uint8_t rhport, audio20_control_request_t const *request)
{
    if (request->bEntityID != 0x02U)
    {
        return false;
    }

    if ((request->bControlSelector == AUDIO20_FU_CTRL_MUTE) && (request->bRequest == AUDIO20_CS_REQ_CUR))
    {
        audio20_control_cur_1_t mute = { .bCur = gUsbAudioMute[request->bChannelNumber] };
        return tud_audio_buffer_and_schedule_control_xfer(rhport, (tusb_control_request_t const *)request, &mute, sizeof(mute));
    }

    if (request->bControlSelector == AUDIO20_FU_CTRL_VOLUME)
    {
        if (request->bRequest == AUDIO20_CS_REQ_CUR)
        {
            audio20_control_cur_2_t volume = { .bCur = tu_htole16(gUsbAudioVolume[request->bChannelNumber]) };
            return tud_audio_buffer_and_schedule_control_xfer(rhport, (tusb_control_request_t const *)request, &volume, sizeof(volume));
        }

        if (request->bRequest == AUDIO20_CS_REQ_RANGE)
        {
            audio20_control_range_2_n_t(1) range =
            {
                .wNumSubRanges = tu_htole16(1),
                .subrange =
                {
                    {
                        .bMin = tu_htole16(APP_USB_AUDIO_VOLUME_MIN_DB_256),
                        .bMax = tu_htole16(APP_USB_AUDIO_VOLUME_MAX_DB_256),
                        .bRes = tu_htole16(APP_USB_AUDIO_VOLUME_RES_DB_256),
                    },
                },
            };
            return tud_audio_buffer_and_schedule_control_xfer(rhport, (tusb_control_request_t const *)request, &range, sizeof(range));
        }
    }

    return false;
}

static bool usb_audio20_featureUnitSetRequest(audio20_control_request_t const *request, uint8_t const *buffer)
{
    if (request->bEntityID != 0x02U)
    {
        return false;
    }

    if ((request->bControlSelector == AUDIO20_FU_CTRL_MUTE) && (request->bRequest == AUDIO20_CS_REQ_CUR) && (request->wLength == sizeof(audio20_control_cur_1_t)))
    {
        gUsbAudioMute[request->bChannelNumber] = ((audio20_control_cur_1_t const *)buffer)->bCur;
        return true;
    }

    if ((request->bControlSelector == AUDIO20_FU_CTRL_VOLUME) && (request->bRequest == AUDIO20_CS_REQ_CUR) && (request->wLength == sizeof(audio20_control_cur_2_t)))
    {
        gUsbAudioVolume[request->bChannelNumber] = (int16_t)((audio20_control_cur_2_t const *)buffer)->bCur;
        return true;
    }

    return false;
}

bool tud_audio_set_itf_cb(uint8_t rhport, tusb_control_request_t const *request)
{
    (void)rhport;
    (void)request;
    return true;
}

bool tud_audio_set_itf_close_ep_cb(uint8_t rhport, tusb_control_request_t const *request)
{
    (void)rhport;
    (void)request;
    return true;
}

bool tud_audio_set_req_ep_cb(uint8_t rhport, tusb_control_request_t const *request, uint8_t *buffer)
{
    (void)rhport;
    (void)request;
    (void)buffer;
    return false;
}

bool tud_audio_get_req_ep_cb(uint8_t rhport, tusb_control_request_t const *request)
{
    (void)rhport;
    (void)request;
    return false;
}

bool tud_audio_set_req_itf_cb(uint8_t rhport, tusb_control_request_t const *request, uint8_t *buffer)
{
    (void)rhport;
    (void)request;
    (void)buffer;
    return false;
}

bool tud_audio_get_req_itf_cb(uint8_t rhport, tusb_control_request_t const *request)
{
    (void)rhport;
    (void)request;
    return false;
}

bool tud_audio_set_req_entity_cb(uint8_t rhport, tusb_control_request_t const *request, uint8_t *buffer)
{
    (void)rhport;

    if (tud_audio_version() == 2U)
    {
        audio20_control_request_t const *audioRequest = (audio20_control_request_t const *)request;

        if (audioRequest->bEntityID == 0x04U)
        {
            return usb_audio20_clockSetRequest(audioRequest, buffer);
        }

        return usb_audio20_featureUnitSetRequest(audioRequest, buffer);
    }

    return false;
}

bool tud_audio_get_req_entity_cb(uint8_t rhport, tusb_control_request_t const *request)
{
    if (tud_audio_version() == 2U)
    {
        audio20_control_request_t const *audioRequest = (audio20_control_request_t const *)request;

        if (audioRequest->bEntityID == 0x04U)
        {
            return usb_audio20_clockGetRequest(rhport, audioRequest);
        }

        if (audioRequest->bEntityID == 0x02U)
        {
            return usb_audio20_featureUnitGetRequest(rhport, audioRequest);
        }

        if (audioRequest->bEntityID == 0x01U && audioRequest->bControlSelector == AUDIO20_TE_CTRL_CONNECTOR)
        {
            audio20_desc_channel_cluster_t ret =
            {
                .bNrChannels = CFG_TUD_AUDIO_FUNC_1_N_CHANNELS_TX,
                .bmChannelConfig = tu_htole32(AUDIO20_CHANNEL_CONFIG_NON_PREDEFINED),
                .iChannelNames = 0,
            };

            return tud_audio_buffer_and_schedule_control_xfer(rhport, request, &ret, sizeof(ret));
        }
    }

    return false;
}

void usb_audio_mic_main(void *args)
{
    (void)args;

    usb_mcasp_playback_main(NULL);

    (void)memset(gUsbAudioMute, 0, sizeof(gUsbAudioMute));
    (void)memset(gUsbAudioVolume, 0, sizeof(gUsbAudioVolume));

    DebugP_log("[USB] Audio microphone mode example started\r\n");

    for (;;)
    {
        USB_processDwcEvents(gUsbHandle[CONFIG_USB0]);
        tud_task_ext(0, false);                                                                                                 
        usb_audio_serviceData();
    }
}