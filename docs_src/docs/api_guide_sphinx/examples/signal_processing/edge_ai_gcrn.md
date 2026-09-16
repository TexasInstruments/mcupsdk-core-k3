# GCRN: Graph-based Complex Recurrent Network

:::{admonition} Note
This model's DSP-side signal chain has been tested and validated.
:::

## Introduction

GCRN (Graph-based Complex Recurrent Network) is a complex-valued recurrent architecture used for speech enhancement / noise suppression. This example implements the TISP STFT signal-chain framing for GCRN-style analysis. It is also the SDK's exercise case for **non-power-of-2 FFT sizes** in fftlib, since GCRN's framing uses a 320-point FFT.

## Signal Chain

```
Audio In (int16, 16 kHz mono)
        |
        v
  TypeConversion (i16 -> f32)
        |
        v
  STFT  (320-pt FFT [non-power-of-2], Hamming window, center, hop 160,
         160-sample trailing zero-pad)
        |
        v
  Deinterleave (complex-interleaved -> 2 planar real/imag channels)
        |
        v
  +---------------------+
  |     GCRN model       |
  +---------------------+
        |
        v
  Interleave (2 planar channels -> complex-interleaved)
        |
        v
  ISTFT (320-pt FFT, hop 160)
        |
        v
  TypeConversion (f32 -> i16)
        |
        v
Audio Out (int16, 16 kHz mono)
```

The Deinterleave/Interleave steps are a separate, model-agnostic utility chain invoked via its own IPC message rather than fused into the STFT/ISTFT graph -- unlike DCCRN and GTCRN, GCRN does not use MatTrans. See [Common Architecture](edge_ai_top.md#common-architecture).

## Signal Chain Parameters

| Parameter | Value |
|---|---|
| Sample rate | 16 kHz |
| Channels | 1 |
| FFT size | 320 (non-power-of-2; exercised via fftlib's non-power-of-2 RFFT support) |
| Window length | 320 (equal to FFT size) |
| Window type | Hamming |
| Window alignment | Center |
| Hop size | 160 |
| Trailing pad | 160 samples (= window length - hop), so the frame count matches the model exactly |
| Frequency bins | 161 one-sided complex bins (322 interleaved floats/frame) |
| Max batch size | 64 frames per IPC message (`batch_n` in `ModelConfig`) |

## Supported Combinations

::::{only} SOC_AM62DX

| Parameter | Value |
|---|---|
| CPU + OS | c75ss0-0 freertos |
| Toolchain | ti-c7000 |
| Board | {{ VAR_BOARD_NAME_LOWER }} |
| Example folder | examples/edge-ai/tvm/am62dx-evm/c75ss0-0_freertos/ti-c7000 |
| `selected_model` value | 2 (`MODEL_GCRN`) |

::::

## Steps to Run

This model shares a single firmware image with the other four edge-ai models -- see [Edge AI: TVM + DSP Multi-Model Signal Chain](edge_ai_top.md) for build steps. Select GCRN at runtime by setting `selected_model = 2` in the `stft_istft_msg` IPC message.

## See Also

[Edge AI: TVM + DSP Multi-Model Signal Chain](edge_ai_top.md)
