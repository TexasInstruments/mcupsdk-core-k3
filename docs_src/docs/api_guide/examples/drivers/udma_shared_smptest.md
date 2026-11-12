# UDMA Shared SMP {#EXAMPLES_DRIVERS_UDMA_SHARED_SMPTEST}

[TOC]

# Introduction

This FreeRTOS SMP sample application demonstrates a single shared block-copy channel on the SAME UDMA driver instance accessed concurrently by 4 SMP tasks across A53 cores with mutex protection and semaphore synchronization.

The application initializes the UDMA driver instance and opens a single shared BCDMA block-copy transfer channel. It also initializes synchronization primitives:
- A mutex (`Udma_InstanceMutex`) to serialize channel access (TRPD submission and completion queue polling) across cores.
- A counting semaphore (`Udma_DoneSem`) to synchronize the completion of all 4 SMP tasks.

The application spawns 4 FreeRTOS SMP tasks, with each task pinned to an A53 core using core affinity:
- Task 1 -> Core 0
- Task 2 -> Core 1
- Task 3 -> Core 2
- Task 4 -> Core 3

Each task uses dedicated source, destination, and TRPD buffers placed in the DDR UDMA memory section (`.udma_buffer_ddr`).

During execution:
- Each task acquires the instance mutex to gain exclusive access to the shared channel.
- Prepares a Type 15 Transfer Record (TR15) TRPD for a block-copy transfer from source to destination buffer.
- Submits the TRPD to the shared Free Queue (FQ) ring and polls the Completion Queue (CQ) ring for transfer completion.
- Invalidates cache for data coherency and verifies that the destination buffer matches the source pattern.
- Releases the mutex so other tasks can use the channel.
- Signals the completion semaphore (`Udma_DoneSem`).

Once all 4 tasks finish and the main task verifies that all tasks completed successfully, the shared channel is disabled and closed.

# Supported Combinations {#EXAMPLES_DRIVERS_UDMA_SHARED_SMPTEST_COMBOS}

\cond SOC_AM62X

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER, @VAR_SK_LP_BOARD_NAME_LOWER, @VAR_SIP_SK_BOARD_NAME_LOWER
 Example folder | examples/drivers/udma/udma_shared_smptest

\endcond

\cond SOC_AM62AX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/udma/udma_shared_smptest

\endcond

\cond SOC_AM62DX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/udma/udma_shared_smptest

\endcond

# Steps to Run the Example

\note Create a sync group for cores when running an SMP example in CCS (see \ref SMP_FREERTOS_GUIDE).

- **When using CCS projects to build**, import the CCS project for the required combination
  and build it using the CCS project menu (see \ref CCS_PROJECTS_PAGE).
- **When using makefiles to build**, note the required combination and build using
  make command (see \ref MAKEFILE_BUILD_PAGE)
- Launch a CCS debug session and run the executable, see \ref CCS_LAUNCH_PAGE

# See Also

\ref DRIVERS_UDMA_PAGE

# Sample Output

Shown below is a sample output when the application is run:

\code
[UDMA SMP] Starting Example: Shared Channel on Same UDMA Instance
[UDMA SMP] Task 2 starting on Core 1
[UDMA SMP] Task 3 starting on Core 2
[UDMA SMP] Task 4 starting on Core 3
[UDMA SMP] Task 1 starting on Core 0
[UDMA SMP] Task 2: Shared channel data transfer verified successfully!
[UDMA SMP] Task 3: Shared channel data transfer verified successfully!
[UDMA SMP] Task 4: Shared channel data transfer verified successfully!
[UDMA SMP] Task 1: Shared channel data transfer verified successfully!
All tests have passed!!
\endcode

