# Spinlock Concurrent SMP {#EXAMPLES_DRIVERS_SPINLOCK_CONCURRENT_SMPTEST}

[TOC]

# Introduction

This FreeRTOS SMP sample application demonstrates concurrent access and mutual exclusion to the SAME hardware Spinlock instance (`CSL_SPINLOCK0_BASE`) by 4 tasks running simultaneously across all 4 A53 SMP cores.

The application initializes the Spinlock module and verifies that the shared lock register (`SPINLOCK_TEST_SHARED_LOCK_NUM = 0`) is unlocked. It constructs a counting semaphore (`Spinlock_DoneSem`) to synchronize worker task completion across all 4 SMP cores.

The application spawns 4 FreeRTOS SMP tasks, each pinned to a dedicated A53 core using core affinity:
- Task 1 -> Core 0
- Task 2 -> Core 1
- Task 3 -> Core 2
- Task 4 -> Core 3

All 4 tasks contend concurrently for the same hardware lock register over 100 iterations (`SPINLOCK_TEST_MUTEX_ITERATIONS`):
- Each task spins on `Spinlock_lock()` to acquire the hardware lock register. If the lock is already held by another core (`SPINLOCK_LOCK_STATUS_INUSE`), the task increments its contention counter, yields briefly with a short microsecond sleep, and retries until the lock is successfully acquired.
- Inside the critical section:
  - Asserts that no other core or task is active within the critical section (`Spinlock_InCriticalSection == 0`).
  - Sets the critical section flag (`Spinlock_InCriticalSection = 1`).
  - Performs a non-atomic read-modify-write increment of a shared counter (`Spinlock_SharedCounter`) with a simulated workload delay to create a wide contention window across cores.
  - Verifies that mutual exclusion was preserved (`Spinlock_InCriticalSection == 1`) before clearing the flag.
- Releases the hardware spinlock by calling `Spinlock_unlock()`.
- Introduces a small delay to facilitate fair scheduling and contention between cores.
- Signals completion via `Spinlock_DoneSem`.

The main task waits for all 4 worker tasks via `Spinlock_DoneSem`, cleans up task and synchronization handles, verifies that the final shared counter equals exactly 400 (4 tasks x 100 increments) and that zero mutual exclusion violations occurred, and prints `"All tests have passed!!"`.

# Supported Combinations {#EXAMPLES_DRIVERS_SPINLOCK_CONCURRENT_SMPTEST_COMBOS}

\cond SOC_AM62X

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER, @VAR_SIP_SK_BOARD_NAME_LOWER, @VAR_SK_LP_BOARD_NAME_LOWER
 Example folder | examples/drivers/spinlock/spinlock_concurrent_smptest

\endcond

\cond SOC_AM62DX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/spinlock/spinlock_concurrent_smptest

\endcond

# Steps to Run the Example

\note Create a sync group for cores when running an SMP example in CCS (see \ref SMP_FREERTOS_GUIDE).

- **When using CCS projects to build**, import the CCS project for the required combination
  and build it using the CCS project menu (see \ref CCS_PROJECTS_PAGE).
- **When using makefiles to build**, note the required combination and build using
  make command (see \ref MAKEFILE_BUILD_PAGE)
- Launch a CCS debug session and run the executable, see \ref CCS_LAUNCH_PAGE

# See Also

\ref DRIVERS_SPINLOCK_PAGE

# Sample Output

Shown below is a sample output when the application is run:

\code
[SPINLOCK SMP] Task 2 starting mutex worker on Core 1 (expected Core 1)
[SPINLOCK SMP] Task 3 starting mutex worker on Core 2 (expected Core 2)
[SPINLOCK SMP] Task 4 starting mutex worker on Core 3 (expected Core 3)
[SPINLOCK SMP] Task 1 starting mutex worker on Core 0 (expected Core 0)
[SPINLOCK SMP] Task 2 completed 100 mutex iterations on Core 1 (contention observed: 0 times)
[SPINLOCK SMP] Task 3 completed 100 mutex iterations on Core 2 (contention observed: 0 times)
[SPINLOCK SMP] Task 4 completed 100 mutex iterations on Core 3 (contention observed: 0 times)
[SPINLOCK SMP] Task 1 completed 100 mutex iterations on Core 0 (contention observed: 0 times)
All tests have passed!!
\endcode

