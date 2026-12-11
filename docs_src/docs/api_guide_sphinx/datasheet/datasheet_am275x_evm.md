# Datasheet

This datasheet provides the performance numbers of various device drivers in FreeRTOS SDK for {{ VAR_SOC_NAME }}

## Generic Setup details

SOC Details             | Values
------------------------|------------------------------
Core                    | R5F
Core Operating Speed    | 1000 MHz
Cache Status            | Enabled

SOC Details             | Values
------------------------|------------------------------
Core                    | C75
Core Operating Speed    | 1000 MHz
Cache Status            | Enabled

Optimization Details    | Values
------------------------|------------------------------
Build Profile           | Release
R5F Compiler flags      | -mcpu=cortex-r5 -mfloat-abi=hard -mfpu=vfpv3-d16 -Wall -Werror -g -mthumb -Wno-gnu-variable-sized-type-not-at-end -Wno-unused-function
R5F Linker flags        | -Wl,--diag_suppress=10063 -Wl,--ram_model -Wl,--reread_libs
Code Placement          | MSRAM
Data Placement          | MSRAM
C7 Compiler flags       | -mv7524  --abi=eabi -q -mo -pden -pds=238 -pds=880 -pds1110 --endian=little  --disable_inlining -ea.se71 --emit_warnings_as_errors --diag_suppress=770 --diag_suppress=69 --diag_suppress=70 -Dxdc_target_name__=C71 --opt_level=3 --symdebug:none
C7 Linker flags         | --silicon_version=7524 -z --emit_warnings_as_errors --diag_suppress=10063 --ram_model --warn_sections -q -x --mapfile_contents=sym_defs
Code Placement          | MSRAM / L2RAM
Data Placement          | MSRAM / L2RAM

## Performance Numbers
### EMMC

Mode   | Data size(MiB) | Write speed(MiBps) | Read speed(MiBps)
-------|----------------|--------------------|-----------------
SDR50  |     0.12	      |       11.00        | 37.34
DDR50  | 	 0.12       |       34.74        | 61.30
HS200  | 	 0.12       |       49.23        | 96.38

### Ethernet AVB
For Ethernet AVB performance refer [Ethernet AVB Performance](../components/networking/enet_lld/eavb_performance.md)

### Ethernet
For Ethernet performance refer [Ethernet Performance](../components/networking/enet_lld/enet_cpsw_performance_am275x.md)

### HYPERRAM with cache enabled

For R5 core:-

ECC         | Transfer Mode  | Write speed(MiBps) | Read speed(MiBps)
------------|----------------|--------------------|-------------------
Disabled    |     CPU        |      95.65         |        70.66
Disabled    |     BCDMA      |      144.68         |        144.46
enabled     |     CPU        |      79.52         |        68.53
enabled     |     BCDMA      |      109.11         |        136.58

For c7x core:-

ECC         | Transfer Mode  | Write speed(MiBps) | Read speed(MiBps)
------------|----------------|--------------------|-------------------
Disabled    |     CPU        |      145.32        |        72.39
Disabled    |     BCDMA      |      144.04        |        143.82
enabled     |     CPU        |      109.48        |        70.36
enabled     |     BCDMA      |      108.63        |        136.01

### HYPERRAM XIP benchmark
- Core :	R5F
- Core Operating Speed : 800 MHz

- Software/Application used : hyperRam_xip_benchmark

- 1) FIR operation

Caching status                          | Cycles taken
----------------------------------------|-------------
Code/Data fully cached                  |    23916
Code/Data not cached                    |    49184
Code/Data not cached 1 of 10 iterations |    26444

- 2) MEMCPY operation

Caching status                          | Cycles taken
----------------------------------------|-------------
Code/Data fully cached                  |    1565
Code/Data not cached                    |    4649
Code/Data not cached 1 of 10 iterations |    1875

### I2C

- Data write/read throughput measured at 100 kHz and 400 kHz, in polling and interrupt transfer modes
- MiB/s computed from Data Size / Transfer Time (firmware's floating-point throughput print does not render on this build; transfer time is measured directly)

**r5f0-0:**

Mode      | Freq    | Data Size (B) | Write MiB/s | Write Time (us) | Read MiB/s | Read Time (us)
----------|---------|---------------|-------------|------------------|------------|---------------
POLLING     | 100 kHz    | 64           |      0.010      |       6063        |      0.010   |       6171
POLLING     | 100 kHz    | 128          |      0.010      |      11822        |      0.010   |      11931
POLLING     | 100 kHz    | 256          |      0.010      |      23341        |      0.010   |      23449
POLLING     | 400 kHz    | 64           |      0.039      |       1570        |      0.038   |       1598
POLLING     | 400 kHz    | 128          |      0.040      |       3057        |      0.040   |       3086
POLLING     | 400 kHz    | 256          |      0.040      |       6033        |      0.040   |       6062
INTERRUPT   | 100 kHz    | 64           |      0.010      |       6061        |      0.010   |       6172
INTERRUPT   | 100 kHz    | 128          |      0.010      |      11820        |      0.010   |      11932
INTERRUPT   | 100 kHz    | 256          |      0.010      |      23339        |      0.010   |      23451
INTERRUPT   | 400 kHz    | 64           |      0.039      |       1568        |      0.038   |       1600
INTERRUPT   | 400 kHz    | 128          |      0.040      |       3056        |      0.040   |       3087
INTERRUPT   | 400 kHz    | 256          |      0.040      |       6032        |      0.040   |       6063

**wkup-r5f0-0:**

Mode      | Freq    | Data Size (B) | Write MiB/s | Write Time (us) | Read MiB/s | Read Time (us)
----------|---------|---------------|-------------|------------------|------------|---------------
POLLING     | 100 kHz    | 64           |      0.010      |       6065        |      0.010   |       6174
POLLING     | 100 kHz    | 128          |      0.010      |      11824        |      0.010   |      11933
POLLING     | 100 kHz    | 256          |      0.010      |      23343        |      0.010   |      23452
POLLING     | 400 kHz    | 64           |      0.039      |       1571        |      0.038   |       1600
POLLING     | 400 kHz    | 128          |      0.040      |       3059        |      0.040   |       3088
POLLING     | 400 kHz    | 256          |      0.040      |       6035        |      0.040   |       6063
INTERRUPT   | 100 kHz    | 64           |      0.010      |       6063        |      0.010   |       6175
INTERRUPT   | 100 kHz    | 128          |      0.010      |      11823        |      0.010   |      11934
INTERRUPT   | 100 kHz    | 256          |      0.010      |      23342        |      0.010   |      23453
INTERRUPT   | 400 kHz    | 64           |      0.039      |       1571        |      0.038   |       1602
INTERRUPT   | 400 kHz    | 128          |      0.040      |       3059        |      0.040   |       3090
INTERRUPT   | 400 kHz    | 256          |      0.040      |       6035        |      0.040   |       6066

### IPC

#### IPC NOTIFY

- 10000 messages are sent and average one way message latency is measured

Local Core      | Remote Core   | Average Message Latency (us)
----------------|---------------|------------------------------
c75ss0-0	| c75ss1-0	| 1.595
 r5f0-0	| r5f0-1	| 1.168
 r5f0-0	| r5f1-0	| 1.281
 r5f0-0	| r5f1-1	| 1.161
 r5f0-0	| c75ss0-0	| 1.172
 r5f0-0	| c75ss1-0	| 1.167
#### IPC RPMSG

1000 messages are sent and average one way message latency is measured:

| Local Core | Remote Core | Message Size | Average Message Latency (us) | Max Latency (us) |
|------------|-------------|--------------|------------------------------|------------------|
| r5f0-0 | r5f0-1 | 32 | 7.000 | 7 |
| r5f0-0 | r5f0-1 | 64 | 8.500 | 8 |
| r5f0-0 | r5f0-1 | 112 | 10.500 | 10 |
| r5f0-0 | r5f1-0 | 32 | 6.666 | 7 |
| r5f0-0 | r5f1-0 | 64 | 8.500 | 8 |
| r5f0-0 | r5f1-0 | 112 | 10.500 | 10 |
| r5f0-0 | r5f1-1 | 32 | 7.000 | 7 |
| r5f0-0 | r5f1-1 | 64 | 8.500 | 8 |
| r5f0-0 | r5f1-1 | 112 | 10.666 | 11 |
| r5f0-0 | c75ss0-0 | 32 | 8.833 | 9 |
| r5f0-0 | c75ss0-0 | 64 | 9.000 | 9 |
| r5f0-0 | c75ss0-0 | 112 | 10.333 | 10 |
| r5f0-0 | c75ss1-0 | 32 | 8.500 | 8 |
| r5f0-0 | c75ss1-0 | 64 | 9.166 | 9 |
| r5f0-0 | c75ss1-0 | 112 | 10.166 | 10 |

### OSPI NOR Flash
**wkup-r5f0-0:**

 - PHY condition: enabled
 - Flash type: SERIAL NOR
 - Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
 - Temperature: 48.57

Non-DQS Tuning Algorithm    |    Tuning Time (ms)
----------------------------|------------------------
Default Tuning Window       |          1.04  ms
Fast Tuning Window          |          0.43  ms

 - Flash type: SERIAL NOR
 - Flash protocol: FLASH_CFG_PROTO_8D_8D_8D

DQS Tuning Algorithm        |    Tuning Time (ms)
----------------------------|------------------------
Default Tuning Window       |          5.41 ms
Fast Tuning Window          |          5.43 ms

 - Flash frequency: 25Mhz
 - Flash protocol: FLASH_CFG_PROTO_8D_8D_8D
 - Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|-----------------|-----------|-------------|-------------------|------------------|
| 1 | DAC | No | 0.44 | 3.09 |
| 1 | DAC | Yes | 0.45 | 48.73 |

 - Flash frequency: 50Mhz
 - Flash protocol: FLASH_CFG_PROTO_1S_1S_1S
 - Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|-----------------|-----------|-------------|-------------------|------------------|
| 1 | DAC | No | 0.42 | 6.24 |
| 1 | DAC | Yes | 0.42 | 6.23 |

 - Flash frequency: 50Mhz
 - Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
 - Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|-----------------|-----------|-------------|-------------------|------------------|
| 1 | DAC | No | 0.45 | 4.57 |
| 1 | DAC | Yes | 0.45 | 48.73 |

 - Flash frequency: 133Mhz
 - Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
 - Phy Condition: enabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|-----------------|-----------|-------------|-------------------|------------------|
| 1 | DAC | No | 0.44 | 7.20 |
| 1 | DAC | Yes | 0.44 | 124.63 |

 - Flash frequency: 133Mhz
 - Flash protocol: FLASH_CFG_PROTO_8D_8D_8D
 - Phy Condition: enabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|-----------------|-----------|-------------|-------------------|------------------|
| 1 | DAC | No | 0.45 | 7.67 |
| 1 | DAC | Yes | 0.45 | 233.95 |

 - Flash frequency: 166Mhz
 - Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
 - Phy Condition: enabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|-----------------|-----------|-------------|-------------------|------------------|
| 1 | DAC | No | 0.44 | 8.27 |
| 1 | DAC | Yes | 0.44 | 153.28 |

 - Flash frequency: 166Mhz
 - Flash protocol: FLASH_CFG_PROTO_8D_8D_8D
 - Phy Condition: enabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|-----------------|-----------|-------------|-------------------|------------------|
| 1 | DAC | No | 0.45 | 8.74 |
| 1 | DAC | Yes | 0.45 | 283.78 |

 - Flash frequency: 25Mhz
 - Flash protocol: FLASH_CFG_PROTO_8D_8D_8D
 - Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|-----------------|-----------|-------------|-------------------|------------------|
| 1 | INDAC | No | 0.45 | 21.05 |

 - Flash frequency: 50Mhz
 - Flash protocol: FLASH_CFG_PROTO_1S_1S_1S
 - Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|-----------------|-----------|-------------|-------------------|------------------|
| 1 | INDAC | No | 0.42 | 6.25 |

 - Flash frequency: 50Mhz
 - Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
 - Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|-----------------|-----------|-------------|-------------------|------------------|
| 1 | INDAC | No | 0.45 | 21.04 |

**c75ss0:**

 - PHY condition: enabled
 - Flash type: SERIAL NOR
 - Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
 - Temperature: 51.86

Non-DQS Tuning Algorithm    |    Tuning Time (ms)
----------------------------|------------------------
Default Tuning Window       |          0.97  ms
Fast Tuning Window          |          0.41  ms

 - Flash type: SERIAL NOR
 - Flash protocol: FLASH_CFG_PROTO_8D_8D_8D

DQS Tuning Algorithm        |    Tuning Time (ms)
----------------------------|------------------------
Default Tuning Window       |          4.94 ms
Fast Tuning Window          |          4.94 ms

 Flash frequency: 25Mhz
 - Flash protocol: FLASH_CFG_PROTO_8D_8D_8D
 - Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|-----------------|-----------|-------------|-------------------|------------------|
| 1 | DAC | No | 0.44 | 5.87 |
| 1 | DAC | Yes | 0.44 | 49.85 |

 - Flash frequency: 50Mhz
 - Flash protocol: FLASH_CFG_PROTO_1S_1S_1S
 - Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|-----------------|-----------|-------------|-------------------|------------------|
| 1 | DAC | No | 0.42 | 6.23 |
| 1 | DAC | Yes | 0.42 | 6.25 |

 - Flash frequency: 50Mhz
 - Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
 - Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|-----------------|-----------|-------------|-------------------|------------------|
| 1 | DAC | No | 0.44 | 8.49 |
| 1 | DAC | Yes | 0.44 | 49.86 |

 - Flash frequency: 133Mhz
 - Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
 - Phy Condition: enabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|-----------------|-----------|-------------|-------------------|------------------|
| 1 | DAC | No | 0.44 | 11.96 |
| 1 | DAC | Yes | 0.44 | 132.26 |

 - Flash frequency: 133Mhz
 - Flash protocol: FLASH_CFG_PROTO_8D_8D_8D
 - Phy Condition: enabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|-----------------|-----------|-------------|-------------------|------------------|
| 1 | DAC | No | 0.44 | 13.34 |
| 1 | DAC | Yes | 0.44 | 262.43 |

 - Flash frequency: 166Mhz
 - Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
 - Phy Condition: enabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|-----------------|-----------|-------------|-------------------|------------------|
| 1 | DAC | No | 0.44 | 14.62 |
| 1 | DAC | Yes | 0.44 | 165.01 |

 - Flash frequency: 166Mhz
 - Flash protocol: FLASH_CFG_PROTO_8D_8D_8D
 - Phy Condition: enabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|-----------------|-----------|-------------|-------------------|------------------|
| 1 | DAC | No | 0.44 | 16.63 |
| 1 | DAC | Yes | 0.44 | 326.70 |

 - Flash frequency: 25Mhz
 - Flash protocol: FLASH_CFG_PROTO_8D_8D_8D
 - Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|-----------------|-----------|-------------|-------------------|------------------|
| 1 | INDAC | No | 0.45 | 21.82 |

 - Flash frequency: 50Mhz
 - Flash protocol: FLASH_CFG_PROTO_1S_1S_1S
 - Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|-----------------|-----------|-------------|-------------------|------------------|
| 1 | INDAC | No | 0.42 | 6.25 |

 - Flash frequency: 50Mhz
 - Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
 - Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|-----------------|-----------|-------------|-------------------|------------------|
| 1 | INDAC | No | 0.44 | 21.82 |

### XIP Benchmark
- Core :	R5F
- Core Operating Speed : 800 MHz

- Software/Application used : xip_benchmark

- 1) FIR operation

Caching status                          | Cycles taken
----------------------------------------|-------------
Code/Data fully cached                  |    23916
Code/Data not cached                    |    108398
Code/Data not cached 1 of 10 iterations |    32366

- 2) MEMCPY operation

Caching status                          | Cycles taken
----------------------------------------|-------------
Code/Data fully cached                  |    1564
Code/Data not cached                    |    8817
Code/Data not cached 1 of 10 iterations |    2291

## Latency

### ARM R5F - Memory Access latency
- [32-BIT READ] Self TCM Access Average Latency Per Byte: 1.054688 ns
- [32-BIT READ] MSRAM Access Average Latency Per Byte: 9.132812 ns
- [32-BIT READ] Non-Self TCM Access Average Latency Per Byte: 35.320312 ns

- [64-BIT READ] Self TCM Access Average Latency Per Byte: 0.300781 ns
- [64-BIT READ] MSRAM Access Average Latency Per Byte: 4.617188 ns
- [64-BIT READ] Non-Self TCM Access Average Latency Per Byte: 17.660156 ns

### C7x - Memory Access latency

- [32-BIT READ] L2RAM Access Average Latency Per Byte: 2.023438 ns
- [32-BIT READ] MSRAM Access Average Latency Per Byte: 2.953125 ns

- [64-BIT READ] L2RAM Access Average Latency Per Byte: 1.167969 ns
- [64-BIT READ] MSRAM Access Average Latency Per Byte: 1.242188 ns

### MCASP (audio) Latency
 - MCASP operating at 48KHz, I2C mode
 - RX to TX pin to pin latency is measured
 - Rx To Tx pin to pin latency ~126us

## SBL Performance

### SBL OSPI NOR (HS-FS)

- Software/Application used        : sbl_ospi, ipc_rpmsg_echo
- Cores booted by SBL              : r5fss0-0 r5fss0-1 r5fss1-0 r5fss1-1 c75ss0-0 c75ss1-0
- Size of images loaded            : 488 KB
- Boot Media Clock                 : 166.667 MHz
- Mode                             : PHY enabled, DMA enabled
- Protocol                         : 8D-8D-8D

SBL boot time breakdown          |   Time (us)
---------------------------------|--------------
TIFS init                        |        296
System_init                      |       2669
Board_init                       |          6
FreeRtosTask Create              |        258
Drivers_open                     |       5791
Board_driversOpen                |        159
sciServer_init                   |      15077
SBL Drivers_open                 |       3211
SBL Board_driversOpen            |       5861
Sciclient Get Version            |       6607
R5FSS0_0 Image Load              |       17519
R5FSS0_1 Image Load              |       2437
R5FSS1_0 Image Load              |       2439
R5FSS1_1 Image Load              |       2419
DSP 0 Image Load                 |       7814
DSP 1 Image Load                 |       7701
---------------------------------|--------------
SBL Total Time Taken             |      82545

### SBL Fast-xSPI NOR (HS-FS)

- Software/Application used        : sbl_ospi, ipc_rpmsg_echo
- Cores booted by SBL              : r5fss0-0 r5fss0-1 r5fss1-0 r5fss1-1 c75ss0-0 c75ss1-0
- Size of images loaded            : 463 KB
- Boot Media Clock                 : 133.333 MHz
- Mode                             : PHY enabled, DMA enabled
- Protocol                         : 8D-8D-8D

SBL boot time breakdown          |   Time (us)
---------------------------------|--------------
TIFS init                        |        296
System_init                      |       2743
Board_init                       |          7
FreeRtosTask Create              |        255
Drivers_open                     |       5789
Board_driversOpen                |        159
sciServer_init                   |      15090
SBL Drivers_open                 |       3212
SBL Board_driversOpen            |       5810
Sciclient Get Version            |       6608
R5FSS0_0 Image Load              |       2188
R5FSS0_1 Image Load              |       1652
R5FSS1_0 Image Load              |       1651
R5FSS1_1 Image Load              |       1633
DSP 0 Image Load                 |       7020
DSP 1 Image Load                 |       6908
---------------------------------|--------------
SBL Total Time Taken             |      61021

#### R5FSS0_0 boot time using Fast-xSPI Bootmode

For how to enable Fast XSPI boot refer FAST_XSPI_BOOTMODE_GUIDE
 - GPIO toggle time from R5FSS0_0 (Measured from PORz)
   - 57 ms

 - Cores booted by SBL : r5fss0-0, r5fss0-1, r5fss1-0, r5fss1-1, c75ss0-0, c75ss1-0
 - R5FSS0-0 image size = ~ 1 MB and remaining cores by default ipc rpmsg images

#### C7x audio chime time using Fast-xSPI Bootmode

For how to enable Fast XSPI boot refer FAST_XSPI_BOOTMODE_GUIDE
 - C7x audio out time (Measured from PORz)
   - 131 ms

 - Cores booted by SBL : r5fss0-0, r5fss0-1, r5fss1-0, r5fss1-1, c75ss0-0, c75ss1-0
 - C75SS0-0 image size = ~ 1 MB and remaining cores by default ipc rpmsg images
 - Includes DAC configuration time

### SBL EMMC (HS-FS)

- Software/Application used        : sbl_emmc, ipc_rpmsg_echo
- Cores booted by SBL              : r5fss0-0 r5fss0-1 r5fss1-0 r5fss1-1 c75ss0-0 c75ss1-0
- Size of images loaded            : 488 KB
- Boot Media Clock                 : 200.00 MHz
- Mode                             : HS200

SBL boot time breakdown          |   Time (us)
---------------------------------|--------------
TIFS init                        |        335
System_init                      |      13449
Board_init                       |          6
FreeRtosTask Create              |        260
Drivers_open                     |       5799
Board_driversOpen                |        161
sciServer_init                   |        123
SBL Drivers_open                 |      61618
Sciclient Get Version            |       6646
R5FSS0_0 Image Load              |      19177
R5FSS0_1 Image Load              |      17144
R5FSS1_0 Image Load              |      17136
R5FSS1_1 Image Load              |      17129
DSP 0 Image Load                 |      19369
DSP 1 Image Load                 |      19280
---------------------------------|--------------
SBL Total Time Taken             |     208077
