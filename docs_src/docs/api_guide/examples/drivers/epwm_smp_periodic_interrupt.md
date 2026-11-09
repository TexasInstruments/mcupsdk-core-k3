# EPWM SMP Periodic Event Example {#EXAMPLES_DRIVERS_EPWM_SMP_PERIODIC_INTERRUPT}

[TOC]

# Introduction

This example tests periodic EPWM event-trigger status polling with four
FreeRTOS SMP tasks pinned to A53 cores 0 through 3. The tasks share
CONFIG_EPWM0, and a mutex serializes each task's configure, poll, and clear
sequence.

Each task performs eight iterations and polls for three event-trigger
occurrences per iteration, with a 500-us delay between iterations. The
example polls the EPWM_ETFLG status register directly; it does not bind a
hardware interrupt.

# Supported Combinations {#EXAMPLES_DRIVERS_EPWM_SMP_PERIODIC_INTERRUPT_COMBOS}

\cond SOC_AM62X

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/epwm/epwm_smp_periodic_interrupt

\endcond

\cond SOC_AM62AX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/epwm/epwm_smp_periodic_interrupt

\endcond

\cond SOC_AM62DX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/epwm/epwm_smp_periodic_interrupt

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

\ref DRIVERS_EPWM_PAGE

# Sample Output

\code
All tests have passed!!
\endcode
