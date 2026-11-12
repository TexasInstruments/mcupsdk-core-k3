# Watchdog Concurrent SMP {#EXAMPLES_DRIVERS_WATCHDOG_CONCURRENT_SMPTEST}

[TOC]

# Introduction

This FreeRTOS SMP sample application demonstrates concurrent periodic servicing of the SAME Watchdog (WDT/RTI) driver instance (`CONFIG_WDT0`) by multiple tasks executing across different A53 SMP cores with mutex protection.

The application opens the shared Watchdog driver instance via SysConfig (`gWatchdogHandle[CONFIG_WDT0]`). It establishes the following synchronization objects:
- A mutex (`Watchdog_InstanceMutex`) to serialize access to the shared Watchdog instance and RTI key write sequences (`Watchdog_clear()`), ensuring that dual-write key sequences are not interleaved across cores.
- A counting semaphore (`Watchdog_DoneSem`) to synchronize worker task completion across all 4 SMP cores.

The application spawns 4 FreeRTOS SMP tasks, each pinned to a dedicated A53 core using core affinity:
- Task 1 -> Core 0
- Task 2 -> Core 1
- Task 3 -> Core 2
- Task 4 -> Core 3

An interrupt service routine (`Watchdog_isrCallback`) is registered on `CONFIG_WDT0_INTR` to verify that on-time servicing prevents any unexpected watchdog expiration or NMI.

Each worker task executes 10 iterations (`WATCHDOG_CLEAR_ITERATIONS`):
- Acquires `Watchdog_InstanceMutex` to safely serialize access to the shared Watchdog controller.
- Calls `Watchdog_clear()` to service the watchdog and reset the timer counter.
- Releases `Watchdog_InstanceMutex` immediately following the key write.
- Verifies that no unexpected Watchdog ISR fired (`Watchdog_IsrIncFlag == 0`).
- Delays 5 ms (`ClockP_usleep(5000U)`) between iterations before servicing the watchdog again.
- Signals completion via `Watchdog_DoneSem`.

The main task waits for all 4 worker tasks via `Watchdog_DoneSem`, cleans up task, interrupt, and synchronization handles, asserts that no Watchdog ISR occurred and all tasks passed, and prints `"All tests have passed!!"`.

# Supported Combinations {#EXAMPLES_DRIVERS_WATCHDOG_CONCURRENT_SMPTEST_COMBOS}

\cond SOC_AM62X

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER, @VAR_SIP_SK_BOARD_NAME_LOWER, @VAR_SK_LP_BOARD_NAME_LOWER
 Example folder | examples/drivers/watchdog/watchdog_concurrent_smptest

\endcond

\cond SOC_AM62AX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/watchdog/watchdog_concurrent_smptest

\endcond

\cond SOC_AM62DX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/watchdog/watchdog_concurrent_smptest

\endcond

# Steps to Run the Example

\note Create a sync group for cores when running an SMP example in CCS (see \ref SMP_FREERTOS_GUIDE).

- **When using CCS projects to build**, import the CCS project for the required combination
  and build it using the CCS project menu (see \ref CCS_PROJECTS_PAGE).
- **When using makefiles to build**, note the required combination and build using
  make command (see \ref MAKEFILE_BUILD_PAGE)
- Launch a CCS debug session and run the executable, see \ref CCS_LAUNCH_PAGE

# See Also

\ref DRIVERS_WATCHDOG_PAGE

# Sample Output

Shown below is a sample output when the application is run:

\code
[WATCHDOG SMP] Concurrent Clear Example Started ...
[WATCHDOG SMP] Task 2 starting clear worker on Core 1 using shared instance
[WATCHDOG SMP] Task 3 starting clear worker on Core 2 using shared instance
[WATCHDOG SMP] Task 4 starting clear worker on Core 3 using shared instance
[WATCHDOG SMP] Task 1 starting clear worker on Core 0 using shared instance
[WATCHDOG SMP] Task 2 completed 10 service iteration successfully on Core 1
[WATCHDOG SMP] Task 3 completed 10 service iteration successfully on Core 2
[WATCHDOG SMP] Task 4 completed 10 service iteration successfully on Core 3
[WATCHDOG SMP] Task 1 completed 10 service iteration successfully on Core 0
All tests have passed!!
\endcode

