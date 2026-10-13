# DSP EdgeAI Signal Chain Example

:::{admonition} Warning
**EXPERIMENTAL FEATURE DISCLAIMER:** This edge-ai example and the underlying TISP (Texas Instruments Signal Processing) library are currently in experimental versions, provided for evaluation and development purposes only. Texas Instruments does not offer official support for these at this time. Use at your own discretion.
:::

## Introduction

This page introduces the DSP EdgeAI Signal Chain Example, which combines DSP-based signal processing with TVM-accelerated model inference on the C75x DSP core. The firmware supports multiple audio models (DCCRN, GTCRN, GCRN, VGGish, YAMNet) with runtime-selectable signal chains.

## Architecture

The DSP EdgeAI example runs three FreeRTOS tasks on the C75x DSP:

- **TVM Compute Task** (highest priority): Executes TVM-compiled neural network models for inference on pre-processed features.

- **DSP Service Task**: Handles STFT/ISTFT pre-processing, model-independent utility operations (matrix transpose, interleave/deinterleave), and post-processing to reconstruct audio waveforms or features.

- **RPMsg Echo Service Task** (lowest priority): Runs an echo service on RPMsg endpoint 14 for the Linux `rpmsg_char_simple` and `rpmsg_char_benchmark` example, used for verifying Linux-DSP IPC connectivity.

Communication between the TVM and DSP service tasks occurs via IPC message passing, allowing seamless data flow:
`Audio Input → DSP Pre-processing (if applicable) → TVM Inference → DSP Post-processing (if applicable) → Audio Output`

## Key Features

1. **Runtime model selection:** All five models are compiled into one firmware image. The active model is chosen per IPC message via the `selected_model` field so no firmware rebuild required.

2. **16kHz mono audio:** All models operate on 16kHz, single channel audio input.

3. **Multi-task pipeline:** TVM inference, DSP signal processing and built-in echo service run as independent FreeRTOS tasks communicating via IPC, enabling pipelined execution.

4. **Graceful shutdown:** Full Linux remoteproc lifecycle support. When Linux sends a shutdown notification, all tasks stop cleanly before the firmware halts.

## Steps to Run the Example

### Build the Firmware

- **When using CCS Projects:** Import the system CCS project from
  `examples/edge-ai/tvm/am62dx-evm/system_freertos/system.projectspec`
  (it imports the DSP-side `c75ss0-0_freertos/ti-c7000/example.projectspec` automatically) and build it (see [Using SDK with CCS Projects](../../developer_guides/ccs_projects.md)).

- **When using Makefiles:**

  ```bash
  host# make -s -C examples/edge-ai/tvm/am62dx-evm/c75ss0-0_freertos/ all
  ```

  See [Using SDK with Makefiles](../../developer_guides/makefile_build.md) for more details.

This generates `dsp_edgeai.c75ss0-0.release.strip.out` in `examples/edge-ai/tvm/am62dx-evm/c75ss0-0_freertos/ti-c7000/`.

- **Copy the firmware to the EVM**

  ```bash
  host# scp examples/edge-ai/tvm/am62dx-evm/c75ss0-0_freertos/ti-c7000/dsp_edgeai.c75ss0-0.release.strip.out \
       root@<evm_ip>:/lib/firmware/ti-ipc/am62dxx/dsp_edgeai_c7x_1_release_strip.out
  ```

- **Load the firmware via remoteproc from Linux:**

  ```bash
  root@am62dxx-evm:~# ln -sf /lib/firmware/ti-ipc/am62dxx/dsp_edgeai_c7x_1_release_strip.out /lib/firmware/am62d-c71_0-fw
  root@am62dxx-evm:~# echo start > /sys/class/remoteproc/remoteproc0/state
  ```

### Build the Linux Application on Host PC

The Linux-side application is part of the `rpmsg-dma` repository, which provides the `rpmsg_inference_example` executable and the `libti_rpmsg_dma.so` library.

**Build Steps:**

```bash
host# git clone https://github.com/TexasInstruments/rpmsg-dma.git
host# cd rpmsg-dma
host# source <path to AM62Dx Processor SDK Linux>/linux-devkit/environment-setup
host# export NEO_TVM_PATH=/path/to/neo-tvm
host# cmake -S . -B build
host# cmake --build build
```

This builds:

- `build/example/edge-ai/rpmsg_inference_example` and `build/example/edge-ai/tvm_model_daemon`.
- Copy the artifacts to EVM

  ```bash
  host# scp build/example/edge-ai/rpmsg_inference_example \
     build/example/edge-ai/rpmsg_inference_example root@<evm_ip>:/usr/bin
  ```

:::{note}
These binaries, firmware and other artifacts come prepackaged with the Linux SDK wic image.
:::

### Run the Example on EVM

1. **Run speech enhancement (GCRN):**

   ```bash
   root@am62dxx-evm:~# rpmsg_inference_example \
     /usr/share/tvm_inference/json/pipeline_speech_enhancement.json
   ```

2. **Run audio classification (YAMNet):**

   ```bash
   root@am62dxx-evm:~# rpmsg_inference_example \
     /usr/share/tvm_inference/json/pipeline_audio_classification_yamnet.json
   ```

3. **Run audio classification (VGGish):**

   ```bash
   root@am62dxx-evm:~# rpmsg_inference_example \
      /usr/share/tvm_inference/json/pipeline_audio_classification_vggish.json
   ```

4. **Run audio classification from a live ALSA device:**

   ```bash
   root@am62dxx-evm:~# rpmsg_inference_example \
     /usr/share/tvm_inference/json/pipeline_audio_classification_yamnet.json --device plughw:0,0
   ```

5. **Stop the firmware:**

   ```bash
   root@am62dxx-evm:~# echo stop > /sys/class/remoteproc/remoteproc0/state
   ```

## Sample Output

### Firmware Console Output

```
root@am62dxx-evm:~# cat /sys/kernel/debug/remoteproc/remoteproc0/trace0
[c75ss0]     0.001361s :
[c75ss0]     0.001383s : ===========================================
[c75ss0]     0.001406s :       DSP EdgeAI Firmware
[c75ss0]     0.001423s :       Built: Sep 16 2026 19:05:04
[c75ss0]     0.001443s : ===========================================
[c75ss0]     0.001465s :
[c75ss0]     0.001479s : Cache coherent access to shared memory enabled
[c75ss0]     0.003221s : [TVM] Starting TVM Compute Service
[c75ss0]     0.003328s : [TVM] DSP platform initialized
[c75ss0]     0.003350s : [TVM] TIDL support initialized
[c75ss0]     0.003369s : [COMPUTE] Initializing compute service...
[c75ss0]     0.003395s : [COMPUTE] RPMessage endpoint created: 20
[c75ss0]     0.003426s : [COMPUTE] Announced rpmsg_chrdev on endpoint 20
[c75ss0]     0.003454s : [DLOAD] Dynamic loader initialized, 100 exported symbols
[c75ss0]     0.003483s : [TVM_MODEL] Model manager initialized
[c75ss0]     0.003520s : [SHM_PRINTF] Initialized: buf=00000000ADBF0000 size=65536 text=65520
[c75ss0]     0.003558s : [COMPUTE] Service initialized successfully
[c75ss0]     0.003579s : [TVM] Service ready, entering message loop...
```

## DSP Signal Chain Models

```{toctree}
:maxdepth: 1
:titlesonly:

edge_ai_dsp
edge_ai_dccrn
edge_ai_gtcrn
edge_ai_gcrn
edge_ai_vggish
edge_ai_yamnet
```

## Add New DSP Model

```{toctree}
:maxdepth: 1
:titlesonly:

edge_ai_add_new_model
```

## TVM Inference

```{toctree}
:maxdepth: 1
:titlesonly:

edge_ai_tvm
```

## Memory Management

```{toctree}
:maxdepth: 1
:titlesonly:

edge_ai_memory_map
```

## See Also

[Signal Processing Examples](../examples_signal_processing.rst)
