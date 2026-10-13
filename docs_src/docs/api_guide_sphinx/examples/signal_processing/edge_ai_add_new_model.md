# Adding a New Model Signal Chain

:::{admonition} Warning
**EXPERIMENTAL FEATURE DISCLAIMER:** This example and the underlying TISP library are experimental and provided for evaluation purposes only. Texas Instruments does not offer official support for this at this time.
:::

## Introduction

This page is a developer guide for integrating **a new model** into the edge-ai firmware, following the same pattern as the models already integrated (DCCRN, GTCRN, GCRN, VGGish, YAMNet -- see [Edge AI: TVM + DSP Multi-Model Signal Chain](edge_ai_top.md)). These steps are the same regardless of how many models already exist -- each new model is just one more entry in the `ModelId` enum and one more `case` in the dispatcher's `switch`. This page only covers wiring in the **TISP STFT/ISTFT (or log-mel) signal chain scaffolding** around a model -- compiling and integrating the model's own TVM inference graph is a separate step and is out of scope here (see [Step 7](#step-7-integrate-the-compiled-tvm-model-artifact-out-of-scope-here)).

Throughout this page, `NEWMODEL`/`newmodel` is a placeholder for your model's name -- substitute it following the exact casing convention the existing models use: `MODEL_NEWMODEL` (uppercase, in the enum), `models/newmodel/` and `stft_signal_chain_newmodel.*` (lowercase, for directories/files/functions), `StftSignalChainNEWMODEL` (uppercase suffix, for the class), and `kNewmodelOps` (capitalized, for the static ops-table variable) -- e.g. for DCCRN this is `MODEL_DCCRN`, `models/dccrn/`, `StftSignalChainDCCRN`, `kDccrnOps`.

## How Model Dispatch Works

All models are compiled into one firmware image and selected at **runtime**, not build time, via three pieces that fit together:

- `common/model_config.h` -- defines the `ModelId` enum (currently `MODEL_DCCRN=0` through `MODEL_YAMNET=4`, with `MODEL_COUNT` always one past the last entry) and the shared `stft_istft_msg.selected_model` IPC field that picks the active model.

- `common/signal_chain_dispatch.h`/`.cpp` -- maps a `ModelId` to that model's `SignalChainOps` function-pointer table via a `switch` statement in `signal_chain_get_ops()`.

- `common/models/<model>/stft_signal_chain_<model>.cpp` -- each model builds its own `SignalChainOps` table (in its own translation unit, so its static buffers/macros stay privately scoped) and exposes it through one `extern "C" const SignalChainOps *<model>_get_ops(void)` function.

Adding a model means creating one of these per-model translation units and adding one line to the dispatcher's `switch`.

## Step-by-Step

### Step 1: Register a new ModelId

In `examples/edge-ai/tvm/common/model_config.h`, the existing enum explicitly assigns a literal number to every entry, including `MODEL_COUNT` (it does not rely on C's implicit auto-increment) -- match that style: insert the new entry **immediately before** `MODEL_COUNT`, give it the next unused number, and bump `MODEL_COUNT` to one past it. This is the same edit regardless of how many models already exist. Also update the header's model-list comment block for consistency. For example, adding one more model after today's five:

```c
typedef enum {
    MODEL_DCCRN    = 0,
    MODEL_GTCRN    = 1,
    MODEL_GCRN     = 2,
    MODEL_VGGISH   = 3,
    MODEL_YAMNET   = 4,
    MODEL_NEWMODEL = 5,    /* <-- new entry, inserted before MODEL_COUNT */
    MODEL_COUNT    = 6     /* <-- bumped to one past the new entry */
} ModelId;
```

### Step 2: Create the model's memory-map header

Create `examples/edge-ai/tvm/common/models/<model>/TISP_<model>_signal_chain_memory_map.hpp`. Use an existing model's header as a template -- pick a **reconstruction-style** model (DCCRN/GTCRN/GCRN: has an ISTFT synthesis stage) or an **analysis-only** model (VGGish/YAMNet: log-mel feature output, no synthesis) depending on what the new model needs. At minimum, define:

- Core STFT parameters: `<MODEL>_FS_HZ`, `_NUM_CHANNELS`, `_FFT_SIZE`, `_HOP_SIZE`, `_WINDOW_LENGTH`, `_WINDOW_TYPE`, `_WINDOW_ALIGN`, `_WINDOW_PERIODIC`, `_ONESIDED`, `_IS_INTERLEAVED`, `_INPUT_SAMPLES`.

- Derived sizes: `_NUM_BINS`, `_NUM_WINDOWS`, `_MODEL_ELEMS`, `_OUTPUT_SAMPLES`, `_STFT_SCRATCH_ELEMS` (and `_ISTFT_SCRATCH_ELEMS`/`_SPEC_ELEMS` for reconstruction-style models), `_STFT_STATE_BYTES` (and `_ISTFT_OLA_BYTES`).

- For analysis-only (log-mel) models additionally: mel-bin count, `fmin`/`fmax`, mel scale, mel norm, a power/magnitude exponent, and a log epsilon. Naming isn't fully consistent between the two existing analysis-only models -- VGGish uses `VGGISH_power`/`VGGISH_log`, YAMNet uses `YAMNET_POWER`/`YAMNET_LOG_EPS` -- so follow whichever one you're using as your template rather than assuming one canonical macro name.

:::{admonition} Caution
Several of the existing headers have **stale comments on the derived macros** that don't match what the macro actually computes (confirmed while writing these docs -- e.g. DCCRN's `DCCRN_TOTAL_SAMPLES` comment claims 600 samples while the expression `DCCRN_INPUT_SAMPLES * DCCRN_NUM_BLOCKS` evaluates to 100). When documenting or reasoning about your new model's parameters, always trust the macro's actual arithmetic (and cross-check against `_NUM_WINDOWS`), never the inline comment alone.
:::

### Step 3: Declare the class interface

Create `examples/edge-ai/tvm/common/models/<model>/stft_signal_chain_<model>.hpp`. Follow `models/dccrn/stft_signal_chain_dccrn.hpp` for a reconstruction-style model:

```c
class StftSignalChainNEWMODEL
{
public:
    void *create_pre_graph(int16_t *input_addr);
    void *create_post_graph(float *model_out);

    int32_t execute_pre_graph(void *pre_graph, int16_t *input_addr);
    int32_t execute_post_graph(void *post_graph, float *input_addr);

    void delete_pre_graph(void *pre_graph);
    void delete_post_graph(void *post_graph);
};
```

For an **analysis-only** model (no synthesis stage), omit the four `*_post_graph` methods entirely -- follow `models/vggish/stft_signal_chain_vggish.hpp`, which only declares `create_pre_graph`, `execute_pre_graph`, and `delete_pre_graph`.

### Step 4: Implement the signal chain

Create `examples/edge-ai/tvm/common/models/<model>/stft_signal_chain_<model>.cpp`. This is the bulk of the work; follow the closest existing model file line-by-line:

1. **Buffer roles and arena specs** -- define a `<MODEL>_STFT_IDX_*` enum for each buffer role (typeconv, window, state, scratch, output, ...), an `ArenaBufferSpec` array sized to match, and a `SignalChainArenaState` instance. Repeat for `<MODEL>_ISTFT_IDX_*` if the model has a synthesis stage.

   :::{admonition} Caution
   All models share one **fixed 1 MB DDR arena** (`DDR_C7X_1_CUSTOM_STFT`, `ORIGIN = 0x99700000`, `LENGTH = 0x00100000` in `linker.cmd`, exposed as `__CUSTOM_STFT_MEM_START`). `signal_chain_arena_ensure()` partitions this region from your `ArenaBufferSpec` table on first use and returns `false` if a spec doesn't fit. Keep your new model's total buffer footprint in mind -- it shares this same 1 MB region with whichever other model was last active.

   This sharing only works because of a few rules the firmware follows -- keep these in mind for your new model too:

   - Only one model runs at a time, and only one stream is processed at a time, so only one model's buffers are ever live in the arena.
   - The firmware switches models as soon as it sees a different `selected_model` in an incoming message -- it does not wait for the current stream to finish, so the host must not change models mid-stream.
   - Before switching, `stft_deinit()` deletes the old model's graphs and resets its arenas so the new model starts with a clean slate.
   - STFT/ISTFT history (state, overlap-add) is cleared only when a model is (re)activated, not on every message -- so it keeps its history through a stream and clears again when the model restarts.
   - If a buffer allocation fails, the host only sees a generic error; the real reason is only visible in the DSP-side debug log.
   - This 1 MB arena is only for STFT/ISTFT scratch buffers -- it never holds model weights or tensors, and the Deinterleave/MatTrans utility code never uses it either.
   :::

2. **`create_pre_graph(int16_t *input_addr)`** -- call `signal_chain_arena_ensure()`, generate the analysis window with `TISP::windowGen<float>()` (and, for log-mel models, the filterbank with `TISP::melFbankGen<float>()`), clear the STFT state buffer, then build a `TISP::opVec`:
   - Reconstruction-style: `TISP::AUDIOLIB::TypeConversion<int16_t,float>` (i16->f32) followed by `TISP::AUDIOLIB::Stft<float>`.
   - Analysis-only: `TISP::AUDIOLIB::TypeConversion<int16_t,float>` followed by `TISP::AUDIOLIB::LogMelSpectrum<float>`. See `models/vggish/stft_signal_chain_vggish.cpp`'s `create_pre_graph` for the exact `LogMelSpectrum` constructor argument order.

3. **`create_post_graph(float *model_out)`** (reconstruction-style only) -- generate the synthesis window, clear the OLA buffer, build a `TISP::opVec` of `TISP::AUDIOLIB::Istft<float>` followed by `TISP::AUDIOLIB::TypeConversion<float,int16_t>` (f32->i16).

4. **`execute_pre_graph`/`execute_post_graph`** -- bind the input address via `TISP::SetAddr_t`/`setAddr(..., TISP::kAddrModeIn)` on node 0, then call `TISP::execute::graph(graph)`. This is identical boilerplate across every existing model -- copy it verbatim.

5. **`delete_pre_graph`/`delete_post_graph`** -- `delete static_cast<TISP::opVec *>(graph)`.

6. **Runtime dispatch glue** at the bottom of the file:
   - A static `StftSignalChainNEWMODEL` instance and C-linkage trampoline functions (`newmodel_create_pre_graph`, etc.) that forward to it.
   - `newmodel_get_preprocess_buf()` / `newmodel_get_postprocess_buf()` returning the relevant arena buffer address (`NULL` for `get_postprocess_buf` on analysis-only models, since there is no post-model buffer).
   - `newmodel_reset_arenas()` calling `signal_chain_arena_reset_ready()` on each arena used.
   - A static `ModelConfig` (`input_samples`, `model_elems`, `output_samples`, `batch_n` -- `batch_n` caps how many frames one IPC message may request; see its use in `stft_istft_handler.cpp`'s `handle_stft_analyze`).
   - A static `SignalChainOps` table (e.g. `kNewmodelOps`) wiring all of the above together, with `create_post_graph`/`execute_post_graph`/`delete_post_graph`/`get_postprocess_buf` set to `NULL` for analysis-only models.
   - `extern "C" const SignalChainOps *newmodel_get_ops(void) { return &kNewmodelOps; }`.

### Step 5: Register with the dispatcher

In `examples/edge-ai/tvm/common/signal_chain_dispatch.cpp`, add the forward declaration and the new `case`:

```c
extern "C" const SignalChainOps *newmodel_get_ops(void);   /* <-- new declaration */

const SignalChainOps *signal_chain_get_ops(ModelId id)
{
    switch (id) {
        case MODEL_DCCRN:    return dccrn_get_ops();
        case MODEL_GTCRN:    return gtcrn_get_ops();
        case MODEL_GCRN:     return gcrn_get_ops();
        case MODEL_VGGISH:   return vggish_get_ops();
        case MODEL_YAMNET:   return yamnet_get_ops();
        case MODEL_NEWMODEL: return newmodel_get_ops();     /* <-- new case */
        default:             return nullptr;
    }
}
```

**How it is called at runtime:** The Linux host sends a `stft_istft_msg` IPC message to RPMsg endpoint 13 with `selected_model = 5` (the new model's `ModelId`). On the DSP, `stft_analyze_handler()` in `stft_istft_handler.cpp` calls `select_active_model(req->selected_model)`, which calls `signal_chain_get_ops(MODEL_NEWMODEL)` — returning `&kNewmodelOps`. The handler then uses the ops table to call `create_pre_graph()`, `execute_pre_graph()`, and (for reconstruction-style models) `execute_post_graph()` on each audio frame.

### Step 6: Wire the new source into both build systems

The CCS project and the command-line makefile are **independently maintained** -- both explicitly enumerate every model file, so both need editing (there is no wildcard/glob picking new files up automatically):

- **CCS**: `examples/edge-ai/tvm/am62dx-evm/c75ss0-0_freertos/ti-c7000/example.projectspec` -- add `-I${MCU_PLUS_SDK_PATH}/examples/edge-ai/tvm/common/models/<model>` to `compilerBuildOptions`, and a `<file path="../../../common/models/<model>/stft_signal_chain_<model>.cpp" .../>` entry alongside the other models' entries.

- **Makefile**: `examples/edge-ai/tvm/am62dx-evm/c75ss0-0_freertos/ti-c7000/makefile` -- three variables need updating:

1. `FILES_cpp_common` -- add `stft_signal_chain_<model>.cpp` alongside the other model `.cpp` entries.
2. `FILES_PATH_cpp_common` -- add `$(MCU_PLUS_SDK_PATH)/examples/edge-ai/tvm/common/models/<model>` so the compiler can locate the `.cpp` file.
3. `INCLUDES_common` -- add `-I${MCU_PLUS_SDK_PATH}/examples/edge-ai/tvm/common/models/<model>` so the compiler can resolve the model's header includes.

### Step 7: Integrate the compiled TVM model artifact

The signal chain built above only prepares model input frames and reconstructs output -- it does not itself contain the model's trained weights or inference graph. Wiring in the actual TVM-compiled model (`tvm_model.c`/`model.cpp`, the TVM C7x runtime) is a separate integration. See {doc}`TVM Inference Guide <edge_ai_tvm>` for details.

### Step 8: Build and validate

```bash
host# make -s -C examples/edge-ai/tvm/am62dx-evm/c75ss0-0_freertos/ all
```

Confirm the new `.cpp` appears in the compile log and the build finishes with a linked `dsp_edgeai.release.out` and a packaged `dsp_edgeai_system.release.appimage`. Also update the `selected_model` value comment in `common/stft_istft_handler.h` (lists the valid `ModelId` range) so it stays accurate for the next person reading it.

## Files Touched -- Quick Reference

| File | Change |
|---|---|
| `common/model_config.h` | New `ModelId` enum value (before `MODEL_COUNT`) |
| `common/models/<model>/TISP_<model>_signal_chain_memory_map.hpp` | New file: STFT/log-mel parameters |
| `common/models/<model>/stft_signal_chain_<model>.hpp` | New file: class interface |
| `common/models/<model>/stft_signal_chain_<model>.cpp` | New file: signal chain + `SignalChainOps` table |
| `common/signal_chain_dispatch.cpp` | New `extern` declaration + `switch` case |
| `am62dx-evm/c75ss0-0_freertos/ti-c7000/example.projectspec` | New `-I` path + `<file>` entry |
| `am62dx-evm/c75ss0-0_freertos/ti-c7000/makefile` | New include path + `FILES_cpp_common` entry |
| `common/stft_istft_handler.h` | Update `selected_model` range comment |
