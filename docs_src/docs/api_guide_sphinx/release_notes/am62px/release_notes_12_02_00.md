# Release Notes 12.02.00

```{contents}
```

```{attention}
Also refer to individual module pages for more details on each feature, unsupported features, important usage guidelines.
```

```{note}
The examples will show usage of SW modules and APIs on a specific CPU instance and OS combination.  Unless explicitly noted otherwise, the SW modules would work in both FreeRTOS and no-RTOS environment.
```

## Device and Validation Information

SOC    | Supported CPUs              | EVM                                                    | Host PC
-------|-----------------------------|--------------------------------------------------------|-----------------------------------
AM62P  | MCU R5F, WKUP R5F           | {{ VAR_BOARD_NAME }} EVM (referred to as am62px-sk in code) | Windows 10 64b or Ubuntu 22.04 64b

## Features Added in This Release

Feature                                                                                      | Module
---------------------------------------------------------------------------------------------|-----------------------------------
 MCU+SDK shall generate SBOM report in SPDX format                                     | Documentation
 SDK shall load the HSM firmware directly to HSM RAM                                         | BOOTLOADER
 Partial I/O LPM Mode Should support Initating Entry from MCU Core                           | DM
 MCU+ SDK shall support the KEY INFO extension for the KEYRING support                       | CRYPTO
 Publish early display using DM R5 SBL for cluster applications                              | Display 
 Multicore timesync is integrated to EthFw                                                   | ENET

## Experimental Features


None

## Dependent Tools and Compiler Information
```{attention}
It is recommended to use the TIFS version provided with the release for ensuring compatibility between TIFS and device manager. Using the TIFS from different MCU+SDK release is not recommended and may cause TIFS/ DM functionality to break.
```

Tools/Components        | Supported CPUs           | Version
------------------------|--------------------------|-----------------------
Code Composer Studio    | MCU-R5F, C75               | 20.3.1
SysConfig               | MCU-R5F, DM-R5F, C75       | 1.28.1, build 4785
TI ARM CLANG            | MCU-R5F, WKUP-R5F          | 4.0.5.LTS
GCC AARCH64             | A53                        | 9.2-2019.12
FreeRTOS Kernel         | MCU-R5F, WKUP-R5F, C75, A53| 11.1.0

## SDK Components

### SYSFW / TIFS

| Item          | Link                                                                                      |
|---------------|-------------------------------------------------------------------------------------------|
| Version       | 12.02.02                                                                                  |
| Release Notes | [LINK](https://software-dl.ti.com/tisci/esd/12_02_02/release_notes/release_notes.html)    |
| User Guide    | [LINK](https://software-dl.ti.com/tisci/esd/12_02_02/1_intro/TISCI.html)                  |


## Key Features

### OS Kernel

OS              | Supported CPUs            | SysConfig Support
----------------|---------------------------|-------------------
FreeRTOS Kernel | MCU-R5F, WKUP-R5F         | NA
FreeRTOS POSIX  | MCU-R5F                   | NA
No RTOS         | MCU-R5F, WKUP-R5F         | NA

### Driver Porting Layer (DPL)

Module            | Supported CPUs            | SysConfig Support | OS support
------------------|---------------------------|-------------------|------------------
Address Translate | MCU-R5F, WKUP-R5F         | Yes               | FreeRTOS, NORTOS
Cache             | MCU-R5F, WKUP-R5F         | Yes               | FreeRTOS, NORTOS
Clock             | MCU-R5F, WKUP-R5F         | Yes               | FreeRTOS, NORTOS
CycleCounter      | MCU-R5F, WKUP-R5F         | NA                | FreeRTOS, NORTOS
Debug             | MCU-R5F, WKUP-R5F         | Yes               | FreeRTOS, NORTOS
Heap              | MCU-R5F, WKUP-R5F         | NA                | FreeRTOS, NORTOS
Hwi               | MCU-R5F, WKUP-R5F         | Yes               | FreeRTOS, NORTOS
MPU               | MCU-R5F, WKUP-R5F         | Yes               | FreeRTOS, NORTOS
Semaphore         | MCU-R5F, WKUP-R5F         | NA                | FreeRTOS, NORTOS
Task              | MCU-R5F, WKUP-R5F         | NA                | FreeRTOS
Timer             | MCU-R5F, WKUP-R5F         | Yes               | FreeRTOS, NORTOS

### Secondary Bootloader (SBL)

SBL Mode  | Supported CPUs | SysConfig Support | PHY Support | DMA Support | OS support
----------|----------------|-------------------|-------------|-------------|--------------------------------------------------------
OSPI NOR  | WKUP-R5F       | Yes               | Yes         |   Yes       | NORTOS
EMMC      | WKUP-R5F       | Yes               | NA          |   NA        | NORTOS
UART      | WKUP-R5F       | Yes               | NA          |   No        | NORTOS

### SDL

SDL Module       | Supported CPUs | SysConfig Support
-----------------|----------------|-------------------
MCRC             |MCU-R5F         | No
ESM              |MCU-R5F         | No
VTM              |MCU-R5F         | No
DCC              |MCU-R5F         | No
ECC              |MCU-R5F         | No
RTI              |MCU-R5F         | No
POK              |MCU-R5F         | No
STOG             |MCU-R5F         | No
MTOG             |MCU-R5F         | No
PBIST            |MCU-R5F         | No
LBIST            |MCU-R5F         | No
ROM_CHECKSUM     |MCU-R5F         | No

### Networking

Module                      | Supported CPUs | SysConfig Support | OS Support  | Key features tested                                                                                                                                                                    | Key features not tested
----------------------------|----------------|-------------------|-------------|----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|--------------------------------------------------------------------------------------------------
TSN                         | WKUP-R5F       | NO                | FreeRTOS    | gPTP IEEE 802.1 AS-2020 compliant gPTP stack, End Nodes and Bridge mode support, YANG data model configuration  | Multi-Clock Domain
LwIP                        | WKUP-R5F       | YES               | FreeRTOS    | TCP/UDP IP networking stack with and without checksum offload enabled, TCP/UDP IP networking stack with server and client functionality, basic Socket APIs, netconn APIs and raw APIs, DHCP, ping, TCP iperf, scatter-gather, DSCP priority mapping, LwIP bridge, shared memory driver  | Other LwIP features
Ethernet driver (ENET)      | WKUP-R5F       | YES               | FreeRTOS    | Ethernet as port using CPSW,  MAC loopback and PHY loopback, Layer 2 MAC, Packet Timestamping, CPSW Switch, Policer and Classifier, MDIO Manual Mode, CBS (IEEE 802.1Qav) on CPSW, IET (IEEE 802.1Qbu) on CPSW, Strapped PHY (Early Ethernet), cut through switch on CPSW  | RMII mode

### SOC Device Drivers

For SOC device driver support information per CPU, refer to [BUILDSHEET].

### Board Device Drivers

Peripheral    | Supported CPUs         | SysConfig Support
--------------|------------------------|-------------------
EEPROM        | MCU-R5F, WKUP-R5F     | Yes
Ethernet PHY  | WKUP-R5F              | Yes
Flash         | WKUP-R5F              | Yes
LED           | MCU-R5F, WKUP-R5F     | Yes
PMIC          | MCU-R5F               | Yes

## Fixed Issues


<table>
<tr>
    <th> ID
    <th> Head Line
    <th> Module
</tr>
<tr>
    <td> <a href="https://sir.ext.ti.com/jira/browse/EXT_SITMPUSW-395">EXT_SITMPUSW-395</a>
    <td> Incorrect handling of the ERROR_INTR_STS register
    <td> -
</tr>
<tr>
    <td> <a href="https://sir.ext.ti.com/jira/browse/EXT_SITMPUSW-397">EXT_SITMPUSW-397</a>
    <td> False ITAP PASS is registered sporadically during eMMC tuning
    <td> -
</tr>
<tr>
    <td> <a href="https://sir.ext.ti.com/jira/browse/EXT_SITMPUSW-153">EXT_SITMPUSW-153</a>
    <td> MCU+ SDK CCS Project Build Generates Invalid/Redundant Boot Image Files
    <td> Build
</tr>
<tr>
    <td> <a href="https://sir.ext.ti.com/jira/browse/EXT_SITMPUSW-393">EXT_SITMPUSW-393</a>
    <td> Sitara Ethfw Incorrect sleep function
    <td> CPSW
</tr>
<tr>
    <td> <a href="https://sir.ext.ti.com/jira/browse/EXT_SITMPUSW-394">EXT_SITMPUSW-394</a>
    <td> ENET_RM_IOCTL_ALLOC_HW_PUSH_INST and ENET_RM_IOCTL_FREE_HW_PUSH_INST  not working
    <td> CPSW
</tr>
<tr>
    <td> <a href="https://sir.ext.ti.com/jira/browse/EXT_SITMPUSW-349">EXT_SITMPUSW-349</a>
    <td> VP_SYNC_LOST IRQ Flood in applications with higher preemptions
    <td> Display
</tr>
<tr>
    <td> <a href="https://sir.ext.ti.com/jira/browse/EXT_SITMPUSW-354">EXT_SITMPUSW-354</a>
    <td> Udma_defaultVirtToPhyFxn does not takes the compiler dependency into account
    <td> DMA
</tr>
<tr>
    <td> <a href="https://sir.ext.ti.com/jira/browse/EXT_SITMPUSW-348">EXT_SITMPUSW-348</a>
    <td> PRIMASK Implementation based critical sections
    <td> FreeRTOS
</tr>
<tr>
    <td> <a href="https://sir.ext.ti.com/jira/browse/EXT_SITMPUSW-407">EXT_SITMPUSW-407</a>
    <td> No implementation for portASSERT_IF_IN_ISR
    <td> FreeRTOS
</tr>
<tr>
    <td> <a href="https://sir.ext.ti.com/jira/browse/EXT_SITMPUSW-259">EXT_SITMPUSW-259</a>
    <td> eMMC retuning may be attempted during the initialization sequence
    <td> MMCSD
</tr>
<tr>
    <td> <a href="https://sir.ext.ti.com/jira/browse/EXT_SITMPUSW-258">EXT_SITMPUSW-258</a>
    <td> WKUP UART0 is not working in CallBack mode
    <td> UART
</tr>
</table>


## Known Issues


<table>
<tr>
    <th> ID
    <th> Head Line
    <th> Module
</tr>
<tr>
    <td> <a href="https://sir.ext.ti.com/jira/browse/EXT_SITMPUSW-367">EXT_SITMPUSW-367</a>
    <td> Adding the CPSW interface overrides the parent clock config from default config causing issues with MCSPI
    <td> CPSW
</tr>
<tr>
    <td> <a href="https://sir.ext.ti.com/jira/browse/EXT_SITMPUSW-410">EXT_SITMPUSW-410</a>
    <td> I2C driver waiting for Semaphore if error occurs
    <td> I2C
</tr>
<tr>
    <td> <a href="https://sir.ext.ti.com/jira/browse/EXT_SITMPUSW-28">EXT_SITMPUSW-28</a>
    <td> Outstanding mailbox messages prevent suspend
    <td> IPC
</tr>
<tr>
    <td> <a href="https://sir.ext.ti.com/jira/browse/EXT_SITMPUSW-368">EXT_SITMPUSW-368</a>
    <td> Incorrect handling of CRC errors in the context of eMMC tuning
    <td> MMCSD
</tr>
<tr>
    <td> <a href="https://sir.ext.ti.com/jira/browse/EXT_SITMPUSW-135">EXT_SITMPUSW-135</a>
    <td> RTC Test application failing intermittently.
    <td> RTC
</tr>
</table>


## Errata
<table>
<tr>
    <th> ID
    <th> Head Line
    <th> Module
    <th> SDK Status
    <th> Remarks
</tr>
<tr>
    <td> i2310
    <td> USART: Erroneous clear/trigger of timeout interrupt
    <td> UART
    <td> Implemented
    <td> Workaround implemented in UART_i2310WA() in the UART driver
</tr>
<tr>
    <td> i2311
    <td> USART: Spurious DMA Interrupts
    <td> UART
    <td> Implemented
    <td> FIFO trigger levels are always set to power-of-2 values via SysConfig
</tr>
<tr>
    <td> i2189
    <td> OSPI: Controller PHY Tuning Algorithm
    <td> OSPI
    <td> Implemented
    <td> PHY tuning algorithm implemented in OSPI driver per SPRACT2
</tr>
<tr>
    <td> i2249
    <td> OSPI: Internal PHY Loopback and Internal Pad Loopback clocking modes with DDR timing inoperable
    <td> OSPI
    <td> Implemented
    <td> SDK uses only unaffected clocking modes (DQS with PHY or No PHY mode)
</tr>
<tr>
    <td> i2383
    <td> OSPI: 2-byte address is not supported in PHY DDR mode
    <td> OSPI
    <td> Application Related
    <td> Application must configure 3-byte or 4-byte addressing mode for OSPI flash
</tr>
<tr>
    <td> i2431
    <td> BCDMA: RX Channel can lockup in certain scenarios
    <td> BCDMA
    <td> Implemented
    <td> SDK drivers set TR EOP flag (TR_FLAGS_EOP=1) and PDMA Z parameter (fifoCnt) to non-zero per workaround
</tr>
<tr>
    <td> i2436
    <td> BCDMA: BCDMA RX_IGNORE_LONG setting in RX CHAN CFG register doesn't work
    <td> BCDMA
    <td> N/A
    <td> RX_IGNORE_LONG is not used in SDK (ignoreLongPkts defaults to FALSE); errata condition cannot be triggered
</tr>
<tr>
    <td> i2409
    <td> USB: USB2 PHY locks up due to short suspend
    <td> USB
    <td> N/A
    <td> USB is not supported in AM62Px MCU+SDK
</tr>
<tr>
    <td> i2410
    <td> Boot: ROM may fail to boot due to i2409
    <td> Boot
    <td> N/A
    <td> USB is not supported in AM62Px MCU+SDK
</tr>
<tr>
    <td> i2062
    <td> RAT: Error Interrupt Triggered Even When Error Logging Disable Is Set
    <td> RAT
    <td> N/A
    <td> SDK RAT driver does not use error interrupts or error logging
</tr>
<tr>
    <td> i2097
    <td> DSS: Disabling a Layer Connected to Overlay May Result in Synclost During the Next Frame
    <td> DSS
    <td> Open
    <td> DSS driver does not implement the layer position workaround before disabling a layer
</tr>
<tr>
    <td> i2103
    <td> Safety Modules: Incorrect Reporting of ECC_GRP, ECC_BIT and ECC_TYPE Information for Functional Safety Errors
    <td> Internal Diagnostic Modules
    <td> N/A
    <td> No software workaround available; detection and interrupt signaling are unaffected
</tr>
<tr>
    <td> i2137
    <td> PSIL: Clock stop operation can result in undefined behavior
    <td> PSIL
    <td> Implemented
    <td> SDK UDMA driver provides ChDisable/ChEnable APIs for proper channel teardown before clock stop
</tr>
<tr>
    <td> i2160
    <td> DDR: Valid VRef Range Must be Defined During LPDDR4 Command Bus Training
    <td> DDR
    <td> Implemented
    <td> SDK ships pre-generated DDR register init file with correct CALVL_VREF values from TI DDR Configuration Tool
</tr>
<tr>
    <td> i2190
    <td> CSI: CSI_RX_IF may enter unknown state following an incomplete frame
    <td> CSI_RX
    <td> N/A
    <td> CSI_RX is not supported in AM62Px MCU+SDK
</tr>
<tr>
    <td> i2196
    <td> IA: Potential deadlock scenarios in IA
    <td> Interrupt Aggregator
    <td> N/A
    <td> SDK does not use IA multicast block functionality; not applicable
</tr>
<tr>
    <td> i2208
    <td> CPSW: ALE IET Express Packet Drops
    <td> CPSW
    <td> Implemented
    <td> TSN stack sets minimum IET fragment size to 128 bytes via ENET_MACPORT_IOCTL_SET_PREEMPT_MIN_FRAG_SIZE
</tr>
<tr>
    <td> i2253
    <td> PRG: CTRL_MMR STAT registers are unreliable indicators of POK threshold failure
    <td> PRG
    <td> Implemented
    <td> POK driver clears ESM flags on initialization as per workaround
</tr>
<tr>
    <td> i2278
    <td> MCAN: Message Transmit order not guaranteed from dedicated Tx Buffers configured with same Message ID
    <td> MCAN
    <td> Application Related
    <td> Customer must use Tx FIFO instead of dedicated Tx Buffers with same Message ID
</tr>
<tr>
    <td> i2279
    <td> MCAN: Specification Update for dedicated Tx Buffers and Tx Queues configured with same Message ID
    <td> MCAN
    <td> N/A
    <td> Documentation erratum only; no code change required
</tr>
<tr>
    <td> i2312
    <td> MMCSD: HS200 and SDR104 Command Timeout Window Too Small
    <td> MMCSD
    <td> N/A
    <td> No SDK command requires a timeout longer than 700ms; not applicable
</tr>
<tr>
    <td> i2401
    <td> CPSW: Host Timestamps Cause CPSW Port to Lock up
    <td> CPSW
    <td> Open
    <td> SDK enables CPTS host Rx timestamps by default (hostRxTsEn=true); workaround requires disabling host timestamps
</tr>
<tr>
    <td> i2407
    <td> RESET: MCU_RESETSTATz unreliable when MCU_RESETz is asserted low
    <td> RESET
    <td> N/A
    <td> Board design constraint; use Main Domain RESETSTATz instead of MCU_RESETSTATz
</tr>
<tr>
    <td> i2419
    <td> Boot: When disabling deskew calibration, ROM does not check if deskew calibration was enabled
    <td> Boot
    <td> N/A
    <td> No workaround needed; no functional issue as ROM clears config bit regardless
</tr>
<tr>
    <td> i2423
    <td> Boot: HS-FS ROM applies debug access restrictions to all address space covered by the efuse controller firewall
    <td> Boot
    <td> Application Related
    <td> Application must request TIFS SW to open the firewall region before accessing address space on HS-FS devices
</tr>
<tr>
    <td> i2435
    <td> Boot: ROM timeout for eMMC boot too long
    <td> Boot
    <td> Application Related
    <td> Application must use an alternate boot mode to initially program eMMC
</tr>
<tr>
    <td> i2457
    <td> Boot: Missing data in UART transfer causes boot failures
    <td> Boot
    <td> Open
    <td> uart_uniflash.py and uart_bootloader.py do not implement the 50ms inter-character delay workaround
</tr>
<tr>
    <td> i2458
    <td> MMCSD: eMMC HS400 tDCD timing marginal to JEDEC spec
    <td> MMCSD
    <td> Implemented
    <td> SDK uses HS200 mode for eMMC; HS400 mode is not used, avoiding the tDCD timing issue
</tr>
<tr>
    <td> i2464
    <td> Boot: ROM is unable to boot from SD cards with incorrect formatting
    <td> Boot
    <td> N/A
    <td> User must add -a argument to mkfs.vfat when creating SD card on Ubuntu 22.04
</tr>
<tr>
    <td> i2482
    <td> Boot: ROM does not provide enough clocks during SD card initialization
    <td> Boot
    <td> N/A
    <td> No workaround available; ROM issue with no functional impact observed in practice
</tr>
<tr>
    <td> i2487
    <td> LPM: Low power modes may inadvertently corrupt DDR contents
    <td> LPM
    <td> Implemented
    <td> Workaround implemented in SDK 11.1 and later; ensures DDR retention latch is in correct state through reset scenarios
</tr>
</table>

## Limitations

<table>
<tr>
    <th> S.No
    <th> Head Line
    <th> Module
</tr>
<tr>
    <td> 1
    <td> The <b>ROM</b> startup model for runtime initializations in TI ARM CLANG is not supported/tested in the SDK
    <td> NA
</tr>
<tr>
    <td> 2
    <td> LPM is not supported with SBL boot flow. It is supported only with SPL boot flow.
    <td> Bootloader
</tr>
<tr>
    <td> 3
    <td> The EVM is limited to only one MAC address in the EEPROM, applications requiring multiple MAC addresses should enable and configure manual MAC address entry in Sysconfig.
    <td> Networking
</tr>
</table>

## Upgrade and Compatibility Information
This section lists changes which could affect user applications developed using older SDK versions.
Read this carefully to see if you need to do any changes in your existing application when migrating to this SDK version relative to
previous SDK version. Also refer to older SDK version release notes to see changes in
earlier SDKs.


The below table captures the list of migration document sections when migrating from one version to another.
The migration for a partcluar module will be applicable, if you are migrating from older version listed to
newer version listed on the table below.


Module       | Migration guide                        | Older version  | Newer version
-------------|----------------------------------------|----------------| -----------------
Bootloader   | {ref}`Bootloader Migration Guidelines <BOOTLOADER_MIGRATION_GUIDELINE>`     |   <= 10.01.00  | >= 11.00.00
NETWORKING   | {ref}`Version Updates from earlier SDKs to Latest <enet_mcupsdk_update>`   |   <= 11.01.00  | >= 11.02.00
OSPI         | {ref}`OSPI Migration Guide <OSPI_MIGRATION_GUIDE>`                          |   <= 11.01.00  | >= 11.02.00
SCI Server   | {ref}`Migration Guide 11.02 to 12.00 <SCISERVER_12_0_MIGRATION>`            |   <= 11.02.00  | >= 12.00.00
SBL Linker   | {ref}`Migration Guide 11.02 to 12.00 <SBL_LINKER_12_0_MIGRATION>`           |   <= 11.02.00  | >= 12.00.00
VTM (SDL)    |  SDL_VTM_getTemp API now takes int32_t pointer instead of uint32_t   |   <= 12.00.00  | >= 12.01.00
DPL          |  TimerP_start, TimerP_stop, TimerP_clearOverflowInt return type changed from void to int32_t   |   <= 12.00.00  | >= 12.01.00
DPL          |  AddrTranslateP_setRegion promoted to public API; AddrTranslateP_readbackVerify added as new API   |   <= 12.00.00  | >= 12.01.00
UART         |  `UART_enableLoopbackMode` and `UART_disableLoopbackMode` return type changed from `void` to `int32_t`. Check the return value; `SystemP_FAILURE` is returned if the base address is invalid.  |   <= 12.00.00  | >= 12.01.00
HSM Binary   |  HSM binary loading method has been updated to load binary directly to HSM core instead of using HSM appimage by default. Changes include updates to makefile and bootloader flow to support binary-based loading. The makefile still supports appimage generation  |   <= 12.01.00  | >= 12.02.00
SysConfig    | SysConfig version updated to 1.28.1, build 4785. Please refer {ref}`SysConfig Migration Guide <SYSCONFIG_MIGRATION_GUIDE>` for more details  |   <= 12.01.00  | >= 12.02.00
DPL          | ClockP_usleep_precision API: For FreeRTOS builds requiring precise sleep timing, use {ref}`ClockP_usleep_precision <ClockP_usleep_precision_ref>` instead of ClockP_usleep. ClockP_usleep is having a limitation of not having precise sleep |   <= 12.01.00  | >= 12.02.00

### Networking

<table>
<tr>
    <th> Module
    <th> Affected API
    <th> Change
</tr>
<tr>
    <td> TSN
    <td> <code>notify_linkchange</code>
    <td> <code>notify_linkchange</code> function is renamed to <code>cb_lld_notify_linkchange</code>,
          include path <code>&lt;tsn_combase/tilld/cb_lld_ethernet.h&gt;</code> in the file that uses <code>cb_lld_notify_linkchange</code>.
</tr>
<tr>
    <td> Networking
    <td> `CpswCpts_HwPushNotifyCb` type
    <td> `CpswCpts_HwPushNotifyCb` function pointer type has changed from `typedef void (*CpswCpts_HwPushNotifyCb)(void *hwPushNotifyCbArg, CpswCpts_HwPush hwPushNum);` to `typedef void (*CpswCpts_HwPushNotifyCb)(void *hwPushNotifyCbArg, CpswCpts_HwPush hwPushNum, uint64_t tsVal);`
</tr>
</table>
