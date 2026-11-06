# UART SMP Variable Payload Example {#EXAMPLES_DRIVERS_UART_SMP_VARIABLE_PAYLOAD}

[TOC]

# Introduction

This example tests concurrent write/read loopback on the UART2 instance
using four FreeRTOS SMP tasks pinned to A53 cores 0 through 3. It enables
the UART's internal hardware loopback, so no external loopback wiring is
needed.

Each task performs 10 round-trips with a payload length based on its task
ID: 16, 32, 48, or 64 bytes. The application mutex protects each
write/read pair on the shared UART instance. Tasks wait 500 microseconds
between round-trips. The example verifies that the received data matches
the transmitted payload for every length.

# Supported Combinations {#EXAMPLES_DRIVERS_UART_SMP_VARIABLE_PAYLOAD_COMBOS}

\cond SOC_AM62X

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/uart/uart_smp_variable_payload

\endcond

\cond SOC_AM62AX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/uart/uart_smp_variable_payload

\endcond

\cond SOC_AM62DX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/uart/uart_smp_variable_payload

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
