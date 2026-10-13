# DSP EdgeAI Signal Chain Example

:::::{only} SOC_AM62DX

::::{warning}
**EXPERIMENTAL FEATURE DISCLAIMER:** This edge-ai example and the underlying TISP (Texas Instruments Signal Processing) library are currently in experimental versions, provided for evaluation and development purposes only. Texas Instruments does not offer official support for these at this time. Use at your own discretion.
::::

## Introduction

This example demonstrates real-time audio enhancement using TISP STFT/ISTFT DSP signal chains combined with TVM-accelerated neural network inference on the C75x DSP core. The firmware supports five audio models (DCCRN, GTCRN, GCRN, VGGish, YAMNet) with runtime-selectable signal chains, controlled via IPC from Linux.

Audio data flows from Linux through shared memory to the DSP, where the TISP signal chain pre-processes it, the TVM compute service runs inference, and the TISP signal chain post-processes the output before returning it to Linux.

### Example Workflow

1. **Firmware Initialization:**

   - The DSP firmware boots and waits for Linux to initialize the IPC virtio vrings.
   - Three FreeRTOS tasks are created: TVM Compute (highest priority), DSP Service, and RPMsg Echo Service.
   - The TVM compute service initializes the TVM DSP platform and TIDL support.

2. **Runtime Model Selection:**

   - Linux selects the active model by setting the `selected_model` field in the IPC message.
   - Valid values: `MODEL_DCCRN=0`, `MODEL_GTCRN=1`, `MODEL_GCRN=2`, `MODEL_VGGISH=3`, `MODEL_YAMNET=4`.
   - The DSP service switches models on the fly -- no firmware rebuild required.

3. **Processing Pipeline (reconstruction-style models: DCCRN, GTCRN, GCRN):**

   - **STFT Pre-processing:** Audio input (int16, 16kHz, mono) is transformed to the frequency domain via TISP STFT.
   - **Utility Reshape:** MatTrans / Deinterleave reshapes the spectrum to the model's expected tensor layout (model-specific).
   - **TVM Inference:** The TVM compute service runs the neural network on the pre-processed feature tensor.
   - **Utility Reshape:** Interleave / MatTrans reshapes the model output back.
   - **ISTFT Post-processing:** TISP ISTFT reconstructs the enhanced audio waveform (int16 output).

4. **Processing Pipeline (analysis-only models: VGGish, YAMNet):**

   - **STFT / Log-Mel Pre-processing:** Audio input is transformed to a log-mel spectrogram feature tensor.
   - **Utility Reshape:** MatTrans reshapes the spectrum as needed (model-specific).
   - **TVM Inference:** The TVM compute service runs the neural network classifier.
   - No post-processing synthesis stage -- output is a feature/classification tensor.

5. **Graceful Shutdown:**

   - When Linux sends a shutdown notification, both service tasks stop cleanly and the DSP firmware halts.

### Signal Chain Details

The DSP service task runs the TISP STFT/ISTFT (or log-mel) signal chain. The utility reshape step and TVM inference are dispatched separately via IPC messages. The following table summarizes the per-model utility ops:

| Model | Pre-processing DSP Signal Chain | Post-processing DSP Signal Chain |
|---|---|---|
| DCCRN | STFT → MatTrans (Col-to-Row) → Deinterleave | Interleave → MatTrans (Row-to-Col) → ISTFT |
| GTCRN | STFT → MatTrans (Col-to-Row) | MatTrans (Row-to-Col) → ISTFT |
| GCRN | STFT → Deinterleave | Interleave → ISTFT |
| VGGish | Log-Mel Spectrogram → MatTrans (Col-to-Row) | -- (analysis only) |
| YAMNet | Log-Mel Spectrogram | -- (analysis only) |

See {doc}`DSP Multi-Model Signal Chain <../../signal_processing/edge_ai_dsp>` for the full per-model signal chain diagrams.

### Key Features

- **Runtime model selection:** All five models are compiled into one firmware image; the active model is chosen per IPC message.
- **16kHz mono audio:** All models operate at 16kHz, single channel.
- **Graceful shutdown:** Full Linux remoteproc lifecycle support with clean task teardown.
- **Dual-task pipeline:** TVM inference and DSP signal processing run as independent FreeRTOS tasks communicating via IPC, enabling pipelined execution.

## Supported Combinations

| Parameter | Value |
|---|---|
| CPU + OS | c75ss0-0 freertos |
| Toolchain | ti-c7000 |
| Board | {{ VAR_BOARD_NAME_LOWER }} |
| Example folder | `examples/edge-ai/tvm/am62dx-evm/` |

## Steps to Run the Example

### Build the DSP Firmware

- **When using CCS projects to build**, import the system project from:
  `examples/edge-ai/tvm/am62dx-evm/system_freertos/system.projectspec`
  (this automatically imports the DSP sub-project `c75ss0-0_freertos/ti-c7000/example.projectspec`).

- **When using makefiles to build**, run:

  ```bash
  make -s -C examples/edge-ai/tvm/am62dx-evm/c75ss0-0_freertos/ all
  ```

- This generates `dsp_edgeai_system.release.appimage` in `examples/edge-ai/tvm/am62dx-evm/system_freertos/`.

### Load and Run on AM62DX

1. **Copy the firmware to the target:**

   ```bash
   scp examples/edge-ai/tvm/am62dx-evm/system_freertos/dsp_edgeai_system.release.appimage \
       root@<board_ip>:/lib/firmware/
   ```

2. **Load the firmware via remoteproc from Linux:**

   ```bash
   echo dsp_edgeai_system.release.appimage > /sys/class/remoteproc/remoteproc0/firmware
   echo start > /sys/class/remoteproc/remoteproc0/state
   ```

3. **Send an IPC message from Linux to select a model and process audio:**

   Set `selected_model` in the `stft_istft_msg` IPC message on RPMsg endpoint `13` (`C7X_SERVICE_ENDPOINT_GENERIC`) to select the model, provide input/output shared memory buffer addresses, and send a `C7X_MSG_STFT_ANALYZE` request.

4. **Stop the firmware:**

   ```bash
   echo stop > /sys/class/remoteproc/remoteproc0/state
   ```

## Sample Output

### DSP Firmware Console Output

```
===========================================
      DSP EdgeAI Firmware
      Built: Oct 16 2026 10:00:00
===========================================

Cache coherent access to shared memory enabled
[TVM] Starting TVM Compute Service
[TVM] DSP platform initialized
[TVM] TIDL support initialized
[TVM] Service ready, entering message loop...
[DSP] DSP Service started, waiting for messages...
```

:::::
