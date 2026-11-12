# GPIO Concurrent SMP {#EXAMPLES_DRIVERS_GPIO_CONCURRENT_SMPTEST}

[TOC]

# Introduction

This FreeRTOS SMP sample application demonstrates concurrent pin output write and readback on the SAME GPIO instance from multiple tasks running across different A53 SMP cores with mutex protection.

The application initializes the GPIO driver module using SysConfig (configured as an output pin, e.g., `CONFIG_GPIO0_PIN`) and sets up synchronization primitives:
- A mutex (`Gpio_InstanceMutex`) to serialize pin direction configuration, write operations, and output value readback across all cores.
- A counting semaphore (`Gpio_DoneSem`) to synchronize the completion of all 4 SMP tasks.

The application spawns 4 FreeRTOS SMP tasks, each pinned to a dedicated A53 core using core affinity:
- Task 1 -> Core 0
- Task 2 -> Core 1
- Task 3 -> Core 2
- Task 4 -> Core 3

Each task runs for 10 iterations. In each iteration:
- Acquires `Gpio_InstanceMutex` to safely access the shared GPIO instance.
- Sets the pin direction to OUTPUT using `GPIO_setDirMode()`.
- Sets the pin HIGH using `GPIO_pinWriteHigh()`, waits briefly, and reads back the output state with `GPIO_pinOutValueRead()` to verify `GPIO_PIN_HIGH`.
- Sets the pin LOW using `GPIO_pinWriteLow()`, waits briefly, and reads back the output state with `GPIO_pinOutValueRead()` to verify `GPIO_PIN_LOW`.
- Releases `Gpio_InstanceMutex`.
- Yields briefly between iterations.

Upon completing all iterations, each worker task signals the counting semaphore (`Gpio_DoneSem`).
The main task waits for all 4 tasks to finish, validates that each task succeeded without error, cleans up resources, and reports completion.

# Supported Combinations {#EXAMPLES_DRIVERS_GPIO_CONCURRENT_SMPTEST_COMBOS}

\cond SOC_AM62X

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER, @VAR_SIP_SK_BOARD_NAME_LOWER, @VAR_SK_LP_BOARD_NAME_LOWER
 Example folder | examples/drivers/gpio/gpio_concurrent_smptest

\endcond

\cond SOC_AM62AX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/gpio/gpio_concurrent_smptest

\endcond

\cond SOC_AM62DX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/gpio/gpio_concurrent_smptest

\endcond

# Steps to Run the Example

\note Create a sync group for cores when running an SMP example in CCS (see \ref SMP_FREERTOS_GUIDE).

- **When using CCS projects to build**, import the CCS project for the required combination
  and build it using the CCS project menu (see \ref CCS_PROJECTS_PAGE).
- **When using makefiles to build**, note the required combination and build using
  make command (see \ref MAKEFILE_BUILD_PAGE)
- Launch a CCS debug session and run the executable, see \ref CCS_LAUNCH_PAGE

# See Also

\ref DRIVERS_GPIO_PAGE

# Sample Output

Shown below is a sample output when the application is run:

\code
[GPIO SMP] Task 3 starting on Core 2 using shared GPIO instance
[GPIO SMP] Task 4 starting on Core 3 using shared GPIO instance
[GPIO SMP] Task 2 starting on Core 1 using shared GPIO instance
[GPIO SMP] Task 1 starting on Core 0 using shared GPIO instance
[GPIO SMP] Task 3 completed 10 write/read cycles successfully on Core 2
[GPIO SMP] Task 4 completed 10 write/read cycles successfully on Core 3
[GPIO SMP] Task 2 completed 10 write/read cycles successfully on Core 1
[GPIO SMP] Task 1 completed 10 write/read cycles successfully on Core 0
All tests have passed!!
\endcode

