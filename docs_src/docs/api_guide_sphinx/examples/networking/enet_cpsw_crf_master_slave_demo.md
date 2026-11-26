# Ethernet CRF Master and Slave Demo

## Introduction

This example demonstrates media clock recovery over IEEE 1722 Clock Reference Format (CRF) between two AM275x EVMs. The master board uses its on-board CDCE6214 clock generator as the audio main clock and transmits CRF timestamps of that clock over Ethernet. The slave board receives the CRF stream, compares it with its local media clock, and corrects frequency and phase by programming its own CDCE6214 over I2C.

Both boards run gPTP (IEEE 802.1AS). The master runs as gPTP master (`GPTP_MASTER=1`) and the slave as gPTP slave (`GPTP_SLAVE=1`). Both builds enable Quick Sync (`GPTP_QUICKSYNC=1`), which targets time sync within about 0.5 seconds of link up.

The demo streams only CRF clock timing. It does not stream audio, and the McASP audio callbacks are placeholders.

### Clock Recovery Mechanism

- **Master (talker):** The talker CRF task (`CLOCK_REC_ROLE_TALKER`) timestamps media clock edges. The CPTS module latches them through hardware push 1 (`CPSW_CPTS_HWPUSH_1`, media clock) and hardware push 2 (`CPSW_CPTS_HWPUSH_2`, timestamps). The timestamp McASP (`CONFIG_TS_MCASP`, McASP4 TX) generates a 300 Hz frame sync. The timestamp interval is 160 media clock edges (48000 / 160 = 300 Hz). The talker uses the `AVBTP_CRF_PULL_MULT_1` pull setting.
- **Slave (listener):** The listener CRF task (`CLOCK_REC_ROLE_LISTENER`) compares each received CRF timestamp with the local media clock timestamps and computes frequency and phase error. The PID output goes to `ClockHw_adjFreq()`, which calls `Board_CdceFineTuneFreq()` and then `CDCE6214_fineTuneFrequency()`.
- Only the slave adjusts the CDCE. On the master, the CDCE runs at its nominal configuration.
- The slave reports sync state through `ClockRec_getSyncStatus()`: `UNSYNCED`, `ACQUIRING`, `LOCKED`, and `STABLE`. `STABLE` means the clock stayed within tolerance for the full hold time and is safe to gate downstream audio on.

### Timestamp Signal Derivation
The demo uses a dedicated McASP to derive a 300 Hz signal from the same main clock source (CDCE) that generates the 48 kHz media clock. Both clocks are related since they derive from the same source. Using CDCE frequency control and a PID controller, both frequency and phase synchronization are achieved. Feeding 48 kHz directly to CPTS would cause excessive CPU load, so the 300 Hz signal is used for efficient timestamping.

```{figure} ../../images/networking/cdce_mcr.png
:align: center
:width: 50%


Media Clock Recovery Mechanism
```

### Synchronizing Starts
At start-up, the first edge of the 48 kHz media clock is timestamped to calculate the edge difference. Thereafter, the 300 Hz signal edges are timestamped to extrapolate any media-clock edge timestamp.

![Synchronizing Starts](../../images/networking/pres_time_sync.png)

### Edge Timestamp Calculation
The media-clock timestamp for edge $ N $ is calculated from the 300 Hz edge timestamp:

- $ N  $ - Media-clock edge count for which timestamp is needed
- $ N_t $ - 300 Hz edge count for which timestamp is obtained
- $ T_{st} $ - 300 Hz timestamp for $N_t$ edge
- $ T_{mc} $ - Media-clock timestamp of $N$-th edge
- $ T_{io} $ - Initial offset between media-clock edge and 300 Hz edge
- $ P  $ - Media-clock period

```{math}
T_{mc} = (N - N_t) \times P + (T_{st} - T_{io})
```

### Media Clock Recovery Integration
The media clock recovery library (`clock_rec`) is a standalone component used by both this demo and the AVB audio demos. Include for linking:
- Header: `clock_rec.h`
- Source: `clock_rec.c`, `crf_task.c`, `clock_hw.c`

**Key APIs:**
- `CrfTask_create(&params)` - Starts clock recovery task (role: TALKER or LISTENER)
- `ClockRec_getMediaClockTimestamp(edgeIndex)` - Convert media-clock edge to gPTP time
- `ClockRec_getMediaClockEdgeCount(gptpTime)` - Convert gPTP time to media-clock edge
- `ClockRec_getSyncStatus()` - Report sync state (`UNSYNCED`, `ACQUIRING`, `LOCKED`, `STABLE`)
- `ClockRec_clockStartedHook()` - Application implements: called when HW bootstrap complete
- `ClockRec_needsRestartHook()` - Application implements: advisory restart heuristic

**Clock Source Configuration:**
- CDCE-based: `clkSrc = CLOCK_REC_SOURCE_CDCE` (derives 300 Hz from 48 kHz master clock)
- PHY-based: `clkSrc = CLOCK_REC_SOURCE_PHY`
- Correction flags: `CLOCK_REC_CORRECT_FREQUENCY | CLOCK_REC_CORRECT_PHASE`
- Parent clock frequency: 48000 Hz (media clock)
- Timestamp interval: 160 (300 Hz, 3.33 ms period)

**Critical task priority ordering** (higher priority = lower number):
- gPTP task (`tsn_gptp`): priority 2 (`GPTP_TASK_PRIORITY`) - highest priority
- CRF task: priority 8 (`CRF_TASK_PRIORITY_DEFAULT`)
- ClockSync tick task: priority 10 (between CRF and AVB)
- AVB talker/listener task: priority 16 (`AVB_IF_TASK_PRIORITY_DEFAULT`) - must be lower (numerically higher) than gPTP task

The oscilloscope capture below shows the timelapse of both the `crf_master` and `crf_slave` media clocks. The rising edges of the two media clocks are within 320 ns of each other.

```{figure} ../../images/networking/cdce_crf_media_clock_timelapse.png
:align: center
:width: 60%


Timelapse of the crf_master and crf_slave media clocks. The edges are within 300 ns of each other.
```

## Supported Combinations

:::{only} SOC_AM275X

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | r5fss0-0_freertos
 Toolchain      | ti-arm-clang
 Board          | {{ VAR_BOARD_NAME_LOWER }}-dp83867, {{ VAR_BOARD_NAME_LOWER }}-dp83tg721
 Example folder | source/networking/enet/core/examples/tsn/media_clock_recovery_demo/crf_master <br> 
                  source/networking/enet/core/examples/tsn/media_clock_recovery_demo/crf_slave

:::

## Prerequisites
- 2 x EVM boards with DP83867 Add-on PHY.
- CAT6 or Automotive Ethernet Cable.

No audio source, earphones, or 3.5mm cable is required because the demo does not carry audio.

### HW Setup
- Connect the MAC port of the master EVM to the MAC port of the slave EVM with the Ethernet cable.

```{figure} ../../images/networking/cdce_crf_hw_setup.png
:align: center
:width: 60%


Hardware setup: two AM275x EVMs with PHY add-on cards, connected over Ethernet.
```

## Demo Configuration Parameters

| Parameter                     | Master (`crf_master`) | Slave (`crf_slave`)     |
|-------------------------------|----------------------------|------------------------------|
| gPTP role                     | MASTER                     | SLAVE                        |
| Clock source                  | CDCE (`CLOCK_REC_SOURCE_CDCE`) | CDCE (`CLOCK_REC_SOURCE_CDCE`) |
| Correction flags              | Frequency and phase       | Frequency and phase          |
| Parent / nominal frequency    | 48 kHz                     | 48 kHz                       |
| CRF timestamp interval        | 160 (300 Hz)               | 160 (300 Hz)                 |
| CRF pull                      | `AVBTP_CRF_PULL_MULT_1`    | Set, used by talker only     |
| CRF stream ID                 | 00:01:02:03:04:05:00:00    | 00:01:02:03:04:05:00:00      |
| Destination multicast MAC     | 91:E0:F0:00:FE:00          | 91:E0:F0:00:FE:00           |
| VLAN ID / PCP                 | 110                        | 110                          |
|  PCP                          | 2                          | 2                            |
| CRF task priority             | 8                          | 8                            |
| Audio and timestamp McASP     | McASP4 (TX for timestamps, RX for media clock) | McASP4 |

## Hardware Clocking

- The CDCE6214 is on I2C0 at address `0x68`. It uses the 24.576 MHz crystal as reference, sets the PLL to 2457.6 MHz with DCO mode and register control enabled, and outputs 24.576 MHz on OUT1 (512 x 48 kHz).
- `Board_MuxSelMcASP4()` sets pin 3 of the TCA6416 I/O expander (I2C0, address `0x20`) high before McASP4 is opened.
- The timestamp McASP (`CONFIG_TS_MCASP`) is configured with `txFsyncCalculated = 300`.
- The audio McASP and the timestamp McASP are both on McASP4 (`CSL_MCASP4_CFG_BASE`).

## Steps to Run the Example

### Build the example
- When using CCS projects to build, import the CCS project for the required combination and build it using the CCS project menu (see [Using SDK with CCS Projects](../../developer_guides/ccs_projects.md)).
- When using makefiles to build, build each board with make (see [Using SDK with Makefiles](../../developer_guides/makefile_build.md)):

```bash
make -s -C source/networking/enet/core/examples/tsn/media_clock_recovery_demo/crf_master/am275x-evm-dp83867/am275x-evm/r5fss0-0_freertos/ti-arm-clang all PROFILE=release
make -s -C source/networking/enet/core/examples/tsn/media_clock_recovery_demo/crf_slave/am275x-evm-dp83867/am275x-evm/r5fss0-0_freertos/ti-arm-clang all PROFILE=release
```

### Run the example
- Load the master binary onto one EVM and the slave binary onto the other EVM.
- Both boards wait for gPTP to start and print `Waiting for tsn_gptpd to be initialzied...` until it does. When CRF bootstrap starts, both print `Clock Started...`.
- The slave prints one statistics line per second:

```text
CRF slave: sync=<UNSYNCED|ACQUIRING|LOCKED|STABLE> period_ns=<n> tsMiss=<n> edgeDisc=<n> dcoDrop=<n> lockSlip=<n> courseCorr=<n> fineCorr=<n> submitRej=<n>
```

- Once the clock is locked, `sync` moves to `LOCKED` and then `STABLE`. `period_ns` is the measured local media clock period.
- The master does not print statistics. Its status is visible only through the CRF stream on the wire.

#### Master Log
```text
==========================
       TSN CPSW App       
==========================
Enabling clocks!
start to open driver.
EEPROM 0 MAC addr: EEPROM 1 MAC addr: Unable to read from eeprom instance number 2
EnetAppUtils_reduceCoreMacAllocation: Reduced Mac Address Allocation for CoreId:1 From 4 To 2 

Init all configs
----------------------------------------------
sitara-cpsw: init config
Mdio_open:320 
Open MAC port 1
EnetPhy_bindDriver:1943 
Open MAC port 2
Mdio_manual_ioctl_handler_ENET_MDIO_IOCTL_C22_READ:488 
EnetPhyMdioDflt_readC22:262 
EnetPhy_readReg:737 
PHY 0 is alive
sitara-cpsw: Create RX task for regular traffic 
initQs() txFreePktInfoQ initialized with 4 pkts
MAC port addr: 44:6b:1f:2c:2e:4a
sitara-cpsw: default RX flow started
Uniconf/ModuleInit time= 804/4308 us
EnetApp_initTsn:TSN app start done!
log ovflow!
Waiting for tsn_gptpd to be initialzied...
                                          log ovflow!
INF:ubase:SM_DATA_INST: fragsize=8 fragused/fragnum=2032/2032 (100%)
log ovflow!
cb_rawsock_open:dmaTxChId=2 numRxChannels=1 dmaRxChId=2 nTxPkts=16 nRxPkts=8 pktSize=1536
INF:avtp:avtpc_direct_setup:direct is set: tx=1, rx=0
INF:cbase:cb_lld_task_create: CrfTask stack_size=8192
Clock Started...
INF:avtp:Calculated Edge Difference = -10540
Cpsw_handleLinkUp:1423 
MAC Port 1: link up
INF:cbase:000003-052923:cbl_query_response:tilld0: link UP, speed=1000, duplex=1 !!!! (145us since link change event)
WRN:gptp:000003-093193:waiting_for_pdelay_interval_timer_proc:portIndex=1, sourcePortIdentity=44:6B:1F:FF:FE:2C:2D:2B, thisClock=44:6B:1F:FF:FE:2C:2E:4A, neighborPropDelay=440
      5. 76s : CPU load =   4.82 %
     10. 77s : CPU load =   1.76 %
     15. 78s : CPU load =   1.78 %
     20. 79s : CPU load =   1.80 %
     25. 80s : CPU load =   1.77 %
```

#### Slave Log
```text
==========================
       TSN CPSW App       
==========================
Enabling clocks!
start to open driver.
EEPROM 0 MAC addr: EEPROM 1 MAC addr: EnetAppUtils_reduceCoreMacAllocation: Reduced Mac Address Allocation for CoreId:1 From 4 To 3 

Init all configs
----------------------------------------------
sitara-cpsw: init config
Mdio_open:320 
Open MAC port 1
EnetPhy_bindDriver:1943 
Open MAC port 2
EnetPhy_bindDriver:1943 
PHY 0 is alive
PHY 3 is alive
sitara-cpsw: Create RX task for regular traffic 
initQs() txFreePktInfoQ initialized with 4 pkts
MAC port addr: 44:6b:1f:2c:2d:2b
sitara-cpsw: default RX flow started
Uniconf/ModuleInit time= 800/4300 us
EnetApp_initTsn:TSN app start done!
log ovflow!
Waiting for tsn_gptpd to be initialzied...
                                          log ovflow!
INF:ubase:SM_DATA_INST: fragsize=8 fragused/fragnum=2032/2032 (100%)
CPSW_ALE_IOCTL_ADD_VLAN: 110
CPSW_ALE_IOCTL_ADD_VLAN: 110
log ovflow!
cb_rawsock_open:dmaTxChId=2 numRxChannels=1 dmaRxChId=2 nTxPkts=16 nRxPkts=8 pktSize=1536
INF:cbase:rxChId 2 has owner dmaRxShared 0
Clock Started...
log ovflow!
INF:avtp:rxethernet_setup:rxethernet_setup is done
INF:avtp:avtpc_direct_setup:direct is set: tx=0, rx=1
INF:avtp:Calculated Edge Difference = -10375
INF:avtp:phase_err_ns:0.000000,freq_err_ppm:0.000000,stage_elapsed_us:0,freq_fine:0,phase_fine:0
CRF slave: sync=UNSYNCED period_ns=20830 tsMiss=279 edgeDisc=3 dcoDrop=0 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
INF:avtp:phase_err_ns:0.000000,freq_err_ppm:0.000000,stage_elapsed_us:0,freq_fine:0,phase_fine:0
CRF slave: sync=UNSYNCED period_ns=20830 tsMiss=581 edgeDisc=3 dcoDrop=0 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
INF:avtp:phase_err_ns:0.000000,freq_err_ppm:0.000000,stage_elapsed_us:0,freq_fine:0,phase_fine:0
CRF slave: sync=UNSYNCED period_ns=20830 tsMiss=883 edgeDisc=3 dcoDrop=0 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
INF:avtp:phase_err_ns:0.000000,freq_err_ppm:0.000000,stage_elapsed_us:0,freq_fine:0,phase_fine:0
CRF slave: sync=UNSYNCED period_ns=20830 tsMiss=1185 edgeDisc=3 dcoDrop=0 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
INF:avtp:phase_err_ns:0.000000,freq_err_ppm:0.000000,stage_elapsed_us:0,freq_fine:0,phase_fine:0
Cpsw_handleLinkUp:1423 
MAC Port 1: link up
INF:cbase:000004-744917:cbl_query_response:tilld0: link UP, speed=1000, duplex=1 !!!! (145us since link change event)
WRN:gptp:000004-749671:waiting_for_pdelay_interval_timer_proc:portIndex=1, sourcePortIdentity=44:6B:1F:FF:FE:2C:2E:4A, thisClock=44:6B:1F:FF:FE:2C:2D:2B, neighborPropDelay=445
      5. 66s : CPU load =   6.00 %
INF:avtp:di=0, GM is stable. Adjust messages interval now
CRF slave: sync=ACQUIRING period_ns=20831 tsMiss=1447 edgeDisc=4 dcoDrop=0 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
INF:avtp:phase_err_ns:56.323730,freq_err_ppm:-0.368396,stage_elapsed_us:103315,freq_fine:0,phase_fine:0
CRF slave: sync=ACQUIRING period_ns=20831 tsMiss=1447 edgeDisc=4 dcoDrop=1 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
INF:avtp:phase_err_ns:-1830.413608,freq_err_ppm:2.128979,stage_elapsed_us:0,freq_fine:1,phase_fine:0
CRF slave: sync=ACQUIRING period_ns=20831 tsMiss=1447 edgeDisc=4 dcoDrop=1 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
INF:avtp:phase_err_ns:-632.396677,freq_err_ppm:-0.605010,stage_elapsed_us:929825,freq_fine:1,phase_fine:0
CRF slave: sync=LOCKED period_ns=20831 tsMiss=1447 edgeDisc=4 dcoDrop=5 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
INF:avtp:phase_err_ns:-419.900739,freq_err_ppm:-0.146674,stage_elapsed_us:1962964,freq_fine:1,phase_fine:0
CRF slave: sync=LOCKED period_ns=20831 tsMiss=1447 edgeDisc=4 dcoDrop=11 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
INF:avtp:phase_err_ns:-271.444302,freq_err_ppm:-0.095019,stage_elapsed_us:2996103,freq_fine:1,phase_fine:0
     10. 67s : CPU load =   2.44 %
CRF slave: sync=LOCKED period_ns=20831 tsMiss=1447 edgeDisc=4 dcoDrop=15 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
INF:avtp:phase_err_ns:-172.747446,freq_err_ppm:-0.088904,stage_elapsed_us:4029242,freq_fine:1,phase_fine:0
CRF slave: sync=LOCKED period_ns=20831 tsMiss=1447 edgeDisc=4 dcoDrop=21 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
INF:avtp:phase_err_ns:-120.599287,freq_err_ppm:-0.041867,stage_elapsed_us:4959069,freq_fine:1,phase_fine:0
CRF slave: sync=LOCKED period_ns=20831 tsMiss=1447 edgeDisc=4 dcoDrop=26 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
INF:avtp:phase_err_ns:-64.399599,freq_err_ppm:-0.073637,stage_elapsed_us:5992206,freq_fine:1,phase_fine:0
CRF slave: sync=LOCKED period_ns=20831 tsMiss=1447 edgeDisc=4 dcoDrop=31 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
INF:avtp:phase_err_ns:-77.138024,freq_err_ppm:0.157616,stage_elapsed_us:7025345,freq_fine:1,phase_fine:1
CRF slave: sync=LOCKED period_ns=20831 tsMiss=1447 edgeDisc=4 dcoDrop=34 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
INF:avtp:phase_err_ns:-197.219375,freq_err_ppm:0.088526,stage_elapsed_us:7955170,freq_fine:1,phase_fine:1
     15. 68s : CPU load =   2.17 %
CRF slave: sync=LOCKED period_ns=20831 tsMiss=1447 edgeDisc=4 dcoDrop=41 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
INF:avtp:phase_err_ns:-222.463657,freq_err_ppm:-0.004890,stage_elapsed_us:8988309,freq_fine:1,phase_fine:1
CRF slave: sync=LOCKED period_ns=20831 tsMiss=1447 edgeDisc=4 dcoDrop=50 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
INF:avtp:phase_err_ns:-195.754520,freq_err_ppm:-0.026254,stage_elapsed_us:10021448,freq_fine:1,phase_fine:1
CRF slave: sync=LOCKED period_ns=20831 tsMiss=1447 edgeDisc=4 dcoDrop=60 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
INF:avtp:phase_err_ns:-165.225114,freq_err_ppm:-0.022801,stage_elapsed_us:11054587,freq_fine:1,phase_fine:1
CRF slave: sync=LOCKED period_ns=20831 tsMiss=1447 edgeDisc=5 dcoDrop=69 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
INF:avtp:phase_err_ns:-152.714287,freq_err_ppm:-0.016457,stage_elapsed_us:11984412,freq_fine:1,phase_fine:1
INF:avtp:phase_err_ns:-128.601232,freq_err_ppm:-0.005161,stage_elapsed_us:13017553,freq_fine:1,phase_fine:1
CRF slave: sync=LOCKED period_ns=20831 tsMiss=1447 edgeDisc=5 dcoDrop=77 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
     20. 69s : CPU load =   2.30 %
INF:avtp:phase_err_ns:-89.266515,freq_err_ppm:-0.076455,stage_elapsed_us:14050690,freq_fine:1,phase_fine:1
CRF slave: sync=LOCKED period_ns=20831 tsMiss=1447 edgeDisc=5 dcoDrop=85 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
INF:avtp:phase_err_ns:-63.153973,freq_err_ppm:0.017472,stage_elapsed_us:14980515,freq_fine:1,phase_fine:1
CRF slave: sync=LOCKED period_ns=20831 tsMiss=1447 edgeDisc=5 dcoDrop=93 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
INF:avtp:phase_err_ns:-52.843865,freq_err_ppm:-0.016811,stage_elapsed_us:16013655,freq_fine:1,phase_fine:1
CRF slave: sync=LOCKED period_ns=20831 tsMiss=1447 edgeDisc=5 dcoDrop=101 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
INF:avtp:phase_err_ns:-61.570449,freq_err_ppm:0.000951,stage_elapsed_us:17046793,freq_fine:1,phase_fine:1
CRF slave: sync=LOCKED period_ns=20831 tsMiss=1447 edgeDisc=5 dcoDrop=109 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
INF:avtp:phase_err_ns:-53.681422,freq_err_ppm:-0.013163,stage_elapsed_us:18079932,freq_fine:1,phase_fine:1
CRF slave: sync=LOCKED period_ns=20831 tsMiss=1447 edgeDisc=5 dcoDrop=118 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
     25. 70s : CPU load =   2.21 %
INF:avtp:phase_err_ns:-24.276913,freq_err_ppm:-0.011022,stage_elapsed_us:19009762,freq_fine:1,phase_fine:1
CRF slave: sync=LOCKED period_ns=20831 tsMiss=1447 edgeDisc=5 dcoDrop=126 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
INF:avtp:phase_err_ns:-14.727407,freq_err_ppm:-0.033765,stage_elapsed_us:20042899,freq_fine:1,phase_fine:1
CRF slave: sync=LOCKED period_ns=20831 tsMiss=1447 edgeDisc=5 dcoDrop=134 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
INF:avtp:phase_err_ns:-6.171855,freq_err_ppm:-0.066223,stage_elapsed_us:21076036,freq_fine:1,phase_fine:1
CRF slave: sync=LOCKED period_ns=20831 tsMiss=1447 edgeDisc=5 dcoDrop=142 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
INF:avtp:phase_err_ns:-5.156555,freq_err_ppm:-0.044357,stage_elapsed_us:22005860,freq_fine:1,phase_fine:1
CRF slave: sync=STABLE period_ns=20831 tsMiss=1447 edgeDisc=5 dcoDrop=150 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
INF:avtp:phase_err_ns:-16.415845,freq_err_ppm:-0.017877,stage_elapsed_us:23038999,freq_fine:1,phase_fine:1
CRF slave: sync=STABLE period_ns=20831 tsMiss=1447 edgeDisc=5 dcoDrop=158 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
     30. 71s : CPU load =   2.31 %
INF:avtp:phase_err_ns:-3.888920,freq_err_ppm:-0.055384,stage_elapsed_us:24072138,freq_fine:1,phase_fine:1
CRF slave: sync=STABLE period_ns=20831 tsMiss=1447 edgeDisc=5 dcoDrop=165 lockSlip=0 courseCorr=0 fineCorr=0 submitRej=0
```

#### Reading the Example Run
- Before link up, `tsMiss` rises by about 300 per statistics line, matching the 300 Hz timestamp rate. No CRF timestamps are comparable yet, so `sync` stays `UNSYNCED`.
- After link up, `sync` is `ACQUIRING` for three statistics lines, then `LOCKED` for about 20 lines, then `STABLE`. `tsMiss` stops at 1447 once the link is up.
- `phase_err_ns` settles from about -420 ns when `LOCKED` first appears to about -4 ns at `STABLE`. `freq_err_ppm` is below 0.1 ppm in magnitude at `STABLE`.
- `dcoDrop` keeps rising through `LOCKED` and `STABLE`. The sync state does not change with it.

## Troubleshooting

- **Board stuck at `Waiting for tsn_gptpd to be initialzied...`:** gPTP is not running on that board. Check the Ethernet link and confirm the master is up and sending gPTP.
- **`sync` stays `UNSYNCED` or `ACQUIRING`:** Use the counters to narrow the cause.
  - `tsMiss` rising after link up: no CRF timestamps are comparable with local edges. Confirm the master and slave use the same CRF stream ID, VLAN 110, and destination MAC. `tsMiss` rising before link up is expected.
  - `submitRej` rising: the CRF ready queue is full.
  - `dcoDrop` rising: the requested CDCE step truncated to zero at the hardware. A steady rise during `LOCKED` or `STABLE` appears in the example run and does not change the sync state.
  - `edgeDisc` rising: a measured period was more than 10% off nominal. Check the McASP4 clock and the CDCE configuration.
- **Master shows no statistics line:** This is expected. Only the slave prints `CRF slave:` lines.

## Source Files

- `source/networking/enet/core/examples/tsn/media_clock_recovery_demo/crf_app.c`: CRF task setup, McASP start, sync callbacks, and slave statistics.
- `source/networking/enet/core/examples/tsn/media_clock_recovery_demo/board.c`: CDCE6214 configuration, fine tuning, and McASP4 mux selection.
- `source/networking/enet/core/examples/tsn/media_clock_recovery_demo/default_flow_cfg.c`: Default TSN flow configuration.
- `source/networking/enet/core/examples/tsn/media_clock_recovery_demo/crf_master/.project/project_am275x.js` and `crf_slave/.project/project_am275x.js`: Per-role build defines and file lists.

## See Also

[Ethernet AVB Audio Playback Demo](enet_cpsw_avb_audio_playback.md) |
