# GTCRN: Graph-based Time-Frequency Recurrent Network

:::{admonition} Note
This model's DSP-side signal chain has been tested and validated.
:::

## Introduction

GTCRN (Graph-based Time-Frequency Recurrent Network) is a recurrent architecture used for speech enhancement / noise suppression. This example implements the TISP STFT/ISTFT signal chain that frames audio for GTCRN-style analysis and reconstructs the output waveform from the synthesis stage.

## Signal Chain

```
Audio In (int16, 16 kHz mono)
        |
        v
  TypeConversion (i16 -> f32)
        |
        v
  STFT  (512-pt FFT, square-root Hann window, hop 256)
        |
        v
  MatTrans (Column-to-Row: [T x F] -> [F x T])
        |
        v
  +---------------------+
  |     GTCRN model      |
  +---------------------+
        |
        v
  MatTrans (Row-to-Column: [F x T] -> [T x F])
        |
        v
  ISTFT (512-pt FFT, hop 256)
        |
        v
  TypeConversion (f32 -> i16)
        |
        v
Audio Out (int16, 16 kHz mono)
```

The MatTrans steps are a separate, model-agnostic utility chain invoked via its own IPC message rather than fused into the STFT/ISTFT graph -- unlike DCCRN and GCRN, GTCRN does not use Deinterleave/Interleave. See [Common Architecture](edge_ai_top.md#common-architecture).

## Signal Chain Parameters

| Parameter | Value |
|---|---|
| Sample rate | 16 kHz |
| Channels | 1 |
| FFT size | 512 |
| Window length | 512 (spans the full FFT size) |
| Window type | Square-root Hann |
| Window alignment | Center (irrelevant here since window length equals FFT size) |
| Hop size | 256 |
| Max batch size | 30 frames per IPC message (`batch_n` in `ModelConfig`) |

## Supported Combinations

::::{only} SOC_AM62DX

| Parameter | Value |
|---|---|
| CPU + OS | c75ss0-0 freertos |
| Toolchain | ti-c7000 |
| Board | {{ VAR_BOARD_NAME_LOWER }} |
| Example folder | examples/edge-ai/tvm/am62dx-evm/c75ss0-0_freertos/ti-c7000 |
| `selected_model` value | 1 (`MODEL_GTCRN`) |

::::

## Steps to Run

This model shares a single firmware image with the other four edge-ai models -- see [Edge AI: TVM + DSP Multi-Model Signal Chain](edge_ai_top.md) for build steps. Select GTCRN at runtime by setting `selected_model = 1` in the `stft_istft_msg` IPC message.

## See Also

[Edge AI: TVM + DSP Multi-Model Signal Chain](edge_ai_top.md)
