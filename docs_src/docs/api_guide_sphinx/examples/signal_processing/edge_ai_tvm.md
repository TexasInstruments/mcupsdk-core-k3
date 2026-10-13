# TVM Inference Guide

This document details the TVM or EdgeAI component of the DSP EdgeAI Signal Chain Example.

## TVM Source Tree

The SDK ships a TI-customized TVM tree at `source/tvm/`. It provides sources needed for both host-side model compilation and firmware integration.

### Libraries

| Path | Library | Description |
|------|---------|-------------|
| `source/tvm/src/runtime/contrib/tidl/c7x/7504_am62d/` | `libtvm_crt.a` / `tvm_crt.lib` | TVM C runtime for C75x DSP (AM62D variant) |
| `source/tvm/src/runtime/contrib/tidl/c7x/7504_am62d/` | `libtidl_api.a` / `tidl_api.lib` | TIDL accelerator API for C75x DSP |
| `source/tvm/3rdparty/c7x_tidl_libs/ti_dl/lib/AM62A/dsp/algo/release/` | `tidl_algo.lib`, `tidl_priv.lib` | TIDL DSP algorithm libraries |
| `source/tvm/3rdparty/c7x_mmalib_libs/lib/C7504/release/` | `mmalib_C7504.lib` | C75x MMA (Matrix Multiply Accelerator) libraries |

These libraries are linked into the firmware during build.

### Host-Side Model Compilation

| Path | Description |
|------|-------------|
| `source/tvm/libtvm.so` | TVM host shared library for Python model compilation |
| `source/tvm/libtvm_runtime.so` | TVM runtime shared library |
| `source/tvm/3rdparty/x86_tidl_tools/AM62D/` | TIDL x86 model import tools (`tidl_model_import.out`, etc.) used during compilation |

### TVM Runtime Source

The TVM firmware runtime sources under `source/tvm/src/runtime/ti_dsp/` are compiled directly into the firmware:

| Subdirectory | Description |
|---|---|
| `firmware/c7x/dsp/src/` | `compute_service.c` — RPMessage inference loop; dynamic loader (DLOAD) |
| `firmware/c7x/dsp/src/dmautils/` | DMA utility wrappers for DSP transfers |
| `dma/` | `tvm_dsp_dma.c` — DMA subsystem init/deinit |
| `ffi/` | TVM FFI (function call interface) types and dispatch |
| `container/` | Array containers, storage, and VM builtins |
| `vm/` | TVM virtual machine and storage |
| `registry/` | Packed function registry |
| `platform/c7x/` | C75x platform init (`tvm_dsp_platform_init`) |
| `tidl/` | TIDL allocator bridge (`tidl_support_init`, `ti_mem_manager`) |
| `include/model.h` | Public C++14 `Model` API for loading and running inference |

## TVM Service Overview

The TVM compute service runs as a FreeRTOS task on the C75x DSP (`tvm_service.c`). On startup it calls the following in order:

1. `tvm_dsp_platform_init()` — sets up memory pools and cycle counter (`platform/c7x/`)
2. `tidl_support_init()` — wires the L2 scratch allocator used by TIDL layers (`firmware/c7x/dsp/src/tidl_support.c`)
3. `compute_service_init()` — creates the RPMessage endpoint for Linux IPC (`firmware/c7x/dsp/src/compute_service.c`)
4. `compute_service_run()` — enters the message loop, blocks until shutdown

## Model Execution Flow

The DSP service and TVM compute service are two **independent** FreeRTOS tasks. Both expose separate RPMessage endpoints to Linux and receive messages directly from the Linux application.

**TVM Compute Service**

1. Receives `C7X_MSG_DYN_LOAD` / `C7X_MSG_DYN_UNLOAD` — dynamically loads a compiled TVM ELF module, looks up `tvm_main_create` / `tvm_main_process` / `tvm_main_delete` entry points
2. Receives `C7X_MSG_MODEL_LOAD` / `C7X_MSG_MODEL_UNLOAD` — loads model weights from shared memory via `tvm_model_load_weights()`
3. Receives `C7X_MSG_INFER` / `C7X_MSG_INFER_LARGE` — runs inference by calling `tvm_main_process()`, returns output tensor descriptors to Linux

## Memory Management

1. **Shared Memory**: Input tensors are staged by Linux in shared DDR (`C7X_STAGING_ADDR`) and output tensors are written by the TVM compute service to `C7X_RESULT_ADDR` — both regions are accessible by Linux and the TVM compute service.
2. **L2 Scratch**: `tidl_support_init()` sets up `L2RAM_C7x_1_AUX` (0x7F000000, 240 KB) as the scratch pool for TIDL layers.
3. **Model Storage**: Model weights are loaded via `C7X_MSG_MODEL_LOAD` (Linux stages weights in shared DDR) or from symbols embedded in a dynamically loaded ELF at `DYN_LOAD` time.

::::{only} SOC_AM62DX

## See Also

1. {doc}`DSP Multi-Model Signal Chain <edge_ai_dsp>`
2. {doc}`Adding a New Model <edge_ai_add_new_model>`
3. {doc}`DSP EdgeAI Signal Chain Example <edge_ai_top>`
4. {doc}`Memory Map <edge_ai_memory_map>`


## Additional Resources

For detailed information on TVM compilation, optimization, and integrating a new model:

- [TI TVM User's Guide](https://software-dl.ti.com/codegen/docs/tvm/tvm_tidl_users_guide/index.html)

::::
