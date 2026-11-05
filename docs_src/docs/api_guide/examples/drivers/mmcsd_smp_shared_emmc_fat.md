# MMCSD SMP Shared eMMC FAT Example {#EXAMPLES_DRIVERS_MMCSD_SMP_SHARED_EMMC_FAT}

[TOC]

# Introduction

This example validates concurrent file I/O on one eMMC FAT volume using
FreeRTOS SMP. Two worker tasks, pinned to A53 cores 0 and 1, use separate
files on the same volume. An application mutex serializes each write,
read, and verify sequence because the FreeRTOS+FAT locking hooks used by
this SDK are no-ops.

The example checks the volume and creates and formats a 128 MiB FAT
partition if it is missing, inconsistent, or has less than 1 MiB of free
space. Each task reports its core and per-iteration latency, including time
spent waiting for the mutex.

# Supported Combinations

\cond SOC_AM62X

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Boards         | @VAR_BOARD_NAME_LOWER, @VAR_SIP_SK_BOARD_NAME_LOWER, @VAR_SK_LP_BOARD_NAME_LOWER
 Example folder | examples/drivers/mmcsd/mmcsd_smp_shared_emmc_fat

\endcond

\cond SOC_AM62AX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/mmcsd/mmcsd_smp_shared_emmc_fat

\endcond

\cond SOC_AM62DX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/mmcsd/mmcsd_smp_shared_emmc_fat

\endcond

# Data Safety

The example may create and format a partition on the eMMC. Back up any
important data before running it.

# Steps to Run the Example

\note Create a synchronization group for the A53 cores when running an SMP
example in CCS.

- **When using CCS projects to build**, import the CCS project for the
  required combination and build it using the CCS project menu
  (see \ref CCS_PROJECTS_PAGE).
- **When using makefiles to build**, note the required combination and
  build using the make command (see \ref MAKEFILE_BUILD_PAGE).
- Launch a CCS debug session and run the executable
  (see \ref CCS_LAUNCH_PAGE).

# See Also

\ref DRIVERS_MMCSD_PAGE

# Sample Output

\code
Starting MMCSD SMP shared eMMC volume with application mutex test case
All tests have passed!!
\endcode
