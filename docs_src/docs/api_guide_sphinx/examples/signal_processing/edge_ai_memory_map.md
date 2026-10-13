# Memory Map

This page documents the memory layout for the DSP EdgeAI example on AM62DX, including both L2SRAM and DDR memory partitions, constraints, and how to modify the memory map if needed.

## L2SRAM Memory Map

The C75x DSP has on-chip L2SRAM used for fast scratch and heap memory:

| Partition | Start Address | Size | Description |
|-----------|---------------|------|-------------|
| L2SRAM | 0x7E000000 | 1024 KB | General L2SRAM |
| L2RAM_C7x_1_AUX | 0x7F000000 | 240 KB | L2SRAM for TVM scratch pool |
| L2RAM_C7x_1_AUX_AS_L1 | 0x7F03C000 | 16 KB | L2 as L1 cache for C75x |

## Current DDR Memory Map

The following table shows the current DDR memory map used in the DSP EdgeAI example:

| Partition | Start Address | Size | Description |
|-----------|---------------|------|-------------|
| DDR0_RESERVED | 0x80000000 | 416768 KB | Reserved for A53 Linux |
| C7X_IPC_D | 0x99800000 | 1024 KB | DDR for C75x DSP IPC with Linux |
| C7X_BOOT_D | 0x99A00000 | 1 KB | DDR for C75x boot section |
| C7X_VECS_D | 0x99C00000 | 16 KB | DDR for C75x vector table |
| C7X_CIO_MEM | 0x99C10000 | 4 KB | DDR for C75x CIO memory |
| C7X_DDR_SPACE | 0x99C11000 | 12220 KB | DDR for C75x code/data (text, bss, const, etc.) |
| DDR_IPC_RESOURCE_TABLE_LINUX | 0x99900000 | 1 KB | DDR for C75x resource table |
| DDR_IPC_TRACE_LINUX | 0x99900400 | 1023 KB | DDR for IPC trace buffer |
| DDR_C7X_1_CUSTOM_STFT | 0x99700000 | 1024 KB | DDR for C75x custom STFT/ISTFT buffers and TISP node/twiddle/handle arenas |
| DDR_LOG_SHM_MEM | 0xA1000000 | 256 KB | DDR for remote core logging |
| DDR_IPC_VRING_RTOS | 0xA0400000 | 3072 KB | DDR for RTOS IPC VRINGs |
| DDR_SHARED_MEM | 0xA3000000 | 176128 KB | DDR for shared memory buffers (model I/O, tensors) |
| DDR_C7X_1_LOCAL_HEAP_NON_CACHEABLE | 0xB0000000 | 16384 KB | DDR for C75x non-cacheable local heap |
| DDR_C7X_1_SCRATCH_NON_CACHEABLE | 0xB1000000 | 16384 KB | DDR for C75x non-cacheable scratch memory |
| DDR_C7X_1_PERSISTENT_HEAP | 0xB2000000 | 114688 KB | DDR for C75x cacheable persistent heap |
| DDR_C7X_1_SCRATCH_HEAP | 0xB9000000 | 114688 KB | DDR for C75x cacheable scratch heap |

## Memory Partitions and Constraints

The table below shows the various DDR memory partitions and their constraints:

| Partition | Constraints | Description |
|-----------|-------------|-------------|
| C7x <-> Linux IPC shared region | MUST be 1MB aligned<br>MUST be non-cached on C7x and Linux | Used for IPC between C7x DSP and Linux |
| C7x code/data | Cached on C7x | Used for holding code/data for C7x DSP |
| RTOS IPC shared region | MUST be 16MB aligned<br>MUST be at least 16MB<br>MUST be multiple of 16MB<br>MUST be non-cached on all RTOS CPUs | Used for IPC between RTOS CPUs |
| Shared Memory (TVM/Models) | MUST be cacheable<br>Sufficient size for model artifacts and I/O buffers | Used for TVM model storage, input/output feature maps, and intermediate tensors |

## Memory Usage by Components

### DSP EdgeAI Firmware

- **DSP Code/Data**: 12220 KB (C7X_DDR_SPACE)

  - Signal processing library code (TISP STFT/ISTFT)

  - TVM runtime library

  - Task stacks and static data structures

  - Model artifacts and code

- **Shared Memory**: 176128 KB (DDR_SHARED_MEM)

  - TVM model inference I/O buffers

  - Input/output feature tensors

  - IPC message buffers between DSP service and TVM compute service

  - Intermediate computation buffers

- **Heap Memory**:

  - Persistent Heap: 114688 KB (DDR_C7X_1_PERSISTENT_HEAP)

  - Scratch Heap: 114688 KB (DDR_C7X_1_SCRATCH_HEAP)

  - Non-cacheable Heap: 16384 KB (DDR_C7X_1_LOCAL_HEAP_NON_CACHEABLE)

  - Used for runtime allocations, audio buffers, task heaps

### TVM Model Storage

TVM models are compiled for the `c75ss0-0` target and stored in the firmware binary:
1. Models are embedded in the `.rodata` section during link-time
2. At runtime, TVM loads model metadata and kernels into memory
3. Model I/O tensors are allocated in shared memory

## Modifying the Memory Map

If you need to adjust the memory map (e.g., to add more heap space or adjust IPC regions):

### 1. Identify the Linker Command File

The linker command file for the DSP is typically located at:
```
examples/edge-ai/tvm/am62dx-evm/c75ss0-0_freertos/ti-c7000/linker.cmd
```

### 2. Update Memory Sections

Modify the memory section definitions in the linker command file. For example, to increase the persistent heap size:

```
MEMORY
{
    DDR_C7X_1_PERSISTENT_HEAP ( RWIX ) : ORIGIN = 0xB2000000 , LENGTH = 0x08000000  /* 128 MB */
    DDR_C7X_1_SCRATCH_HEAP    ( RWIX ) : ORIGIN = 0xBA000000 , LENGTH = 0x06000000  /* 96 MB */
    /* Adjust other sections accordingly to avoid overlap */
}
```

### 3. Rebuild the Firmware

After making changes, rebuild the firmware:

```bash
host# make -s -C examples/edge-ai/tvm/am62dx-evm/c75ss0-0_freertos/ all
```

### 4. Test the Build

Verify that:
1. Build completes without memory overlap errors
2. DSP firmware loads correctly
3. Models initialize without allocation failures

## Important Notes

1. **Address Space**: All DDR partitions MUST be in the 32-bit address space starting with `0x80000000` or higher
2. **Alignment**: IPC regions must follow alignment constraints to ensure proper cache coherency
3. **Model Size**: Ensure sufficient space in shared memory for all TVM models you plan to use
4. **Runtime Overhead**: Leave some buffer (10-20%) in heap allocations for runtime flexibility
5. **Debugging**: Use the DDR memory map visualization in CCS to verify partitions don't overlap

::::{only} SOC_AM62DX

## See Also

- {doc}`DSP Multi-Model Signal Chain <edge_ai_dsp>`

- {doc}`TVM Inference Guide <edge_ai_tvm>`

- [Linker Command File Documentation](../../developer_guides/makefile_build.md)

::::
