# MMCSD SMP Shared eMMC Raw I/O Example {#EXAMPLES_DRIVERS_MMCSD_SMP_SHARED_EMMC_RAW}

[TOC]

# Introduction

This example validates concurrent raw block I/O on one eMMC device using
FreeRTOS SMP. Two worker tasks, pinned to A53 cores 2 and 3, write and read
separate 64 KiB regions using the MMCSD block APIs. An application mutex
serializes each write, read, and verify sequence. The regions start at
blocks 0x300000 and 0x301000.

Each task reports its core and per-iteration latency, including time spent
waiting for the mutex. If data comparison fails, the example reports
mismatch details and checks whether cache invalidation or a second read
recovers the expected data.

# Supported Combinations

\cond SOC_AM62X

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Boards         | @VAR_BOARD_NAME_LOWER, @VAR_SIP_SK_BOARD_NAME_LOWER, @VAR_SK_LP_BOARD_NAME_LOWER
 Example folder | examples/drivers/mmcsd/mmcsd_smp_shared_emmc_raw

\endcond

\cond SOC_AM62AX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/mmcsd/mmcsd_smp_shared_emmc_raw

\endcond

\cond SOC_AM62DX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/mmcsd/mmcsd_smp_shared_emmc_raw

\endcond

# Data Safety

This example writes directly to the eMMC at blocks 0x300000 and 0x301000.
These writes overwrite data in those regions. Use test media or back up any
important data before running the example.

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
Starting MMCSD SMP shared eMMC raw with application mutex test case
All tests have passed!!
\endcode
