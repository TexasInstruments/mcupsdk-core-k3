# DCCRN: Deep Complex Convolution Recurrent Network

:::{admonition} Note
This model's DSP-side signal chain has been tested and validated.
:::

## Introduction

DCCRN (Deep Complex Convolution Recurrent Network) is a complex-valued convolutional-recurrent architecture commonly used for speech enhancement / noise suppression. This example implements the TISP STFT/ISTFT pre- and post-processing signal chain that frames audio for a DCCRN-style model and reconstructs the output waveform, following the ConvSTFT/ConviSTFT-style framing DCCRN models typically use.

## Signal Chain

```
Audio In (int16, 16 kHz mono)
        |
        v
  TypeConversion (i16 -> f32)
        |
        v
  STFT  (512-pt FFT, Hann window, left-aligned, hop 100,
         +/-300-sample pre-pad each side)
        |
        v
  MatTrans (Column-to-Row: [T x F] -> [F x T])
        |
        v
  Deinterleave (complex-interleaved -> 2 planar real/imag channels)
        |
        v
  +---------------------+
  |     DCCRN model      |
  +---------------------+
        |
        v
  Interleave (2 planar channels -> complex-interleaved)
        |
        v
  MatTrans (Row-to-Column: [F x T] -> [T x F])
        |
        v
  ISTFT (512-pt FFT, hop 100)
        |
        v
  TypeConversion (f32 -> i16)
        |
        v
Audio Out (int16, 16 kHz mono)
```

The MatTrans and Deinterleave/Interleave steps are a separate, model-agnostic utility chain invoked via its own IPC message rather than fused into the STFT/ISTFT graph -- see [Common Architecture](edge_ai_top.md#common-architecture).

## Signal Chain Parameters

| Parameter | Value |
|---|---|
| Sample rate | 16 kHz |
| Channels | 1 |
| FFT size | 512 |
| Window length | 400 |
| Window type | Hann |
| Window alignment | Left (window is left-aligned within the 512-point FFT frame) |
| Hop size | 100 |
| Pre-padding | 300 samples on each side, to mirror DCCRN's ConvSTFT-style centered framing since TISP STFT itself uses `center=False` |
| Input chunk size | 100 samples per message (1 analysis frame per message; STFT state streams across messages) |
| Max batch size | 30 frames per IPC message (`batch_n` in `ModelConfig`) |

## Supported Combinations

::::{only} SOC_AM62DX

| Parameter | Value |
|---|---|
| CPU + OS | c75ss0-0 freertos |
| Toolchain | ti-c7000 |
| Board | {{ VAR_BOARD_NAME_LOWER }} |
| Example folder | examples/edge-ai/tvm/am62dx-evm/c75ss0-0_freertos/ti-c7000 |
| `selected_model` value | 0 (`MODEL_DCCRN`) |

::::

## Steps to Run

This model shares a single firmware image with the other four edge-ai models -- see [Edge AI: TVM + DSP Multi-Model Signal Chain](edge_ai_top.md) for build steps. Select DCCRN at runtime by setting `selected_model = 0` in the `stft_istft_msg` IPC message.

## See Also

[Edge AI: TVM + DSP Multi-Model Signal Chain](edge_ai_top.md)
