# UDMA Concurrent SMP {#EXAMPLES_DRIVERS_UDMA_CONCURRENT_SMPTEST}

[TOC]

# Introduction

This FreeRTOS SMP sample application demonstrates concurrent block-copy channels configured and executed across 4 A53 SMP cores using the SAME UDMA driver instance with semaphore and mutex synchronization.

Unlike the shared channel example, each task configures and executes its own independent BCDMA block-copy channel on the shared UDMA driver instance.
The application utilizes:
- A mutex (`Udma_InstanceMutex`) to protect shared UDMA driver instance channel open (`Udma_chOpen`) and close (`Udma_chDisable`/`Udma_chClose`) operations, ensuring thread-safe channel allocation across SMP cores.
- A counting semaphore (`Udma_DoneSem`) to synchronize the completion of all 4 SMP tasks.

The application spawns 4 FreeRTOS SMP tasks, each pinned to a core using core affinity:
- Task 1 -> Core 0
- Task 2 -> Core 1
- Task 3 -> Core 2
- Task 4 -> Core 3

Each task performs the following sequence concurrently:
- Safely opens its own block-copy channel on the shared UDMA instance under mutex protection.
- Configures TX and RX parameters and enables the channel.
- Prepares its dedicated Type 15 Transfer Record (TR15) TRPD for a 1D block transfer.
- Submits the TRPD to its channel Free Queue (FQ) ring and polls its Completion Queue (CQ) ring for transfer completion concurrently with other cores.
- Invalidates cache for data coherency and verifies that the destination buffer matches the pattern written to the source buffer.
- Disables and closes its channel safely under mutex protection.
- Signals the counting semaphore (`Udma_DoneSem`).

The main task waits for all 4 tasks to signal completion via the counting semaphore and verifies that all tasks succeeded.

# Supported Combinations {#EXAMPLES_DRIVERS_UDMA_CONCURRENT_SMPTEST_COMBOS}

\cond SOC_AM62X

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER, @VAR_SK_LP_BOARD_NAME_LOWER, @VAR_SIP_SK_BOARD_NAME_LOWER
 Example folder | examples/drivers/udma/udma_concurrent_smptest

\endcond

\cond SOC_AM62AX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/udma/udma_concurrent_smptest

\endcond

\cond SOC_AM62DX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/udma/udma_concurrent_smptest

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
[UDMA SMP] Starting Example: Concurrent Channels on Same UDMA Instance
[UDMA SMP] Task 2 starting on Core 1 using shared UDMA instance
[UDMA SMP] Task 3 starting on Core 2 using shared UDMA instance
[UDMA SMP] Task 4 starting on Core 3 using shared UDMA instance
[UDMA SMP] Task 1 starting on Core 0 using shared UDMA instance
[UDMA SMP] Task 2: Data transfer verified successfully
[UDMA SMP] Task 3: Data transfer verified successfully
[UDMA SMP] Task 4: Data transfer verified successfully
[UDMA SMP] Task 1: Data transfer verified successfully
All tests have passed!!
\endcode

