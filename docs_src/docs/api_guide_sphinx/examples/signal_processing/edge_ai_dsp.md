# DSP Multi-Model Signal Chain

:::{admonition} Warning
**EXPERIMENTAL FEATURE DISCLAIMER:** This edge-ai example and the underlying TISP (Texas Instruments Signal Processing) library are currently in experimental versions, provided for evaluation and development purposes only. Texas Instruments does not offer official support for these at this time. Use at your own discretion.
:::

## Introduction

This page documents the **DSP-side signal chain** on the C75x DSP core: the TISP STFT/ISTFT (and log-mel) pre/post-processing that prepares audio for a model and reconstructs output from it, plus the standalone utility ops that reshape data between the signal chain and the model. The firmware includes DSP preprocessing and postprocessing signal chains for five model configurations, selected at runtime. TVM model compilation and inference integration are documented separately.

## Common Architecture

- **DSP service task:** runs the TISP STFT/ISTFT/log-mel signal chain that prepares model input frames and reconstructs output waveforms/features, dispatched per-model via the `signal_chain_dispatch` vtable (see [Developer Guide: Adding a New Model](edge_ai_add_new_model.md)).

- **Standalone utility chain:** a separate, model-agnostic `MatTrans` / `Deinterleave` / `Interleave` step reshapes the STFT's frame-major complex spectrum into whatever tensor layout the model expects (and reshapes it back afterward), invoked via its own IPC message (`C7X_UTILS_MSG_ANALYZE`) rather than being fused into the STFT/ISTFT graph itself. **Which of these ops a given model needs is different for every model:**

  | Model | Utility Ops: STFT → TVM | Utility Ops: TVM → ISTFT |
  |---|---|---|
  | DCCRN | MatTrans (Col-to-Row) → Deinterleave | Interleave → MatTrans (Row-to-Col) |
  | GTCRN | MatTrans (Col-to-Row) | MatTrans (Row-to-Col) |
  | GCRN | Deinterleave | Interleave |
  | VGGish | MatTrans (Col-to-Row) | -- (analysis-only) |
  | YAMNet | -- (none) | -- (analysis-only) |

  - **-- (none):** No utility reshape is needed — the STFT/log-mel output layout already matches the model's expected input directly.
  - **-- (analysis-only):** The model produces a feature output (log-mel spectrogram or classification scores) rather than a reconstructed audio waveform. There is no ISTFT synthesis stage and therefore no post-TVM utility ops.

  See each model's own Signal Chain section for the full diagram.

- **Model selection:** every build contains the DSP-side signal chain for all five models. Which one is active is set by the `selected_model` field (`ModelId`, see `model_config.h`) of the `stft_istft_msg` IPC message sent to the DSP core:

  | Model | `selected_model` value |
  |---|---|
  | DCCRN | 0 |
  | GTCRN | 1 |
  | GCRN | 2 |
  | VGGish | 3 |
  | YAMNet | 4 |

- **Sampling rate:** 16kHz, single channel, across all five models.

## DSP Signal Chain Examples

```{toctree}
:maxdepth: 1
:hidden:
:titlesonly:

edge_ai_dccrn
edge_ai_gtcrn
edge_ai_gcrn
edge_ai_vggish
edge_ai_yamnet
```

The following models have been implemented and tested on the AM62DX:

1. [DCCRN: Deep Complex Convolution Recurrent Network](edge_ai_dccrn.md)

2. [GTCRN: Graph-based Time-Frequency Recurrent Network](edge_ai_gtcrn.md)

3. [GCRN: Graph-based Complex Recurrent Network](edge_ai_gcrn.md)

4. [VGGish: Log-Mel Spectrogram Feature Extractor](edge_ai_vggish.md)

5. [YAMNet: Log-Mel Spectrogram Feature Extractor](edge_ai_yamnet.md)

::::{only} SOC_AM62DX

## Getting Started

1. **Using CCS Projects:** Import the system CCS project from `examples/edge-ai/tvm/am62dx-evm/system_freertos/system.projectspec` (it imports the DSP-side `c75ss0-0_freertos/ti-c7000/example.projectspec` automatically) and build it (see [Using SDK with CCS Projects](../../developer_guides/ccs_projects.md)).

2. **Using Makefiles:** `make -s -C examples/edge-ai/tvm/am62dx-evm/c75ss0-0_freertos/ all` (see [Using SDK with Makefiles](../../developer_guides/makefile_build.md)).

## See Also

- [Signal Processing](../examples_signal_processing.rst)

- [TVM Inference Guide](edge_ai_tvm.md)

- [Memory Map](edge_ai_memory_map.md)

::::
