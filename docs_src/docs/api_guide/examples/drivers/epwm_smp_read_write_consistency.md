# EPWM SMP Read/Write Consistency Example {#EXAMPLES_DRIVERS_EPWM_SMP_READ_WRITE_CONSISTENCY}

[TOC]

# Introduction

This example checks EPWM time-base counter read/write consistency with
four FreeRTOS SMP tasks pinned to A53 cores 0 through 3. The tasks share
CONFIG_EPWM0, and a mutex serializes access to its time-base registers.

Each task performs 10 iterations. It stops the time-base, writes a counter
value, and checks that the value reads back exactly. It then resumes the
counter and verifies that the count advances. Tasks wait 200 us between
iterations. No timer interrupt is used.

# Supported Combinations {#EXAMPLES_DRIVERS_EPWM_SMP_READ_WRITE_CONSISTENCY_COMBOS}

\cond SOC_AM62X

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/epwm/epwm_smp_read_write_consistency

\endcond

\cond SOC_AM62AX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/epwm/epwm_smp_read_write_consistency

\endcond

\cond SOC_AM62DX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/epwm/epwm_smp_read_write_consistency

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
