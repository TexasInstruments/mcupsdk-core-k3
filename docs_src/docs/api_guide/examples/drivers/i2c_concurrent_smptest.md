# I2C Concurrent SMP {#EXAMPLES_DRIVERS_I2C_CONCURRENT_SMPTEST}

[TOC]

# Introduction

This FreeRTOS SMP sample application demonstrates concurrent multi-byte write, read, and compare transfers on the SAME I2C driver instance (`CONFIG_I2C0`) executed by multiple tasks running across different A53 SMP cores with mutex and semaphore synchronization.

The application initializes the I2C driver instance using SysConfig and sets up synchronization primitives:
- A mutex (`I2c_InstanceMutex`) to serialize access to the shared I2C controller hardware, ensuring thread-safe write and read transactions across SMP cores.
- A counting semaphore (`I2c_DoneSem`) to synchronize the completion of all 4 worker tasks.

The application spawns 4 FreeRTOS SMP tasks, with each task pinned to a dedicated A53 core using core affinity:
- Task 1 -> Core 0 (writes and reads 2 bytes at EEPROM memory address `0x0400`)
- Task 2 -> Core 1 (writes and reads 2 bytes at EEPROM memory address `0x0410`)
- Task 3 -> Core 2 (writes and reads 2 bytes at EEPROM memory address `0x0420`)
- Task 4 -> Core 3 (writes and reads 2 bytes at EEPROM memory address `0x0430`)

The target peripheral address depends on the SoC:
- `0x54` for AM62DX
- `0x51` for AM62X and AM62AX

During execution:
- Each task waits for its staggered offset delay and prepares a 2-byte address offset followed by 2 bytes of test data.
- Acquires `I2c_InstanceMutex` to gain exclusive access to the shared I2C controller and performs `I2C_transfer()` in write mode.
- Releases `I2c_InstanceMutex` and delays 50 ms for the EEPROM write cycle to complete.
- Acquires `I2c_InstanceMutex` and performs `I2C_transfer()` in read mode to read back the 2 bytes from the same EEPROM memory offset.
- Compares the received data with the transmitted pattern to ensure data integrity.
- Releases `I2c_InstanceMutex` and posts `I2c_DoneSem`.

The main task waits on `I2c_DoneSem` for all 4 tasks to complete, validates that each task succeeded without error, cleans up task and synchronization handles, and prints `"All tests have passed!!"`.

# Supported Combinations {#EXAMPLES_DRIVERS_I2C_CONCURRENT_SMPTEST_COMBOS}

\cond SOC_AM62X

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER, @VAR_SIP_SK_BOARD_NAME_LOWER, @VAR_SK_LP_BOARD_NAME_LOWER
 Example folder | examples/drivers/i2c/i2c_concurrent_smptest

\endcond

\cond SOC_AM62AX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/i2c/i2c_concurrent_smptest

\endcond

\cond SOC_AM62DX

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | a53ss0-0 freertos-smp
 Toolchain      | arm.gnu.aarch64-none
 Board          | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/i2c/i2c_concurrent_smptest

\endcond

# External Connections {#EXAMPLES_DRIVERS_I2C_CONCURRENT_SMPTEST_EXTERNAL_CONNECTIONS}

\cond SOC_AM62DX
- Short the **J20** header pins on the AM62Dx EVM to disable write protection for the EEPROM before running the example.
\endcond

\cond !SOC_AM62DX
- None.
\endcond

# Steps to Run the Example

\note Create a sync group for cores when running an SMP example in CCS (see \ref SMP_FREERTOS_GUIDE).

- **When using CCS projects to build**, import the CCS project for the required combination
  and build it using the CCS project menu (see \ref CCS_PROJECTS_PAGE).
- **When using makefiles to build**, note the required combination and build using
  make command (see \ref MAKEFILE_BUILD_PAGE)
\cond SOC_AM62DX
- Establish connections as mentioned in the External Connections section (short **J20** header pins).
\endcond
- Launch a CCS debug session and run the executable, see \ref CCS_LAUNCH_PAGE

# See Also

\ref DRIVERS_I2C_PAGE

# Sample Output

Shown below is a sample output when the application is run:

\code
[I2C SMP] Starting I2C SMP Concurrent Transfer Example...
[I2C SMP] Task 2 starting on Core 1 using shared I2C instance
[I2C SMP] Task 3 starting on Core 2 using shared I2C instance
[I2C SMP] Task 4 starting on Core 3 using shared I2C instance
[I2C SMP] Task 1 starting on Core 0 using shared I2C instance
[I2C SMP] Task 1 completed 100 write/read/compare iterations successfully on Core 0
[I2C SMP] Task 2 completed 100 write/read/compare iterations successfully on Core 1
[I2C SMP] Task 3 completed 100 write/read/compare iterations successfully on Core 2
[I2C SMP] Task 4 completed 100 write/read/compare iterations successfully on Core 3
All tests have passed!!
\endcode

