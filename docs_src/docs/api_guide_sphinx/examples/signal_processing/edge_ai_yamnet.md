# YAMNet: Log-Mel Spectrogram Feature Extractor

:::{admonition} Note
This model's DSP-side signal chain has been tested and validated.
:::

## Introduction

YAMNet is a log-mel spectrogram feature extractor used as the front end to an audio-event-classification model. Like VGGish, YAMNet is analysis-only -- it has no ISTFT/synthesis stage, since its output is a log-mel feature vector rather than a reconstructed waveform. This example implements the TISP log-mel spectrogram signal chain that reproduces the YAMNet reference model's framing and mel-filterbank parameters.

## Signal Chain

```
Audio In (int16, 16 kHz mono)
        |
        v
  TypeConversion (i16 -> f32)
        |
        v
  LogMelSpectrum
    STFT (512-pt FFT, 400-sample Hann window zero-padded, hop 160)
      -> 64-band mel filterbank (125-7500 Hz, HTK scale)
      -> log
        |
        v
  +---------------------+
  |     YAMNet model     |
  +---------------------+
        |
        v
Feature embedding output
(analysis-only -- no ISTFT / synthesis stage, and unlike every other
 model here, no MatTrans/Deinterleave/Interleave reshape step either;
 there is no reconstructed audio output for this model)
```

## Signal Chain Parameters

| Parameter | Value |
|---|---|
| Sample rate | 16 kHz |
| Channels | 1 |
| FFT size | 512 |
| Window length | 400 (25 ms Hann window, zero-padded into the 512-point FFT frame) |
| Window type | Hann |
| Window alignment | Center (the 400-sample window is zero-padded within the 512-point FFT frame -- 56 zeros on each side) |
| Hop size | 160 |
| Mel bands | 64 |
| Mel frequency range | 125 -- 7500 Hz |
| Mel scale | HTK |
| Max batch size | 64 frames per IPC message (`batch_n` in `ModelConfig`) |

## Supported Combinations

::::{only} SOC_AM62DX

| Parameter | Value |
|---|---|
| CPU + OS | c75ss0-0 freertos |
| Toolchain | ti-c7000 |
| Board | {{ VAR_BOARD_NAME_LOWER }} |
| Example folder | examples/edge-ai/tvm/am62dx-evm/c75ss0-0_freertos/ti-c7000 |
| `selected_model` value | 4 (`MODEL_YAMNET`) |

::::

## Steps to Run

This model shares a single firmware image with the other four edge-ai models -- see [Edge AI: TVM + DSP Multi-Model Signal Chain](edge_ai_top.md) for build steps. Select YAMNet at runtime by setting `selected_model = 4` in the `stft_istft_msg` IPC message.

## See Also

[Edge AI: TVM + DSP Multi-Model Signal Chain](edge_ai_top.md)
