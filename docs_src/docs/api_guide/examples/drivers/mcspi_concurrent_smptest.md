# MCSPI Concurrent SMP {#EXAMPLES_DRIVERS_MCSPI_CONCURRENT_SMPTEST}

[TOC]

# Introduction

This FreeRTOS SMP sample application demonstrates concurrent loopback transfers across all 4 A53 SMP cores using the SAME MCSPI driver/hardware instance (`CONFIG_MCSPI0`).

The application opens the shared MCSPI driver instance via SysConfig (`gMcspiHandle[CONFIG_MCSPI0]`) configured in blocking mode with internal pad-level loopback. It sets up synchronization primitives:
- A mutex (`Mcspi_InstanceMutex`) to serialize access to the shared MCSPI driver instance and channel, ensuring atomic SPI transfer operations across SMP cores.
- A counting semaphore (`Mcspi_DoneSem`) to synchronize worker task completion across all 4 SMP cores.

The application spawns 4 FreeRTOS SMP tasks, each pinned to a dedicated A53 core using core affinity:
- Task 1 -> Core 0
- Task 2 -> Core 1
- Task 3 -> Core 2
- Task 4 -> Core 3

Each task performs a 64-byte loopback data transfer:
- Populates its dedicated TX buffer with a unique pattern generated from its pattern seed.
- Prepares an `MCSPI_Transaction` structure with 8-bit data size, chip select control (`csDisable = TRUE`), buffer pointers, and transfer length.
- Acquires `Mcspi_InstanceMutex` to safely serialize hardware access to the shared MCSPI controller.
- Calls `MCSPI_transfer()` to execute the blocking loopback transfer.
- Releases `Mcspi_InstanceMutex` immediately following transfer completion.
- Compares the received data in its RX buffer against the transmitted pattern.
- Signals completion via `Mcspi_DoneSem`.

The main task waits for all 4 worker tasks via `Mcspi_DoneSem`, asserts that all tasks succeeded, cleans up task and synchronization handles, and prints `"All tests have passed!!"`.

# Supported Combinations {#EXAMPLES_DRIVERS_MCSPI_CONCURRENT_SMPTEST_COMBOS}

\cond SOC_AM62X

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER, @VAR_SIP_SK_BOARD_NAME_LOWER, @VAR_SK_LP_BOARD_NAME_LOWER
 Example folder | examples/drivers/mcspi/mcspi_concurrent_smptest

\endcond

\cond SOC_AM62AX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/mcspi/mcspi_concurrent_smptest

\endcond

\cond SOC_AM62DX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/mcspi/mcspi_concurrent_smptest

\endcond

# Steps to Run the Example

\note Create a sync group for cores when running an SMP example in CCS (see \ref SMP_FREERTOS_GUIDE).

- **When using CCS projects to build**, import the CCS project for the required combination
  and build it using the CCS project menu (see \ref CCS_PROJECTS_PAGE).
- **When using makefiles to build**, note the required combination and build using
  make command (see \ref MAKEFILE_BUILD_PAGE)
- Launch a CCS debug session and run the executable, see \ref CCS_LAUNCH_PAGE

# See Also

\ref DRIVERS_MCSPI_PAGE

# Sample Output

Shown below is a sample output when the application is run:

\code
[MCSPI SMP] Task 2 starting on Core 1 using shared MCSPI instance
[MCSPI SMP] Task 3 starting on Core 2 using shared MCSPI instance
[MCSPI SMP] Task 4 starting on Core 3 using shared MCSPI instance
[MCSPI SMP] Task 1 starting on Core 0 using shared MCSPI instance
[MCSPI SMP] Task 2 completed 1 transfer successfully on Core 1
[MCSPI SMP] Task 3 completed 1 transfer successfully on Core 2
[MCSPI SMP] Task 4 completed 1 transfer successfully on Core 3
[MCSPI SMP] Task 1 completed 1 transfer successfully on Core 0
All tests have passed!!
\endcode

