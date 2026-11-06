# UART SMP Stress Example {#EXAMPLES_DRIVERS_UART_SMP_STRESS}

[TOC]

# Introduction

This example stresses shared UART2 loopback using four FreeRTOS SMP tasks
pinned to A53 cores 0 through 3. It enables the UART's internal hardware
loopback, so no external loopback wiring is needed.

Each task sends and verifies a 4-byte payload for 50 round-trips with no
delay between them. The application mutex serializes each write/read pair
on the shared UART instance while the tasks contend for access.

# Supported Combinations {#EXAMPLES_DRIVERS_UART_SMP_STRESS_COMBOS}

\cond SOC_AM62X

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/uart/uart_smp_stress

\endcond

\cond SOC_AM62AX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/uart/uart_smp_stress

\endcond

\cond SOC_AM62DX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/uart/uart_smp_stress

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

\ref DRIVERS_UART_PAGE

# Sample Output

\code
All tests have passed!!
\endcode
