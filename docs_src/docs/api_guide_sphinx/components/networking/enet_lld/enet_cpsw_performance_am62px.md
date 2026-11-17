# Ethernet Performance on AM62P

```{contents}
:depth: 2
:local:
```

## Introduction

This section provides the performance numbers of Ethernet drivers using CPSW peripheral in MCU+ SDK.

## Setup Details

| SOC Details | Values |
|---|---|
| Core | R5F |
| Core Operating Speed | 800 MHz |
| Memory Type | DDR |
| Cache status | Enabled |
| EVM Type | AM62PX-LP |

## Layer 2 Performance

### Configuration Details

| Configuration | Value |
|---|---|
| Processing Core | Main R5F0 Core 0 |
| Core Frequency | 800 MHz |
| Ethernet Interface Type | RGMII at 1 Gbps |
| Packet buffer memory | DDR (uncached) |
| Scatter-gather TX | Yes |
| Scatter-gather RX | Yes |
| UDMA interrupt pacing | NO |
| RTOS | FreeRTOS |
| Rx packet length | 200 B |
| Tx packet length | 200 B |

### Layer 2 Latency

| Parameter | CPU<->CPSW Latency Value (ns) | PHY (DP83867IR) Latency (from datasheet) in ns | Total Latency (ns) |
|---|---|---|---|
| RX Latency | 20000 | 288 | 20288 |
| TX Latency | 10000 | 384 | 10384 |

## TCP/IP Performance

### Configuration Details

| Configuration | Value |
|---|---|
| Processing Core | WKUP R5F0 Core 0 |
| Core Frequency | 800 MHz |
| Ethernet Interface Type | RGMII at 1 Gbps |
| Packet buffer memory | DDR (cached) |
| Hardware checksum offload | Enabled on both Tx and Rx Side |
| Scatter-gather TX | Yes |
| Scatter-gather RX | Yes |
| UDMA interrupt pacing | Yes (realized with timer based interrupt pacing) |
| RTOS | FreeRTOS |
| TCP/IP stack | LwIP version {{ VAR_LWIP_VERSION }} |
| Host PC tool version | iperf v2.0.10 |
| Number of Rx packet buffers | 32 |
| Number of Tx packet buffers | 16 |

### TCP Throughput
<table>
    <tr>
        <td style="text-align: left;"><b>Test</b></td>
        <td style="text-align: center;"><b>Bandwidth (Mbps)</b></td>
        <td style="text-align: center;"><b>CPU Load (%) </b></td>
    </tr>
    <tr>
        <td>TCP RX</td><td>93.2</td><td>39.08</td>
    </tr>
    <tr>
        <td>TCP TX</td><td>93.3</td><td>39.08</td>
    </tr>
    <tr>
        <td>TCP Bidirectional</td><td>RX=93.1, TX=93.3</td><td>82.25</td>
    </tr>
</table>

**Host PC commands:**
- TCP Rx and Tx (Sequential): `iperf -c <evm_ip> -r`
- TCP Rx and Tx (Bidirectional): `iperf -c <evm_ip> -d`

### UDP Throughput

<table>
    <tr>
        <td rowspan="2" style="text-align: left;"><b>Test</b></td>
        <td colspan="3" style="text-align: center;"><b>Datagram Length = 64B</b></td>
        <td colspan="3" style="text-align: center;"><b>Datagram Length = 256B</b></td>
        <td colspan="3" style="text-align: center;"><b>Datagram Length = 512B</b></td>
        <td colspan="3" style="text-align: center;"><b>Datagram Length = 1470B</b></td>
    </tr>
    <tr>
        <td><b>Bandwidth (Mbps)</b></td><td><b>CPU Load (%)</b></td><td><b>Packet Loss (%)</b></td>
        <td><b>Bandwidth (Mbps)</b></td><td><b>CPU Load (%)</b></td><td><b>Packet Loss (%)</b></td>
        <td><b>Bandwidth (Mbps)</b></td><td><b>CPU Load (%)</b></td><td><b>Packet Loss (%)</b></td>
        <td><b>Bandwidth (Mbps)</b></td><td><b>CPU Load (%)</b></td><td><b>Packet Loss (%)</b></td>
    </tr>
    <tr>
        <td rowspan="3">UDP RX</td>
        <td>5</td><td>34.1</td><td>0.1</td>
        <td>5</td><td>11.8</td><td>0</td>
        <td>25</td><td>24.9</td><td>0</td>
        <td>50</td><td>21.8</td><td>0</td>
    </tr>
    <tr>
        <td>10</td><td>53.2</td><td>19</td>
        <td>15</td><td>27.7</td><td>0.1</td>
        <td>50</td><td>46.5</td><td>0.2</td>
        <td>75</td><td>31</td><td>0.1</td>
    </tr>
    <tr>
        <td>15</td><td>53.3</td><td>46</td>
        <td>25</td><td>44</td><td>0.1</td>
        <td>75</td><td>59.3</td><td>14</td>
        <td>100</td><td>40.4</td><td>0.1</td>
    </tr>
    <tr>
        <td>UDP RX (Max)</td>
        <td>7.2</td><td>47.9</td><td>0.2</td>
        <td>30.9</td><td>53.2</td><td>0.1</td>
        <td>63</td><td>57.1</td><td>0.2</td>
        <td>180.9</td><td>71.3</td><td>0.2</td>
    </tr>
    <tr>
        <td>UDP TX (Max)</td>
        <td>16.9</td><td>23.9</td><td>0</td>
        <td>67.9</td><td>56.1</td><td>0</td>
        <td>136</td><td>59.4</td><td>0</td>
        <td>387</td><td>40.4</td><td>0</td>
    </tr>
</table>


**Host PC commands:**
- 64B: `iperf -c <evm_ip> -u -l 64 -b <bw> -r` where `<bw>` is 5M, 10M, 15M, etc.
- 256B: `iperf -c <evm_ip> -u -l 256 -b <bw> -r` where `<bw>` is 25M, 50M, 100M, etc.
- 512B: `iperf -c <evm_ip> -u -l 512 -b <bw> -r` where `<bw>` is 25M, 50M, 100M, etc.
- 1470B (max): `iperf -c <evm_ip> -u -b <bw> -r` where `<bw>` is 25M, 50M, 100M, etc.
