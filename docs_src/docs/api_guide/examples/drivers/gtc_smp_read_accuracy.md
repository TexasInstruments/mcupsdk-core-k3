# GTC SMP Read Accuracy Example {#EXAMPLES_DRIVERS_GTC_SMP_READ_ACCURACY}

[TOC]

# Introduction

This example measures the Global Timebase Counter (GTC) rate concurrently
from four FreeRTOS SMP tasks pinned to A53 cores 0 through 3. Each task reads
the 64-bit counter, sleeps for one second, and reads it again. The measured
tick count is checked against the configured GTC clock rate with a 0.5
percent tolerance.

The test passes when all four measured values are within the tolerance. The
counter reads run concurrently without an application mutex.

# Supported Combinations {#EXAMPLES_DRIVERS_GTC_SMP_READ_ACCURACY_COMBOS}

\cond SOC_AM62X

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/gtc/gtc_smp_read_accuracy

\endcond

\cond SOC_AM62AX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/gtc/gtc_smp_read_accuracy

\endcond

\cond SOC_AM62DX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/gtc/gtc_smp_read_accuracy

\endcond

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

\ref DRIVERS_GTC_PAGE

# Sample Output

\code
[GTC SMP] Accuracy: clkRate=<rate> diffs=[<core 0>, <core 1>, <core 2>, <core 3>]
All tests have passed!!
\endcode
