# VGGish: Log-Mel Spectrogram Feature Extractor

:::{admonition} Note
This model's DSP-side signal chain has been tested and validated.
:::

## Introduction

VGGish is a log-mel spectrogram feature extractor used as the front end to audio-classification and audio-embedding models. Unlike DCCRN/GTCRN/GCRN, VGGish is analysis-only -- it has no ISTFT/synthesis stage, since its output is a log-mel feature vector rather than a reconstructed waveform. This example implements the TISP log-mel spectrogram signal chain that reproduces the VGGish reference model's framing and mel-filterbank parameters.

## Signal Chain

```
Audio In (int16, 16 kHz mono)
        |
        v
  TypeConversion (i16 -> f32)
        |
        v
  LogMelSpectrum
    STFT (1024-pt FFT, Hann window, hop 512)
      -> 64-band mel filterbank (0-8000 Hz, HTK scale)
      -> log
        |
        v
  MatTrans (Column-to-Row reshape for model input)
        |
        v
  +---------------------+
  |     VGGish model     |
  +---------------------+
        |
        v
Feature embedding output
(analysis-only -- no ISTFT / synthesis stage, and no Deinterleave/Interleave
 step; there is no reconstructed audio output for this model)
```

The MatTrans step is a separate, model-agnostic utility chain invoked via its own IPC message rather than fused into the STFT graph. See [Common Architecture](edge_ai_top.md#common-architecture).

## Signal Chain Parameters

| Parameter | Value |
|---|---|
| Sample rate | 16 kHz |
| Channels | 1 |
| FFT size | 1024 |
| Window length | 1024 (spans the full FFT size) |
| Window type | Hann |
| Window alignment | Center (irrelevant here since window length equals FFT size) |
| Hop size | 512 |
| Mel bands | 64 |
| Mel frequency range | 0 -- 8000 Hz |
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
| `selected_model` value | 3 (`MODEL_VGGISH`) |

::::

## Steps to Run

This model shares a single firmware image with the other four edge-ai models -- see [Edge AI: TVM + DSP Multi-Model Signal Chain](edge_ai_top.md) for build steps. Select VGGish at runtime by setting `selected_model = 3` in the `stft_istft_msg` IPC message.

## See Also

[Edge AI: TVM + DSP Multi-Model Signal Chain](edge_ai_top.md)
