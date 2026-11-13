# MCAN Concurrent SMP {#EXAMPLES_DRIVERS_MCAN_CONCURRENT_SMPTEST}

[TOC]

# Introduction

This FreeRTOS SMP sample application demonstrates concurrent CAN FD message transmission and reception in digital loopback mode across all 4 A53 SMP cores using the SAME MCAN driver/hardware instance (`CONFIG_MCAN0`).

The application configures the shared MCAN instance in internal loopback mode with the following configuration:
- CAN FD format with Bit Rate Switch (BRS).
- 64-byte data payload size per CAN FD frame.
- 4 dedicated Standard Message ID filter elements and dedicated Tx and Rx buffer pairs allocated in Message RAM:
  - Task 1: Standard ID `0xC1`, Buffer `0`, Core 0
  - Task 2: Standard ID `0xC2`, Buffer `1`, Core 1
  - Task 3: Standard ID `0xC3`, Buffer `2`, Core 2
  - Task 4: Standard ID `0xC4`, Buffer `3`, Core 3
- A mutex (`Mcan_InstanceMutex`) to serialize controller hardware operations (writing to Tx buffer in Message RAM, triggering transmission requests, and reading received frames from Message RAM) across SMP cores.
- A counting semaphore (`Mcan_DoneSem`) to synchronize the completion of all 4 worker tasks.

The application spawns 4 FreeRTOS SMP tasks, each pinned to a dedicated A53 core using core affinity:
- Task 1 -> Core 0
- Task 2 -> Core 1
- Task 3 -> Core 2
- Task 4 -> Core 3

During execution, each task:
- Prepares a CAN FD frame with a unique seed-generated 64-byte data payload.
- Acquires `Mcan_InstanceMutex` to write the frame into its dedicated Tx buffer in Message RAM.
- Submits a transmission request (`MCAN_txBufAddReq`) and polls until transmission finishes.
- Polls for the loopback message arrival in its dedicated Rx buffer (`MCAN_getNewDataStatus`).
- Clears the new data status flag and reads the received frame from Message RAM (`MCAN_readMsgRam`).
- Releases `Mcan_InstanceMutex`.
- Verifies that the received standard message ID and all 64 data bytes match the transmitted values.
- Signals completion via `Mcan_DoneSem`.

The main task waits for all 4 worker tasks to complete, validates that all tasks reported success, cleans up task and synchronization handles, and prints `"All tests have passed!!"`.

# Supported Combinations {#EXAMPLES_DRIVERS_MCAN_CONCURRENT_SMPTEST_COMBOS}

\cond SOC_AM62X

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER, @VAR_SIP_SK_BOARD_NAME_LOWER, @VAR_SK_LP_BOARD_NAME_LOWER
 Example folder | examples/drivers/mcan/mcan_concurrent_smptest

\endcond

\cond SOC_AM62AX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/mcan/mcan_concurrent_smptest

\endcond

\cond SOC_AM62DX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/mcan/mcan_concurrent_smptest

\endcond

# Steps to Run the Example

\note Create a sync group for cores when running an SMP example in CCS (see \ref SMP_FREERTOS_GUIDE).

- **When using CCS projects to build**, import the CCS project for the required combination
  and build it using the CCS project menu (see \ref CCS_PROJECTS_PAGE).
- **When using makefiles to build**, note the required combination and build using
  make command (see \ref MAKEFILE_BUILD_PAGE)
- Launch a CCS debug session and run the executable, see \ref CCS_LAUNCH_PAGE

# See Also

\ref DRIVERS_MCAN_PAGE

# Sample Output

Shown below is a sample output when the application is run:

\code
[MCAN SMP] Task 4 starting on Core 3 using shared MCAN instance
[MCAN SMP] Task 2 starting on Core 1 using shared MCAN instance
[MCAN SMP] Task 3 starting on Core 2 using shared MCAN instance
[MCAN SMP] Task 1 starting on Core 0 using shared MCAN instance
[MCAN SMP] Task 4 completed 1 transfer successfully on Core 3
[MCAN SMP] Task 2 completed 1 transfer successfully on Core 1
[MCAN SMP] Task 3 completed 1 transfer successfully on Core 2
[MCAN SMP] Task 1 completed 1 transfer successfully on Core 0
All tests have passed!!
\endcode

