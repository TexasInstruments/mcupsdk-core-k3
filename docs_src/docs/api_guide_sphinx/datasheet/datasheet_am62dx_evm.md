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

For CPSW performance refer [Ethernet Performance](../components/networking/enet_lld/enet_cpsw_performance_am62dx.md)

### DDR

- Software/Application used        : ddr_perf (10MB DDR-to-DDR memcpy, measured via DDR controller load/bandwidth counters)
- Measured on r5f0-0

DDR Bandwidth | Value (MiB/s)
--------------|--------------
Read          | 280
Write         | 318
Total         | 598

### EMMC

**a53:**

Mode   | Data size(MiB) | Write speed(MiBps) | Read speed(MiBps)
-------|----------------|--------------------|-----------------
SDR50  | 1              | 30.62              | 43.73
SDR50  | 4              | 40.25              | 44.24
SDR50  | 6              | 36.40              | 44.26
SDR50  | 32             | 37.86              | 44.31
SDR50  | 40             | 38.24              | 44.30
DDR50  | 1              | 51.80              | 81.19
DDR50  | 4              | 69.73              | 82.50
DDR50  | 6              | 70.16              | 82.60
DDR50  | 32             | 62.77              | 82.72
DDR50  | 40             | 64.52              | 82.72
HS200  | 1              | 37.63              | 162.97
HS200  | 4              | 79.58              | 173.18
HS200  | 6              | 110.17             | 173.63
HS200  | 32             | 92.58              | 174.20
HS200  | 40             | 97.21              | 174.21

**r5:**

Mode   | Data size(MiB) | Write speed(MiBps) | Read speed(MiBps)
-------|----------------|--------------------|-----------------
SDR50  | 1.00           | 8.48               | 42.05
SDR50  | 4.00           | 39.61              | 42.44
SDR50  | 6.00           | 39.59              | 41.26
SDR50  | 32.00          | 37.45              | 42.28
SDR50  | 40.00          | 37.80              | 42.32
DDR50  | 1.00           | 31.59              | 75.23
DDR50  | 4.00           | 54.61              | 76.48
DDR50  | 6.00           | 67.80              | 72.70
DDR50  | 32.00          | 60.68              | 75.96
DDR50  | 40.00          | 62.59              | 76.09
HS200  | 1.00           | 68.85              | 139.39
HS200  | 4.00           | 102.30             | 148.62
HS200  | 6.00           | 70.92              | 134.52
HS200  | 32.00          | 96.67              | 146.49
HS200  | 40.00          | 87.76              | 147.12

### I2C

- Data write/read throughput measured at 100 kHz and 400 kHz, in polling and interrupt transfer modes
- MiB/s computed from Data Size / Transfer Time (firmware's floating-point throughput print does not render on this build; transfer time is measured directly)

**a53:**

Mode      | Freq    | Data Size (B) | Write MiB/s | Write Time (us) | Read MiB/s | Read Time (us)
----------|---------|---------------|-------------|------------------|------------|---------------
POLLING     | 100 kHz    | 64           |      0.010      |       6065        |      0.010   |       6174
POLLING     | 100 kHz    | 128          |      0.010      |      11825        |      0.010   |      11934
POLLING     | 100 kHz    | 256          |      0.010      |      23344        |      0.010   |      23452
POLLING     | 400 kHz    | 64           |      0.039      |       1572        |      0.038   |       1601
POLLING     | 400 kHz    | 128          |      0.040      |       3060        |      0.040   |       3089
POLLING     | 400 kHz    | 256          |      0.040      |       6036        |      0.040   |       6065
INTERRUPT   | 100 kHz    | 64           |      0.010      |       6065        |      0.010   |       6177
INTERRUPT   | 100 kHz    | 128          |      0.010      |      11824        |      0.010   |      11938
INTERRUPT   | 100 kHz    | 256          |      0.010      |      23343        |      0.010   |      23456
INTERRUPT   | 400 kHz    | 64           |      0.039      |       1572        |      0.038   |       1605
INTERRUPT   | 400 kHz    | 128          |      0.040      |       3060        |      0.039   |       3093
INTERRUPT   | 400 kHz    | 256          |      0.040      |       6035        |      0.040   |       6068

**r5f0-0:**

Mode      | Freq    | Data Size (B) | Write MiB/s | Write Time (us) | Read MiB/s | Read Time (us)
----------|---------|---------------|-------------|------------------|------------|---------------
POLLING     | 100 kHz    | 64           |      0.010      |       6067        |      0.010   |       6175
POLLING     | 100 kHz    | 128          |      0.010      |      11825        |      0.010   |      11934
POLLING     | 100 kHz    | 256          |      0.010      |      23344        |      0.010   |      23453
POLLING     | 400 kHz    | 64           |      0.039      |       1572        |      0.038   |       1601
POLLING     | 400 kHz    | 128          |      0.040      |       3059        |      0.040   |       3089
POLLING     | 400 kHz    | 256          |      0.040      |       6035        |      0.040   |       6065
INTERRUPT   | 100 kHz    | 64           |      0.010      |       6064        |      0.010   |       6177
INTERRUPT   | 100 kHz    | 128          |      0.010      |      11824        |      0.010   |      11936
INTERRUPT   | 100 kHz    | 256          |      0.010      |      23343        |      0.010   |      23455
INTERRUPT   | 400 kHz    | 64           |      0.039      |       1571        |      0.038   |       1604
INTERRUPT   | 400 kHz    | 128          |      0.040      |       3059        |      0.039   |       3092
INTERRUPT   | 400 kHz    | 256          |      0.040      |       6035        |      0.040   |       6068

### IPC

#### IPC NOTIFY

- 10000 messages are sent and average one way message latency is measured.
- All cores are running from DDR with the exception of MCU-R5 from MSRAM

Local Core  | Remote Core | Average Message Latency (ns)
------------|-------------|------------------------------
mcu-r5f0-0	| c75ss0	| 1956ns
mcu-r5f0-0	| a530-0	| 1233ns
mcu-r5f0-0	| r5f0-0	| 1465ns
a530-0	| c75ss0	| 1950ns
c75ss0	| r5f0-0	| 1957ns
a530-0      | r5f0-0      |  1060ns

#### IPC RPMSG

- 1000 messages are sent and average one way message latency is measured

Local Core  | Remote Core | Message Size | Average Message Latency (us) | Max Latency (us)
------------|-------------|--------------|------------------------------|------------------
r5f0-0      | a530-0      | 4            | 7.789                        | 10
r5f0-0      | mcu-r5f0-0  | 4            | 9.691                        | 12
r5f0-0      | c75ss0      | 4            | 77.424                       | 96
r5f0-0      | a530-0      | 32           | 10.543                       | 14
r5f0-0      | a530-0      | 64           | 13.677                       | 18
r5f0-0      | a530-0      | 112          | 18.430                       | 25
r5f0-0      | mcu-r5f0-0  | 32           | 15.757                       | 20
r5f0-0      | mcu-r5f0-0  | 64           | 22.373                       | 30
r5f0-0      | mcu-r5f0-0  | 112          | 32.800                       | 43
r5f0-0      | c75ss0      | 32           | 86.281                       | 112
r5f0-0      | c75ss0      | 64           | 93.988                       | 122
r5f0-0      | c75ss0      | 112          | 110.168                      | 138


(OSPI_DATA_SHEET)=
### OSPI

**a53:**

- PHY condition: enabled
- Flash type: SERIAL NOR
- Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
- Temperature: 56.33

Non-DQS Tuning Algorithm    |    Tuning Time (ms)
----------------------------|------------------------
Default Tuning Window       |          1.50 ms
Fast Tuning Window          |          0.54 ms

- Flash type: SERIAL NOR
- Flash protocol: FLASH_CFG_PROTO_8D_8D_8D

DQS Tuning Algorithm        |    Tuning Time (ms)
----------------------------|------------------------
Default Tuning Window       |          9.52 ms
Fast Tuning Window          |          6.41 ms

- Flash frequency: 25Mhz
- Flash protocol: FLASH_CFG_PROTO_8D_8D_8D
- Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.44 | 0.73 |
| 5 | DAC | No | 0.44 | 0.73 |
| 10 | DAC | No | 0.45 | 0.73 |
| 1 | DAC | Yes | 0.44 | 49.83 |
| 5 | DAC | Yes | 0.44 | 49.86 |
| 10 | DAC | Yes | 0.44 | 49.86 |

- Flash frequency: 50Mhz
- Flash protocol: FLASH_CFG_PROTO_1S_1S_1S
- Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.42 | 0.54 |
| 5 | DAC | No | 0.42 | 0.54 |
| 10 | DAC | No | 0.42 | 0.54 |
| 1 | DAC | Yes | 0.42 | 6.25 |
| 5 | DAC | Yes | 0.42 | 6.25 |
| 10 | DAC | Yes | 0.42 | 6.25 |

- Flash frequency: 50Mhz
- Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
- Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.44 | 1.06 |
| 5 | DAC | No | 0.44 | 1.06 |
| 10 | DAC | No | 0.44 | 1.06 |
| 1 | DAC | Yes | 0.44 | 49.83 |
| 5 | DAC | Yes | 0.44 | 49.86 |
| 10 | DAC | Yes | 0.44 | 49.86 |

- Flash frequency: 133Mhz
- Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
- Phy Condition: enabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.43 | 1.58 |
| 5 | DAC | No | 0.43 | 1.58 |
| 10 | DAC | No | 0.44 | 1.58 |
| 1 | DAC | Yes | 0.43 | 132.09 |
| 5 | DAC | Yes | 0.43 | 132.30 |
| 10 | DAC | Yes | 0.43 | 132.33 |

- Flash frequency: 133Mhz
- Flash protocol: FLASH_CFG_PROTO_8D_8D_8D
- Phy Condition: enabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.44 | 1.67 |
| 5 | DAC | No | 0.44 | 1.67 |
| 10 | DAC | No | 0.44 | 1.67 |
| 1 | DAC | Yes | 0.44 | 261.75 |
| 5 | DAC | Yes | 0.44 | 262.54 |
| 10 | DAC | Yes | 0.44 | 262.65 |

- Flash frequency: 166Mhz
- Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
- Phy Condition: enabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.43 | 1.77 |
| 5 | DAC | No | 0.43 | 1.77 |
| 10 | DAC | No | 0.44 | 1.77 |
| 1 | DAC | Yes | 0.43 | 164.74 |
| 5 | DAC | Yes | 0.43 | 165.05 |
| 10 | DAC | Yes | 0.44 | 165.09 |

- Flash frequency: 166Mhz
- Flash protocol: FLASH_CFG_PROTO_8D_8D_8D
- Phy Condition: enabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.44 | 1.89 |
| 5 | DAC | No | 0.44 | 1.89 |
| 10 | DAC | No | 0.44 | 1.89 |
| 1 | DAC | Yes | 0.44 | 325.69 |
| 5 | DAC | Yes | 0.44 | 326.92 |
| 10 | DAC | Yes | 0.44 | 327.07 |

- Flash frequency: 25Mhz
- Flash protocol: FLASH_CFG_PROTO_8D_8D_8D
- Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | INDAC | No | 0.44 | 15.60 |
| 5 | INDAC | No | 0.44 | 15.60 |
| 10 | INDAC | No | 0.44 | 15.60 |

- Flash frequency: 50Mhz
- Flash protocol: FLASH_CFG_PROTO_1S_1S_1S
- Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | INDAC | No | 0.41 | 6.25 |
| 5 | INDAC | No | 0.42 | 6.25 |
| 10 | INDAC | No | 0.42 | 6.25 |

- Flash frequency: 50Mhz
- Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
- Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | INDAC | No | 0.44 | 15.60 |
| 5 | INDAC | No | 0.44 | 15.60 |
| 10 | INDAC | No | 0.44 | 15.60 |

**r5f0-0:**

- PHY condition: enabled
- Flash type: SERIAL NOR
- Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
- Temperature: 55.95

Non-DQS Tuning Algorithm    |    Tuning Time (ms)
----------------------------|------------------------
Default Tuning Window       |          1.67 ms
Fast Tuning Window          |          0.61 ms

- Flash type: SERIAL NOR
- Flash protocol: FLASH_CFG_PROTO_8D_8D_8D

DQS Tuning Algorithm        |    Tuning Time (ms)
----------------------------|------------------------
Default Tuning Window       |          10.12 ms
Fast Tuning Window          |          6.71 ms

- Flash frequency: 25Mhz
- Flash protocol: FLASH_CFG_PROTO_8D_8D_8D
- Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.42 | 2.74 |
| 5 | DAC | No | 0.43 | 2.74 |
| 10 | DAC | No | 0.43 | 2.74 |
| 1 | DAC | Yes | 0.43 | 48.72 |
| 5 | DAC | Yes | 0.43 | 48.76 |
| 10 | DAC | Yes | 0.43 | 48.76 |

- Flash frequency: 50Mhz
- Flash protocol: FLASH_CFG_PROTO_1S_1S_1S
- Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.40 | 5.88 |
| 5 | DAC | No | 0.40 | 5.88 |
| 10 | DAC | No | 0.40 | 5.88 |
| 1 | DAC | Yes | 0.40 | 6.23 |
| 5 | DAC | Yes | 0.40 | 6.23 |
| 10 | DAC | Yes | 0.40 | 6.23 |

- Flash frequency: 50Mhz
- Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
- Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.43 | 3.99 |
| 5 | DAC | No | 0.42 | 3.99 |
| 10 | DAC | No | 0.43 | 3.99 |
| 1 | DAC | Yes | 0.43 | 48.73 |
| 5 | DAC | Yes | 0.42 | 48.76 |
| 10 | DAC | Yes | 0.43 | 48.76 |

- Flash frequency: 133Mhz
- Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
- Phy Condition: enabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.42 | 5.80 |
| 5 | DAC | No | 0.42 | 5.80 |
| 10 | DAC | No | 0.42 | 5.80 |
| 1 | DAC | Yes | 0.42 | 124.57 |
| 5 | DAC | Yes | 0.42 | 124.82 |
| 10 | DAC | Yes | 0.42 | 124.85 |

- Flash frequency: 133Mhz
- Flash protocol: FLASH_CFG_PROTO_8D_8D_8D
- Phy Condition: enabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.42 | 6.14 |
| 5 | DAC | No | 0.42 | 6.14 |
| 10 | DAC | No | 0.42 | 6.14 |
| 1 | DAC | Yes | 0.42 | 233.76 |
| 5 | DAC | Yes | 0.42 | 234.64 |
| 10 | DAC | Yes | 0.42 | 234.75 |

- Flash frequency: 166Mhz
- Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
- Phy Condition: enabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.42 | 6.48 |
| 5 | DAC | No | 0.42 | 6.48 |
| 10 | DAC | No | 0.42 | 6.48 |
| 1 | DAC | Yes | 0.42 | 153.19 |
| 5 | DAC | Yes | 0.42 | 153.57 |
| 10 | DAC | Yes | 0.42 | 153.62 |

- Flash frequency: 166Mhz
- Flash protocol: FLASH_CFG_PROTO_8D_8D_8D
- Phy Condition: enabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.42 | 6.83 |
| 5 | DAC | No | 0.42 | 6.83 |
| 10 | DAC | No | 0.42 | 6.83 |
| 1 | DAC | Yes | 0.42 | 283.48 |
| 5 | DAC | Yes | 0.42 | 284.75 |
| 10 | DAC | Yes | 0.42 | 284.91 |

- Flash frequency: 25Mhz
- Flash protocol: FLASH_CFG_PROTO_8D_8D_8D
- Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | INDAC | No | 0.42 | 12.81 |
| 5 | INDAC | No | 0.42 | 12.81 |
| 10 | INDAC | No | 0.42 | 12.81 |

- Flash frequency: 50Mhz
- Flash protocol: FLASH_CFG_PROTO_1S_1S_1S
- Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | INDAC | No | 0.40 | 6.25 |
| 5 | INDAC | No | 0.40 | 6.25 |
| 10 | INDAC | No | 0.40 | 6.25 |

- Flash frequency: 50Mhz
- Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
- Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | INDAC | No | 0.42 | 12.81 |
| 5 | INDAC | No | 0.42 | 12.81 |
| 10 | INDAC | No | 0.42 | 12.81 |

**mcu-r5f0-0:**

- PHY condition: enabled
- Flash type: SERIAL NOR
- Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
- Temperature: 56.79

Non-DQS Tuning Algorithm    |    Tuning Time (ms)
----------------------------|------------------------
Default Tuning Window       |          1.92 ms
Fast Tuning Window          |          0.67 ms

- Flash type: SERIAL NOR
- Flash protocol: FLASH_CFG_PROTO_8D_8D_8D

DQS Tuning Algorithm        |    Tuning Time (ms)
----------------------------|------------------------
Default Tuning Window       |          11.70 ms
Fast Tuning Window          |          7.91 ms

- Flash frequency: 25Mhz
- Flash protocol: FLASH_CFG_PROTO_8D_8D_8D
- Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.42 | 2.72 |
| 5 | DAC | No | 0.42 | 2.72 |
| 10 | DAC | No | 0.42 | 2.72 |
| 1 | DAC | Yes | 0.42 | 48.73 |
| 5 | DAC | Yes | 0.42 | 48.76 |
| 10 | DAC | Yes | 0.42 | 48.76 |

- Flash frequency: 50Mhz
- Flash protocol: FLASH_CFG_PROTO_1S_1S_1S
- Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.40 | 5.88 |
| 5 | DAC | No | 0.40 | 5.88 |
| 10 | DAC | No | 0.40 | 5.88 |
| 1 | DAC | Yes | 0.40 | 6.23 |
| 5 | DAC | Yes | 0.40 | 6.23 |
| 10 | DAC | Yes | 0.40 | 6.23 |

- Flash frequency: 50Mhz
- Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
- Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.42 | 3.78 |
| 5 | DAC | No | 0.42 | 3.78 |
| 10 | DAC | No | 0.42 | 3.78 |
| 1 | DAC | Yes | 0.42 | 48.73 |
| 5 | DAC | Yes | 0.42 | 48.76 |
| 10 | DAC | Yes | 0.42 | 48.76 |

- Flash frequency: 133Mhz
- Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
- Phy Condition: enabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.41 | 5.34 |
| 5 | DAC | No | 0.41 | 5.34 |
| 10 | DAC | No | 0.41 | 5.34 |
| 1 | DAC | Yes | 0.41 | 124.59 |
| 5 | DAC | Yes | 0.41 | 124.82 |
| 10 | DAC | Yes | 0.41 | 124.85 |

- Flash frequency: 133Mhz
- Flash protocol: FLASH_CFG_PROTO_8D_8D_8D
- Phy Condition: enabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.41 | 5.52 |
| 5 | DAC | No | 0.42 | 5.51 |
| 10 | DAC | No | 0.42 | 5.52 |
| 1 | DAC | Yes | 0.41 | 233.83 |
| 5 | DAC | Yes | 0.42 | 234.65 |
| 10 | DAC | Yes | 0.42 | 234.75 |

- Flash frequency: 166Mhz
- Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
- Phy Condition: enabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.41 | 5.93 |
| 5 | DAC | No | 0.41 | 5.93 |
| 10 | DAC | No | 0.42 | 5.93 |
| 1 | DAC | Yes | 0.41 | 153.21 |
| 5 | DAC | Yes | 0.41 | 153.58 |
| 10 | DAC | Yes | 0.42 | 153.62 |

- Flash frequency: 166Mhz
- Flash protocol: FLASH_CFG_PROTO_8D_8D_8D
- Phy Condition: enabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | DAC | No | 0.42 | 6.16 |
| 5 | DAC | No | 0.42 | 6.16 |
| 10 | DAC | No | 0.42 | 6.16 |
| 1 | DAC | Yes | 0.42 | 283.53 |
| 5 | DAC | Yes | 0.42 | 284.76 |
| 10 | DAC | Yes | 0.42 | 284.92 |

- Flash frequency: 25Mhz
- Flash protocol: FLASH_CFG_PROTO_8D_8D_8D
- Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | INDAC | No | 0.42 | 10.94 |
| 5 | INDAC | No | 0.42 | 10.94 |
| 10 | INDAC | No | 0.42 | 10.94 |

- Flash frequency: 50Mhz
- Flash protocol: FLASH_CFG_PROTO_1S_1S_1S
- Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | INDAC | No | 0.40 | 6.25 |
| 5 | INDAC | No | 0.40 | 6.25 |
| 10 | INDAC | No | 0.40 | 6.25 |

- Flash frequency: 50Mhz
- Flash protocol: FLASH_CFG_PROTO_8S_8S_8S
- Phy Condition: disabled

| Data Size(MiB) | READ MODE | DMA Enabled | Write Speed(mbps) | Read Speed(mbps) |
|---|---|---|---|---|
| 1 | INDAC | No | 0.42 | 10.95 |
| 5 | INDAC | No | 0.42 | 10.94 |
| 10 | INDAC | No | 0.42 | 10.94 |

### UDMA

- BCDMA block-copy throughput for various source/destination combinations (DDR, internal OCRAM)

**a53:**

Test                                                          | Throughput (MB/s)
--------------------------------------------------------------|-------------------
BCDMA Blockcpy DDR 1MB to DDR 1MB                              | 1004
BCDMA 2D Blockcpy INTERNAL(OCRAM) circular 1KB to DDR 1MB      | 2582
BCDMA 2D Blockcpy DDR 1MB to INTERNAL(OCRAM) circular 1KB      | 1616
BCDMA 2D Blockcpy DDR 4MB to INTERNAL(OCRAM) circular 4KB (20ms pacing) | 419
BCDMA 2D Blockcpy INTERNAL(OCRAM) circular 1KB to INTERNAL(OCRAM) circular 1KB | 2653

**r5f0-0:**

Test                                                          | Throughput (MB/s)
--------------------------------------------------------------|-------------------
BCDMA Blockcpy DDR 1MB to DDR 1MB                              | 1003
BCDMA 2D Blockcpy INTERNAL(OCRAM) circular 1KB to DDR 1MB      | 2569
BCDMA 2D Blockcpy DDR 1MB to INTERNAL(OCRAM) circular 1KB      | 1614
BCDMA 2D Blockcpy DDR 4MB to INTERNAL(OCRAM) circular 4KB (20ms pacing) | 419
BCDMA 2D Blockcpy INTERNAL(OCRAM) circular 1KB to INTERNAL(OCRAM) circular 1KB | 2640

## Latency

### GPIO latency

GPIO latency is measured by connecting 2 GPIOs externaly and configuring one GPIO as input and the other as output. Then 1 is written to GPIO output and
measure the time between writing 1 to GPIO output to rececving the interrupt at GPIO input.

Core      | GPIO In      | GPIO Out     | Latency (us)
----------|--------------|--------------|-------------
 mcu-r5f  | MCU_GPIO0_15 | MCU_GPIO0_16 |   2

### MCASP (audio) Latency

- MCASP operating at 48KHz, I2C mode
- RX to TX pin to pin latency is measured
- Rx To Tx pin to pin latency ~468us

### UART callback latency

UART callback latency is measured by measuring how long it takes to physically transmit a known-length string at the configured baud rate. This timing measurement is done when a 28bytes of data is send over different baud.

Core      | Baud    | Transmission Expected Latency (us) | Transmission Measured Latency (us) | Callback Latency (us)
----------|---------|-----------------------------------|-----------------------------------|---------------------
 mcu-r5f      | 1200         | 233434               | 233333               | 19
 mcu-r5f      | 2400         | 116717               | 116666               | 19
 mcu-r5f      | 4800         | 58367                | 58333                | 19
 mcu-r5f      | 9600         | 29229                | 29166                | 19
 mcu-r5f      | 19200        | 14575                | 14583                | 19
 mcu-r5f      | 38400        | 7290                 | 7291                 | 19
 mcu-r5f      | 57600        | 4857                 | 4861                 | 19
 mcu-r5f      | 115200       | 2429                 | 2430                 | 19
 a53ss0-0     | 1200         | 233434               | 233333               | 53
 a53ss0-0     | 2400         | 116717               | 116666               | 53
 a53ss0-0     | 4800         | 58367                | 58333                | 53
 a53ss0-0     | 9600         | 29229                | 29166                | 53
 a53ss0-0     | 19200        | 14575                | 14583                | 53
 a53ss0-0     | 38400        | 7290                 | 7291                 | 53
 a53ss0-0     | 57600        | 4857                 | 4861                 | 53
 a53ss0-0     | 115200       | 2429                 | 2430                 | 53
 c75ss0       | 1200         | 233434               | 233333               | 50
 c75ss0       | 2400         | 116717               | 116666               | 50
 c75ss0       | 4800         | 58367                | 58333                | 50
 c75ss0       | 9600         | 29229                | 29166                | 50
 c75ss0       | 19200        | 14575                | 14583                | 50
 c75ss0       | 38400        | 7290                 | 7291                 | 50
 c75ss0       | 57600        | 4857                 | 4861                 | 50
 c75ss0       | 115200       | 2429                 | 2430                 | 50
 r5f0-0       | 1200         | 233434               | 233333               | 34
 r5f0-0       | 2400         | 116717               | 116666               | 34
 r5f0-0       | 4800         | 58367                | 58333                | 34
 r5f0-0       | 9600         | 29229                | 29166                | 34
 r5f0-0       | 19200        | 14575                | 14583                | 34
 r5f0-0       | 38400        | 7290                 | 7291                 | 34
 r5f0-0       | 57600        | 4857                 | 4861                 | 34
 r5f0-0       | 115200       | 2429                 | 2430                 | 34

### Boot latency

- Measured from MCU_PORz to the first response of MCU-R5 and C7x cores
- OSPI boot mode with SBL running OSPI in 8D-8D-8D mode (Phy enabled, DMA enabled)
- HSM image size ~7KB
- MCU R5 image size ~1MB
- Boot time as observed in HS-FS device

#### MCU R5 boot time

- GPIO toggle time from MCUR5 main (Measured from MCU_PORz)
- 128 ms

#### C7x audio chime time

- C7x audio out time (Measured from MCU_PORz)
- Includes DAC configuration time
- 151 ms

## SBL Performance

### SBL OSPI (HS-FS)

- Software/Application used        : sbl_ospi_multistage, ipc_rpmsg_echo, and HSM App Images
- Cores booted by stage1 SBL       : r5f0-0
- Cores booted by stage2 SBL       : hsm-m4f0-0 mcu-r5f0-0 a530-0 c75ss0
- Size of images loaded by stage1  : 272 KB
- Size of images loaded by stage2  : 269 KB
- Boot Media Clock                 : 166.667 MHz
- Mode                             : PHY enabled, DMA enabled
- Protocol                         : 8D-8D-8D

SBL Stage1 boot time breakdown          |   Time (ms)
----------------------------------------|--------------
SBL Stage1: System_init                 |   17.590
SBL Stage1: Board_init                  |    0.090
SBL Stage1: Drivers_open                |    0.001
SBL Stage1: SBL Drivers_open            |    0.202
SBL Stage1: Board_driversOpen           |    0.000
SBL Stage1: SBL Board_driversOpen       |    7.259
SBL Stage1: Sciclient Get Version       |    6.703
SBL Stage1: App_loadSelfcoreImage       |    5.731
SBL Stage1: App_waitForMcuPbist         |    0.004
----------------------------------------|--------------
SBL Stage1: Total time taken            |   37.582

SBL Stage2 boot time breakdown          |   Time (ms)
----------------------------------------|--------------
SBL Stage2: System_init                 |    1.935
SBL Stage2: Board_init                  |    0.003
SBL Stage2: FreeRtosTask Create         |    0.259
SBL Stage2: SBL Drivers_open            |    0.745
SBL Stage2: SBL Board_driversOpen       |    0.511
SBL Stage2: App_loadHSMImage            |    3.666
SBL Stage2: App_loadMCUImage            |    4.677
SBL Stage2: App_loadA53Images           |    5.810
SBL Stage2: App_loadDSPImage            |   14.387
----------------------------------------|--------------
SBL Stage2: Total time taken            |   31.996

- Here the CPU load or section copy takes place from the OSPI memory to DDR, this would be slower that mem to mem copy.

- The time taken for Sciclient Get Version can be avoided if the version check is disabled

- Out of the ~17 ms taken for System Init is mostly attributed to DDR initialization.

### SBL EMMC (HS-FS)

- Software/Application used        : sbl_emmc_multistage, ipc_rpmsg_echo and HSM App Images
- Cores booted by stage1 SBL       : r5f0-0
- Cores booted by stage2 SBL       : hsm-m4f0-0 mcu-r5f0-0 r5f0-0 a530-0 c75ss0
- Size of images loaded by stage1  : 262 KB
- Size of images loaded by stage2  : 475 KB
- Boot Media Clock                 : 200.000 MHz
- Mode                             : HS200

SBL Stage1 boot time breakdown          |   Time (ms)
----------------------------------------|--------------
SBL Stage1: System_init                 |   24.293
SBL Stage1: Board_init                  |    0.093
SBL Stage1: Drivers_open                |    0.000
SBL Stage1: SBL Drivers_open            |   21.793
SBL Stage1: Board_driversOpen           |    0.000
SBL Stage1: Sciclient Get Version       |    6.798
SBL Stage1: PBIST Positive Tests        |    0.169
SBL Stage1: PBIST Negative Tests        |    0.443
SBL Stage1: App_loadSelfcoreImage       |    7.639
----------------------------------------|--------------
SBL Stage1: Total time taken            |   61.231

SBL Stage2 boot time breakdown          |   Time (ms)
----------------------------------------|--------------
SBL Stage2: System_init                 |    1.827
SBL Stage2: Board_init                  |    0.003
SBL Stage2: FreeRtosTask Create         |    0.262
SBL Stage2: SBL Drivers_open            |   35.747
SBL Stage2: App_loadHSMImage            |    4.079
SBL Stage2: App_loadMCUImage            |    4.716
SBL Stage2: App_loadA53Images           |    6.294
SBL Stage2: App_loadDSPImage            |    5.968
----------------------------------------|--------------
SBL Stage2: Total time taken            |   58.900

- The emmc driver initialization is done as part of Drivers_open.

- Out of the ~17 ms taken for System Init is mostly attributed to DDR initialization.

