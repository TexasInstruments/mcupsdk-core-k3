# GPIO State Sync SMP {#EXAMPLES_DRIVERS_GPIO_STATE_SYNC_SMPTEST}

[TOC]

# Introduction

This FreeRTOS SMP sample application demonstrates inter-core pin state synchronization and cross-core readback verification across all 4 A53 SMP cores on the SAME GPIO instance.

The application initializes the GPIO driver module via SysConfig (configured as an output pin, e.g., `CONFIG_GPIO0_PIN`) and establishes an inter-core synchronization sequence using binary semaphores:
- Four binary semaphores (`Gpio_SyncSem1`, `Gpio_SyncSem2`, `Gpio_SyncSem3`, `Gpio_SyncSem4`) orchestrating a round-robin handshake across the 4 cores.
- A mutex (`Gpio_InstanceMutex`) providing mutual exclusion for thread-safe access to the shared GPIO register interface.
- A counting semaphore (`Gpio_DoneSem`) synchronizing task completion across all 4 SMP cores.

The application creates 4 FreeRTOS SMP tasks, each pinned to a dedicated A53 core using core affinity:
- Task 1 -> Core 0
- Task 2 -> Core 1
- Task 3 -> Core 2
- Task 4 -> Core 3

The inter-core state synchronization progresses across the cores in a coordinated sequence:
1. **Task 1 (Core 0)**: Acquires mutex, configures pin direction as OUTPUT, writes HIGH (`GPIO_pinWriteHigh`), verifies that `GPIO_pinOutValueRead` returns `GPIO_PIN_HIGH`, releases mutex, and posts `Gpio_SyncSem1` to notify Task 2.
2. **Task 2 (Core 1)**: Waits on `Gpio_SyncSem1`, acquires mutex, reads and verifies the HIGH state set by Core 0, writes LOW (`GPIO_pinWriteLow`), verifies that `GPIO_pinOutValueRead` returns `GPIO_PIN_LOW`, releases mutex, and posts `Gpio_SyncSem2` to notify Task 3.
3. **Task 3 (Core 2)**: Waits on `Gpio_SyncSem2`, acquires mutex, reads and verifies the LOW state set by Core 1, writes HIGH (`GPIO_pinWriteHigh`), verifies that `GPIO_pinOutValueRead` returns `GPIO_PIN_HIGH`, releases mutex, and posts `Gpio_SyncSem3` to notify Task 4.
4. **Task 4 (Core 3)**: Waits on `Gpio_SyncSem3`, acquires mutex, reads and verifies the HIGH state set by Core 2, writes LOW (`GPIO_pinWriteLow`), verifies that `GPIO_pinOutValueRead` returns `GPIO_PIN_LOW`, releases mutex, and posts `Gpio_SyncSem4` to notify Task 1.
5. **Task 1 (Core 0)**: Waits on `Gpio_SyncSem4`, acquires mutex, and verifies that the pin state is confirmed LOW as set by Core 3.

Each task signals the counting semaphore (`Gpio_DoneSem`) upon finishing its stage. The main task waits for all 4 tasks to complete, validates that each task reported success, destroys task and semaphore objects, and prints `"All tests have passed!!"`.

# Supported Combinations {#EXAMPLES_DRIVERS_GPIO_STATE_SYNC_SMPTEST_COMBOS}

\cond SOC_AM62X

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER, @VAR_SIP_SK_BOARD_NAME_LOWER, @VAR_SK_LP_BOARD_NAME_LOWER
 Example folder | examples/drivers/gpio/gpio_state_sync_smptest

\endcond

\cond SOC_AM62AX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/gpio/gpio_state_sync_smptest

\endcond

\cond SOC_AM62DX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/gpio/gpio_state_sync_smptest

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
[GPIO SMP] Sync Task 2 starting on Core 1
[GPIO SMP] Sync Task 1 starting on Core 0
[GPIO SMP] Sync Task 3 starting on Core 2
[GPIO SMP] Sync Task 4 starting on Core 3
[GPIO SMP] Sync Task 2 confirmed HIGH state set by Core 0
[GPIO SMP] Sync Task 3 confirmed LOW state set by Core 1
[GPIO SMP] Sync Task 4 confirmed HIGH state set by Core 2
[GPIO SMP] Sync Task 1 confirmed LOW state set by Core 3
All tests have passed!!
\endcode

