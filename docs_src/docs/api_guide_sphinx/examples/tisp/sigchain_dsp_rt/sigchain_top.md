# TISP Real-Time Signal Chain Examples

::::{warning}
**EXPERIMENTAL FEATURE DISCLAIMER:** TISP (Texas Instruments Signal Processing) library and associated examples are currently in experimental versions. These are provided for evaluation and development purposes only. Texas Instruments does not offer official support for TISP at this time. Use at your own discretion.
::::

## Introduction

The TISP (Texas Instruments Signal Processing) Real-Time Signal Chain examples demonstrate audio processing on the C75x DSP core using the TISP middleware library. These examples showcase how to build audio-processing pipelines with various DSP operations and signal routing capabilities.

## TISP Signal Chain Architecture

The TISP middleware provides a framework for constructing signal-processing pipelines on the C75x DSP, where multiple DSP operations are connected sequentially. Each operation (or "node") processes signal data and passes it to the next node in the chain, enabling complex signal transformations in real-time.

Key characteristics of TISP signal chains:
- **Sequential Processing:** Operations execute in a defined order through the chain
- **Optimized for C75x DSP:** Leverages DSP-specific optimizations for real-time signal streaming via AUDIOLIB, DSPLIB, and FFTLIB
- **Modular Node Design:** Individual processing nodes can be configured and combined flexibly
- **Floating-Point Processing:** High-precision 32-bit floating-point operations for signal quality

## Common Architecture

All examples use a dual-core architecture:
- **C75x DSP Core:** Performs intensive signal-processing computations and configuring the McASP
- **R5F Core:** Handles codec configuration and IPC communication
- **A53 Core:** Runs Linux OS for system control and user interface
- **Audio I/O:** McASP with UDMA places and reads data to and from L2SRAM of the C75x DSP  for real-time, low-latency, high-throughput audio processing
- **Triple buffering:** Input and output are triple buffered for streaming data and processing the same in parallel
- **Sampling rate:** 48kHz
- **Block Size:** 64


All signal chains follow a common pattern:

**Audio Input → Type Conversion (int32→float) → [Processing Nodes] → Type Conversion (float→int32) → Audio Output**

Type conversions enable high-precision floating-point processing while maintaining compatibility with hardware audio interfaces.

## Signal Chain Examples Overview

The following examples demonstrate TISP signal chains.

### 1. Cascade Biquad Parametric EQ

[Cascade Biquad Parametric EQ](sigchain_biquad_cascade.md)

**Complexity:** Simple (3 processing nodes)

A straightforward parametric equalization example demonstrating 3-stage cascade biquad filtering.

**Signal Chain:**
```
Input (8-ch, int32) → TypeConv → CascadeBiquad (3-stage EQ) → TypeConv → Output (8-ch, int32)
```

**Key Features:**
- 3-stage parametric EQ using cascade biquad filters
- Multi-channel processing
- Configurable filter coefficients

::::{only} SOC_AM62DX
### Cascade Biquad Parametric EQ (Linux)

[Cascade Biquad Parametric EQ (Linux)](sigchain_biquad_linux_example.md)

**Complexity:** Simple (3 processing nodes)

Linux-integrated version of the cascade biquad parametric EQ with DSP-Linux communication and real-time control.

**Signal Chain:**
```
Input (8-ch, int32) → TypeConv → CascadeBiquad (3-stage EQ) → TypeConv → Output (8-ch, int32)
```

**Key Features:**
- 3-stage parametric equalization using cascade biquad filters
- Linux-DSP communication via rpmsg-dma framework
- Real-time EQ on/off control from Linux
::::

## Getting Started

### Building and Running

All examples use CCS projects or Makefiles and run on dual-core architecture (C75x DSP + R5F). Refer to individual example documentation for detailed build instructions, hardware requirements, and configuration parameters.

### Input Audio and Monitor the output
In the examples, the input is a chirp played from Audacity whose spectrum is as shown below.

::::{only} SOC_AM62DX
```{figure} ../../../images/am62dx/TISP_input_chirp_spectrum.png
:align: center
:width: 1000px

**Input spectrum of chirp signal from Audacity**
```
::::

The Audio I/O configuration is as shown below:
   - Input audio stream into stereo jacks J2 and/or J1
     - J2 top:  channels 0 and 4
     - J2 bottom: channels 1 and 5
     - J1 top: channels 2 and 6
     - J1 bottom: channels 3 and 7
   - Output audio stream monitored via stereo jacks J3 and/or J4
     - J3 top:  channels 0 and 4
     - J3 bottom: channels 1 and 5
     - J4 top: channels 2 and 6
     - J4 bottom: channels 3 and 7

## See Also

- [Cascade Biquad Parametric EQ](sigchain_biquad_cascade.md)
::::{only} SOC_AM62DX
- [Cascade Biquad Parametric EQ (Linux)](sigchain_biquad_linux_example.md)
::::
