# Datasheet


## Introduction

This datasheet provides the performance numbers of various device drivers in MCU PLUS SDK for {{ VAR_SOC_NAME }}


## Generic Setup details

SOC Details             | Values
------------------------|------------------------------
Core                    | R5F
Core Operating Speed    | 800 MHz
Cache Status            | Enabled

Optimization Details    | Values
------------------------|------------------------------
Build Profile           | Release
R5F Compiler flags      | -mcpu=cortex-r5 -mfloat-abi=hard -mfpu=vfpv3-d16 -Wall -Werror -g -mthumb -Wno-gnu-variable-sized-type-not-at-end -Wno-unused-function
R5F Linker flags        | -Wl,--diag_suppress=10063 -Wl,--ram_model -Wl,--reread_libs
Code Placement          | HSM RAM (For SBL Stage1), DDR (SBL Stage2 and others)
Data Placement          | HSM RAM (For SBL Stage1), DDR (SBL Stage2 and others)

## Performance Numbers

### CPSW

For CPSW performance refer [Ethernet Performance](../components/networking/enet_lld/enet_cpsw_performance_am62px.md)

### DDR

- Software/Application used        : ddr_perf
- Measured on wkup-r5f0-0

DDR Bandwidth | Value (MiB/s)
--------------|--------------
Read          | 278
Write         | 308
Total         | 586

### EARLY SPLASH SCREEN

#### SBL OSPI NOR

- Software/Application used        : sbl_ospi_linux_multistage, ipc_rpmsg_echo_linux, dss_display_share, linux and HSM App Images
- Cores booted by stage1 SBL       : wkup-r5f0-0
- Cores booted by stage2 SBL       : hsm-m4f0-0 mcu-r5f0-0 a530-0
- Size of images loaded by stage1  : 243 KB
- Size of images loaded by stage2  : 1089 KB
- Boot Media Clock                 : 166.667 MHz

Early splash screen feature for AM62P HMI and cluster applications. 

Splash Displayed From Boot Flow | Time Taken (ms)
--------------------------------|----------------
Splash from SBL in SBL flow     | 320

### EMMC

Mode   | Data size(MiB) | Write speed(MiBps) | Read speed(MiBps)
-------|----------------|--------------------|-----------------
 SDR50 | 1              | 33.57            | 42.06
 SDR50 | 4              | 39.64            | 42.44
 SDR50 | 6              | 39.60            | 41.26
 SDR50 | 32             | 37.37            | 42.28
 SDR50 | 40             | 37.81            | 42.32
 DDR50 | 1              | 51.51            | 74.86
 DDR50 | 4              | 46.99            | 76.47
 DDR50 | 6              | 67.80            | 72.72
 DDR50 | 32             | 60.75            | 75.96
 DDR50 | 40             | 62.63            | 76.09
 HS200 | 1              | 69.93            | 139.33
 HS200 | 4              | 102.76           | 148.59
 HS200 | 6              | 83.09            | 134.56
 HS200 | 32             | 93.96            | 146.50
 HS200 | 40             | 91.10            | 147.12
 HS400 | 1              | 34.93            | 140.69
 HS400 | 4              | 105.15           | 148.60
 HS400 | 6              | 104.88           | 134.56
 HS400 | 32             | 89.43            | 146.48
 HS400 | 40             | 93.54            | 147.11

### I2C

- Data write/read throughput measured at 100 kHz and 400 kHz, in polling and interrupt transfer modes
- MiB/s computed from Data Size / Transfer Time (firmware's floating-point throughput print does not render on this build; transfer time is measured directly)

**mcu-r5f0-0:**

Mode      | Freq    | Data Size (B) | Write MiB/s | Write Time (us) | Read MiB/s | Read Time (us)
----------|---------|---------------|-------------|------------------|------------|---------------
POLLING   | 100 kHz | 64            | 0.010       | 6192             | 0.010      | 6304
POLLING   | 100 kHz | 128           | 0.010       | 12072            | 0.010      | 12183
POLLING   | 100 kHz | 256           | 0.010       | 23831            | 0.010      | 23942
POLLING   | 400 kHz | 64            | 0.038       | 1624             | 0.037      | 1654
POLLING   | 400 kHz | 128           | 0.039       | 3160             | 0.038      | 3190
POLLING   | 400 kHz | 256           | 0.039       | 6232             | 0.039      | 6263
INTERRUPT | 100 kHz | 64            | 0.010       | 6192             | 0.010      | 6308
INTERRUPT | 100 kHz | 128           | 0.010       | 12072            | 0.010      | 12187
INTERRUPT | 100 kHz | 256           | 0.010       | 23831            | 0.010      | 23946
INTERRUPT | 400 kHz | 64            | 0.038       | 1624             | 0.037      | 1658
INTERRUPT | 400 kHz | 128           | 0.039       | 3160             | 0.038      | 3194
INTERRUPT | 400 kHz | 256           | 0.039       | 6232             | 0.039      | 6266

**wkup-r5f0-0:**

Mode      | Freq    | Data Size (B) | Write MiB/s | Write Time (us) | Read MiB/s | Read Time (us)
----------|---------|---------------|-------------|------------------|------------|---------------
POLLING   | 100 kHz | 64            | 0.010       | 6192             | 0.010      | 6304
POLLING   | 100 kHz | 128           | 0.010       | 12072            | 0.010      | 12183
POLLING   | 100 kHz | 256           | 0.010       | 23832            | 0.010      | 23941
POLLING   | 400 kHz | 64            | 0.036       | 1674             | 0.036      | 1705
POLLING   | 400 kHz | 128           | 0.037       | 3257             | 0.037      | 3288
POLLING   | 400 kHz | 256           | 0.038       | 6425             | 0.038      | 6456
INTERRUPT | 100 kHz | 64            | 0.010       | 6191             | 0.010      | 6306
INTERRUPT | 100 kHz | 128           | 0.010       | 12072            | 0.010      | 12185
INTERRUPT | 100 kHz | 256           | 0.010       | 23830            | 0.010      | 23944
INTERRUPT | 400 kHz | 64            | 0.036       | 1674             | 0.036      | 1706
INTERRUPT | 400 kHz | 128           | 0.037       | 3257             | 0.037      | 3290
INTERRUPT | 400 kHz | 256           | 0.038       | 6425             | 0.038      | 6458

### IPC

#### IPC NOTIFY

- 10000 messages are sent and average one way message latency is measured

Local Core  | Remote Core | Average Message Latency (us)
------------|-------------|------------------------------
wkup-r5f0-0 | mcu-r5f0-0  |  1.29

#### IPC RPMSG

- 1000 messages are sent and average one way message latency is measured

Local Core  | Remote Core | Message Size | Average Message Latency (us) | Max Latency (us) | Message Count
------------|-------------|--------------|------------------------------|------------------|--------------
  wkup-r5f0-0|  mcu-r5f0-0|             4|                        10.011|                11|         1000
  wkup-r5f0-0|  mcu-r5f0-0|            32|                        15.746|                17|         1000
  wkup-r5f0-0|  mcu-r5f0-0|            64|                        22.053|                23|         1000
  wkup-r5f0-0|  mcu-r5f0-0|           112|                        31.727|                33|         1000


(ospi-nor-flash-performance)=
### OSPI NOR Flash

 - PHY condition: enabled
 - Flash type: SERIAL NOR
 - Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
 - Temperature: 56.72

Non-DQS Tuning Algorithm    |    Tuning Time (ms)
----------------------------|------------------------
Default Tuning Window       |          1.76  ms
Fast Tuning Window          |          0.63  ms

 - Flash type: SERIAL NOR
 - Flash protocol: FLASH_CFG_PROTO_8D_8D_8D

DQS Tuning Algorithm        |    Tuning Time (ms)
----------------------------|------------------------
Default Tuning Window       |          10.57 ms
Fast Tuning Window          |          7.17 ms


 - Flash frequency: 25Mhz
 - Flash protocol: FLASH_CFG_PROTO_8D_8D_8D
 - Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.38 | 2.87 |
| 5 | DAC | No | 0.39 | 2.87 |
| 10 | DAC | No | 0.40 | 2.87 |
| 1 | DAC | Yes | 0.39 | 48.72 |
| 5 | DAC | Yes | 0.39 | 48.76 |
| 10 | DAC | Yes | 0.40 | 48.76 |

 - Flash frequency: 50Mhz
 - Flash protocol: FLASH_CFG_PROTO_1S_1S_1S
 - Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.37 | 5.87 |
| 5 | DAC | No | 0.37 | 5.87 |
| 10 | DAC | No | 0.38 | 5.87 |
| 1 | DAC | Yes | 0.37 | 6.23 |
| 5 | DAC | Yes | 0.37 | 6.23 |
| 10 | DAC | Yes | 0.38 | 6.23 |

 - Flash frequency: 50Mhz
 - Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
 - Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.39 | 4.09 |
| 5 | DAC | No | 0.39 | 4.09 |
| 10 | DAC | No | 0.40 | 4.09 |
| 1 | DAC | Yes | 0.39 | 48.72 |
| 5 | DAC | Yes | 0.39 | 48.76 |
| 10 | DAC | Yes | 0.40 | 48.76 |

 - Flash frequency: 133Mhz
 - Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
 - Phy Condition: enabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.38 | 5.96 |
| 5 | DAC | No | 0.39 | 5.97 |
| 10 | DAC | No | 0.39 | 5.97 |
| 1 | DAC | Yes | 0.38 | 124.57 |
| 5 | DAC | Yes | 0.39 | 124.81 |
| 10 | DAC | Yes | 0.39 | 124.84 |

 - Flash frequency: 133Mhz
 - Flash protocol: FLASH_CFG_PROTO_8D_8D_8D
 - Phy Condition: enabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.39 | 6.38 |
| 5 | DAC | No | 0.39 | 6.38 |
| 10 | DAC | No | 0.40 | 6.38 |
| 1 | DAC | Yes | 0.39 | 233.73 |
| 5 | DAC | Yes | 0.39 | 234.62 |
| 10 | DAC | Yes | 0.39 | 234.73 |

 - Flash frequency: 166Mhz
 - Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
 - Phy Condition: enabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.39 | 6.71 |
| 5 | DAC | No | 0.39 | 6.71 |
| 10 | DAC | No | 0.39 | 6.71 |
| 1 | DAC | Yes | 0.39 | 153.18 |
| 5 | DAC | Yes | 0.39 | 153.56 |
| 10 | DAC | Yes | 0.39 | 153.61 |
 - Flash frequency: 166Mhz
 - Flash protocol: FLASH_CFG_PROTO_8D_8D_8D
 - Phy Condition: enabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.39 | 7.03 |
| 5 | DAC | No | 0.39 | 7.03 |
| 10 | DAC | No | 0.40 | 7.03 |
| 1 | DAC | Yes | 0.39 | 283.41 |
| 5 | DAC | Yes | 0.39 | 284.72 |
| 10 | DAC | Yes | 0.40 | 284.88 |

 - Flash frequency: 25Mhz
 - Flash protocol: FLASH_CFG_PROTO_8D_8D_8D
 - Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | INDAC | No | 0.39 | 13.90 |
| 5 | INDAC | No | 0.39 | 13.90 |
| 10 | INDAC | No | 0.40 | 13.90 |

 - Flash frequency: 50Mhz
 - Flash protocol: FLASH_CFG_PROTO_1S_1S_1S
 - Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | INDAC | No | 0.37 | 6.25 |
| 5 | INDAC | No | 0.37 | 6.25 |
| 10 | INDAC | No | 0.38 | 6.25 |

- Flash frequency: 50Mhz
- Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
- Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | INDAC | No | 0.39 | 13.91 |
| 5 | INDAC | No | 0.39 | 13.91 |
| 10 | INDAC | No | 0.40 | 13.91 |

## Latency

### GPIO latency
GPIO latency is measured by connecting 2 GPIOs externaly and configuring one GPIO as input and the other as output. Then 1 is written to GPIO output and
measure the time between writing 1 to GPIO output to rececving the interrupt at GPIO input.

Core      | GPIO In      | GPIO Out     | Latency (us)
----------|--------------|--------------|-------------
 mcu-r5f  | MCU_GPIO0_15 | MCU_GPIO0_16 |   2

## SBL Performance

### SBL OSPI NOR (HS-FS)

- Software/Application used        : sbl_ospi_linux_multistage, ipc_rpmsg_echo_linux, linux and HSM App Images
- Cores booted by stage1 SBL       : wkup-r5f0-0
- Cores booted by stage2 SBL       : hsm-m4f0-0 mcu-r5f0-0 a530-0
- Size of images loaded by stage1  : 244 KB
- Size of images loaded by stage2  : 1091 KB
- Boot Media Clock                 : 166.667 MHz
- Mode                             : PHY enabled, DMA enabled
- Protocol                         : 8D-8D-8D

SBL Stage1 boot time breakdown          |   Time (ms)
----------------------------------------|--------------
SBL Stage1: System_init                 |   27.853
SBL Stage1: App_waitForMcuPbist         |    0.092
SBL Stage1: Board_init                  |    0.000
SBL Stage1: Drivers_open                |    0.001
SBL Stage1: SBL Drivers_open            |    0.158
SBL Stage1: Board_driversOpen           |    0.000
SBL Stage1: SBL Board_driversOpen       |    7.606
SBL Stage1: App_loadSelfcoreImage       |    5.111
----------------------------------------|--------------
SBL Stage1: Total time taken            |   40.823

SBL Stage2 boot time breakdown          |   Time (ms)
----------------------------------------|--------------
SBL Stage2: System_init                 |    2.022
SBL Stage2: Board_init                  |    0.002
SBL Stage2: FreeRtosTask Create         |    0.445
SBL Stage2: SBL Drivers_open            |    0.989
SBL Stage2: SBL Board_driversOpen       |    1.687
SBL Stage2: App_loadImages              |    4.412
SBL Stage2: App_loadMCUImages           |    5.861
SBL Stage2: App_loadLinuxImages         |   14.482
----------------------------------------|--------------
SBL Stage2: Total time taken            |   29.903

- Here the CPU load or section copy takes place from the OSPI memory to DDR, this would be slower that mem to mem copy.

- The time taken for Sciclient Get Version can be avoided if the version check is disabled

- Out of the ~38 ms taken for System Init is mostly attributed to DDR initialization.

### SBL OSPI NOR (HS)

- Software/Application used        : sbl_ospi_linux_multistage, ipc_rpmsg_echo_linux, linux and HSM App Images
- Cores booted by stage1 SBL       : wkup-r5f0-0
- Cores booted by stage2 SBL       : hsm-m4f0-0 mcu-r5f0-0 a530-0
- Size of images loaded by stage1  : 266 KB
- Size of images loaded by stage2  : 1091 KB
- Boot Media Clock                 : 166.667 MHz
- Mode                             : PHY enabled, DMA enabled
- Protocol                         : 8D-8D-8D

SBL Stage1 boot time breakdown          |   Time (ms)
----------------------------------------|--------------
SBL Stage1: System_init                 |   28.252
SBL Stage1: App_waitForMcuPbist         |    0.092
SBL Stage1: Board_init                  |    0.000
SBL Stage1: Drivers_open                |    0.001
SBL Stage1: SBL Drivers_open            |    0.159
SBL Stage1: Board_driversOpen           |    0.000
SBL Stage1: SBL Board_driversOpen       |    7.499
SBL Stage1: App_loadSelfcoreImage       |    5.290
----------------------------------------|--------------
SBL Stage1: Total time taken            |   41.295

SBL Stage2 boot time breakdown          |   Time (ms)
----------------------------------------|--------------
SBL Stage2: System_init                 |    2.204
SBL Stage2: Board_init                  |    0.004
SBL Stage2: FreeRtosTask Create         |    0.445
SBL Stage2: SBL Drivers_open            |    0.815
SBL Stage2: SBL Board_driversOpen       |    1.696
SBL Stage2: App_loadImages              |    4.431
SBL Stage2: App_loadMCUImages           |    5.879
SBL Stage2: App_loadLinuxImages         |   14.434
----------------------------------------|--------------
SBL Stage2: Total time taken            |   29.910

- Here the CPU load or section copy takes place from the OSPI memory to DDR, this would be slower that mem to mem copy.

- The time taken for Sciclient Get Version can be avoided if the version check is disabled

- Out of the ~38 ms taken for System Init is mostly attributed to DDR initialization.

### SBL EMMC (HS-FS)

- Software/Application used        : sbl_emmc_linux_multistage, ipc_rpmsg_echo_linux, linux and HSM App Images
- Cores booted by stage1 SBL       : wkup-r5f0-0
- Cores booted by stage2 SBL       : hsm-m4f0-0 mcu-r5f0-0 a530-0
- Size of images loaded by stage1  : 234 KB
- Size of images loaded by stage2  : 1091 KB
- Boot Media Clock                 : 200.00 MHz
- Mode                             : HS400

SBL Stage1 boot time breakdown          |   Time (ms)
----------------------------------------|--------------
SBL Stage1: System_init                 |   28.627
SBL Stage1: Board_init                  |    0.092
SBL Stage1: Drivers_open                |    0.000
SBL Stage1: SBL Drivers_open            |   21.678
SBL Stage1: Board_driversOpen           |    0.000
SBL Stage1: App_loadSelfcoreImage       |    6.863
SBL Stage1: PBIST Positive Tests        |    0.268
SBL Stage1: PBIST Negative Tests        |    0.678
----------------------------------------|--------------
SBL Stage1: Total time taken            |   58.209


SBL Stage2 boot time breakdown          |   Time (ms)
----------------------------------------|--------------
SBL Stage2: System_init                 |    2.146
SBL Stage2: Board_init                  |    0.000
SBL Stage2: FreeRtosTask Create         |    0.386
SBL Stage2: SBL Drivers_open            |   26.164
SBL Stage2: App_loadImages              |    5.273
SBL Stage2: App_loadMCUImages           |    4.809
SBL Stage2: App_loadLinuxImages         |   17.097
----------------------------------------|--------------
SBL Stage2: Total time taken            |   55.877

- The emmc driver initialization is done as part of Drivers_open.

- The time taken for Sciclient Get Version can be avoided if the version check is disabled

- Out of the ~38 ms taken for System Init is mostly attributed to DDR initialization.

### SBL EMMC (HS)

- Software/Application used        : sbl_emmc_linux_multistage, ipc_rpmsg_echo_linux, linux and HSM App Images
- Cores booted by stage1 SBL       : wkup-r5f0-0
- Cores booted by stage2 SBL       : hsm-m4f0-0 mcu-r5f0-0 a530-0
- Size of images loaded by stage1  : 234 KB
- Size of images loaded by stage2  : 1091 KB
- Boot Media Clock                 : 200.00 MHz
- Mode                             : HS400

SBL Stage1 boot time breakdown          |   Time (ms)
----------------------------------------|--------------
SBL Stage1: System_init                 |   28.816
SBL Stage1: Board_init                  |    0.092
SBL Stage1: Drivers_open                |    0.000
SBL Stage1: SBL Drivers_open            |   21.907
SBL Stage1: Board_driversOpen           |    0.000
SBL Stage1: App_loadSelfcoreImage       |    6.536
SBL Stage1: PBIST Positive Tests        |    0.265
SBL Stage1: PBIST Negative Tests        |    0.685
----------------------------------------|--------------
SBL Stage1: Total time taken            |   58.304


SBL Stage2 boot time breakdown          |   Time (ms)
----------------------------------------|--------------
SBL Stage2: System_init                 |    2.153
SBL Stage2: Board_init                  |    0.000
SBL Stage2: FreeRtosTask Create         |    0.385
SBL Stage2: SBL Drivers_open            |   26.405
SBL Stage2: App_loadImages              |    5.427
SBL Stage2: App_loadMCUImages           |    4.706
SBL Stage2: App_loadLinuxImages         |   15.204
----------------------------------------|--------------
SBL Stage2: Total time taken            |   54.282

- The emmc driver initialization is done as part of Drivers_open.

- The time taken for Sciclient Get Version can be avoided if the version check is disabled

- Out of the ~38 ms taken for System Init is mostly attributed to DDR initialization.

