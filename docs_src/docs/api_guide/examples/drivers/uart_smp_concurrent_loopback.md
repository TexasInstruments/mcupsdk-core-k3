# UART SMP Concurrent Loopback Example {#EXAMPLES_DRIVERS_UART_SMP_CONCURRENT_LOOPBACK}

[TOC]

# Introduction

This example tests concurrent write/read loopback on the UART2 instance
using four FreeRTOS SMP tasks pinned to A53 cores 0 through 3. It enables
the UART's internal hardware loopback, so no external loopback wiring is
needed.

Each task sends and verifies an 8-byte payload 10 times, with a 1 ms delay
between round-trips. The payload pattern identifies the task, iteration,
and byte. An application mutex protects each write/read pair so a task
cannot read another task's data from the shared receive FIFO.

# Supported Combinations {#EXAMPLES_DRIVERS_UART_SMP_CONCURRENT_LOOPBACK_COMBOS}

\cond SOC_AM62X

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/uart/uart_smp_concurrent_loopback

\endcond

\cond SOC_AM62AX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/uart/uart_smp_concurrent_loopback

\endcond

\cond SOC_AM62DX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/uart/uart_smp_concurrent_loopback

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
