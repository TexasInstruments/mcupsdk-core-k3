# GTC SMP Read Stress Example {#EXAMPLES_DRIVERS_GTC_SMP_READ_STRESS}

[TOC]

# Introduction

This example stresses lock-free reads of the shared Global Timebase Counter
(GTC) from four FreeRTOS SMP tasks pinned to A53 cores 0 through 3. Each
task reads the 64-bit counter 5000 times without an application mutex and
checks that its observed values never decrease.

The test passes when all four tasks complete without detecting a
non-monotonic counter value.

# Supported Combinations {#EXAMPLES_DRIVERS_GTC_SMP_READ_STRESS_COMBOS}

\cond SOC_AM62X

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/gtc/gtc_smp_read_stress

\endcond

\cond SOC_AM62AX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/gtc/gtc_smp_read_stress

\endcond

\cond SOC_AM62DX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/gtc/gtc_smp_read_stress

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
[GTC SMP] Stress read: completed 5000 iterations per core with no non-monotonic reads detected
All tests have passed!!
\endcode
