# Edge AI: TVM + DSP Multi-Model Signal Chain

:::{admonition} Warning
**EXPERIMENTAL FEATURE DISCLAIMER:** This edge-ai example and the underlying TISP (Texas Instruments Signal Processing) library are currently in experimental versions, provided for evaluation and development purposes only. Texas Instruments does not offer official support for these at this time. Use at your own discretion.
:::

:::{admonition} Note
All five models' DSP-side signal chains have been tested and validated.
:::

## Introduction

This page documents the **DSP-side signal chain** on the C75x DSP core: the TISP STFT/ISTFT (and log-mel) pre/post-processing that prepares audio for a model and reconstructs output from it, plus the standalone utility ops that reshape data between the signal chain and the model. The firmware includes DSP preprocessing and postprocessing signal chains for five model configurations, selected at runtime. TVM model compilation and inference integration are documented separately.

## Common Architecture

- **DSP service task:** runs the TISP STFT/ISTFT/log-mel signal chain that prepares model input frames and reconstructs output waveforms/features, dispatched per-model via the `signal_chain_dispatch` vtable (see [Developer Guide: Adding a New Model](edge_ai_add_new_model.md)).
- **Standalone utility chain:** a separate, model-agnostic `MatTrans` / `Deinterleave` / `Interleave` step reshapes the STFT's frame-major complex spectrum into whatever tensor layout the model expects (and reshapes it back afterward), invoked via its own IPC message (`C7X_UTILS_MSG_ANALYZE`) rather than being fused into the STFT/ISTFT graph itself. **Which of these ops a given model needs is different for every model:**

  | Model | Pre Processing DSP Signal Chain | Post Processing DSP Signal Chain |
  |---|---|---|
  | DCCRN | MatTrans (Col-to-Row) -> Deinterleave | Interleave -> MatTrans (Row-to-Col) |
  | GTCRN | MatTrans (Col-to-Row) | MatTrans (Row-to-Col) |
  | GCRN | Deinterleave | Interleave |
  | VGGish | MatTrans (Col-to-Row) | -- (analysis-only) |
  | YAMNet | -- (none) | -- (analysis-only) |

  See each model's own Signal Chain section for the full diagram.
- **`system_freertos` project:** a post-build packaging step, not a separate core's firmware -- it builds the `c75ss0-0_freertos` DSP project and packages the result into a signed, SBL-loadable multi-core boot image (`dsp_edgeai_system.<profile>.appimage`). The C75x DSP is the only core in this firmware image; there is no R5F application built or run as part of this example.
- **Model selection:** every build contains the DSP-side signal chain for all five models. Which one is active is set by the `selected_model` field (`ModelId`, see `model_config.h`) of the `stft_istft_msg` IPC message sent to the DSP core:

  | Model | `selected_model` value |
  |---|---|
  | DCCRN | 0 |
  | GTCRN | 1 |
  | GCRN | 2 |
  | VGGish | 3 |
  | YAMNet | 4 |

- **Sampling rate:** 16kHz, single channel, across all five models.

## Signal Chain Examples

::::{only} SOC_AM62DX

```{toctree}
:maxdepth: 1
:hidden:
:titlesonly:

edge_ai_dccrn
edge_ai_gtcrn
edge_ai_gcrn
edge_ai_vggish
edge_ai_yamnet
edge_ai_add_new_model
```

- [DCCRN: Deep Complex Convolution Recurrent Network](edge_ai_dccrn.md)
- [GTCRN: Graph-based Time-Frequency Recurrent Network](edge_ai_gtcrn.md)
- [GCRN: Graph-based Complex Recurrent Network](edge_ai_gcrn.md)
- [VGGish: Log-Mel Spectrogram Feature Extractor](edge_ai_vggish.md)
- [YAMNet: Log-Mel Spectrogram Feature Extractor](edge_ai_yamnet.md)

## Procedure to Add a New Model

- [Developer Guide: Adding a New Model](edge_ai_add_new_model.md)

::::

## Getting Started

- **Using CCS Projects:** Import the system CCS project from `examples/edge-ai/tvm/am62dx-evm/system_freertos/system.projectspec` (it imports the DSP-side `c75ss0-0_freertos/ti-c7000/example.projectspec` automatically) and build it (see [Using SDK with CCS Projects](../../developer_guides/ccs_projects.md)).
- **Using Makefiles:** `make -s -C examples/edge-ai/tvm/am62dx-evm/system_freertos all` (see [Using SDK with Makefiles](../../developer_guides/makefile_build.md)).

## See Also

[Signal Processing](../examples_signal_processing.rst)
