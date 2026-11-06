# GTC SMP Concurrent Initialization Example {#EXAMPLES_DRIVERS_GTC_SMP_CONCURRENT_INIT}

[TOC]

# Introduction

This example tests concurrent initialization of the shared Global Timebase
Counter (GTC) from four FreeRTOS SMP tasks pinned to A53 cores 0 through 3.
Each task calls `GTC_init()` 20 times, and an application mutex serializes
each call.

The example records the GTC counter before starting the tasks and checks
that it advances after they complete. The test passes when all initialization
calls succeed and the counter advances.

# Supported Combinations {#EXAMPLES_DRIVERS_GTC_SMP_CONCURRENT_INIT_COMBOS}

\cond SOC_AM62X

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/gtc/gtc_smp_concurrent_init

\endcond

\cond SOC_AM62AX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/gtc/gtc_smp_concurrent_init

\endcond

\cond SOC_AM62DX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/gtc/gtc_smp_concurrent_init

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
[GTC SMP] Concurrent init: counter advanced from <start> to <end>
All tests have passed!!
\endcode
