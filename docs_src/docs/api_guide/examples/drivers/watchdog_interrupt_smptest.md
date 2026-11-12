# Watchdog Interrupt SMP {#EXAMPLES_DRIVERS_WATCHDOG_INTERRUPT_SMPTEST}

[TOC]

# Introduction

This FreeRTOS SMP sample application demonstrates Watchdog (WDT/RTI) interrupt and NMI handling across 4 A53 SMP cores on the SAME Watchdog instance (`CONFIG_WDT0`) with mutex and semaphore synchronization.

The application opens the shared Watchdog instance via SysConfig (`gWatchdogHandle[CONFIG_WDT0]`). It establishes the following synchronization objects:
- A mutex (`Watchdog_InstanceMutex`) to serialize access to the shared Watchdog instance.
- A counting semaphore (`Watchdog_DoneSem`) to synchronize worker task completion across all 4 SMP cores.

The application registers an interrupt service routine (`Watchdog_isrCallback`) on `CONFIG_WDT0_INTR`. When the Watchdog counter expires:
- The ISR increments `Watchdog_IsrIncFlag` and records the firing core ID (`Armv8_getCoreId()`).
- For the first 3 expirations, the ISR re-clears the watchdog (`Watchdog_clear()`) to allow observing repeated periodic interrupts without triggering an unintended reset.

The application spawns 4 FreeRTOS SMP tasks pinned to dedicated A53 cores (Core 0, Core 1, Core 2, and Core 3):
- Task 1 (Core 0) resets the watchdog once under mutex protection to establish a clean starting baseline.
- All 4 tasks run concurrently, monitoring that the watchdog timer expires and the ISR is serviced (observing `Watchdog_IsrIncFlag >= 3U`).
- Each task validates that the observed timeout duration falls within acceptable upper and lower timing margins (70% - 120% of the configured expiration period).
- Each task signals completion via `Watchdog_DoneSem`.

The main task waits for all 4 worker tasks via `Watchdog_DoneSem`, cleans up task, interrupt, and synchronization handles, validates overall timeout margins and task results, and prints `"All tests have passed!!"`.

# Supported Combinations {#EXAMPLES_DRIVERS_WATCHDOG_INTERRUPT_SMPTEST_COMBOS}

\cond SOC_AM62X

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER, @VAR_SIP_SK_BOARD_NAME_LOWER, @VAR_SK_LP_BOARD_NAME_LOWER
 Example folder | examples/drivers/watchdog/watchdog_interrupt_smptest

\endcond

\cond SOC_AM62AX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/watchdog/watchdog_interrupt_smptest

\endcond

\cond SOC_AM62DX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/watchdog/watchdog_interrupt_smptest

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
[WATCHDOG SMP] Interrupt Mode Example Started ...
[WATCHDOG SMP] Interrupt Mode Test: Waiting for Watchdog expirations across SMP cores
[WATCHDOG SMP] Task 2 starting interrupt worker on Core 1 using shared instance
[WATCHDOG SMP] Task 3 starting interrupt worker on Core 2 using shared instance
[WATCHDOG SMP] Task 4 starting interrupt worker on Core 3 using shared instance
[WATCHDOG SMP] Task 1 starting interrupt worker on Core 0 using shared instance
[WATCHDOG SMP] Task 2 on Core 1 confirmed 3 Watchdog ISR occurrences in 2279970 us
[WATCHDOG SMP] Task 4 on Core 3 confirmed 3 Watchdog ISR occurrences in 2265933 us
[WATCHDOG SMP] Task 3 on Core 2 confirmed 3 Watchdog ISR occurrences in 2273950 us
[WATCHDOG SMP] Task 1 on Core 0 confirmed 3 Watchdog ISR occurrences in 2259908 us
[WATCHDOG SMP] Observed 3 Watchdog ISR occurrences in 2313188 us (last ISR on Core 0)
All tests have passed!!
\endcode

