# Ethernet Performance
## Introduction
This section provides the performance numbers of Ethernet drivers using CPSW peripheral in MCU+ SDK

## Setup Details
SOC Details           | Values             |
----------------------|--------------------|
Core                  | R5F0 Core 0        |
Core Operating Speed  | 1000 MHz           |
Memory Type           | MSRAM              |
Cache status          | Enabled            |
EVM Type              | AM275-EVM          |
PHY Card used         | DP83867 Add-on Card|

## Layer 2 Performance
![](../../../images/networking/CPSW_latency_measurement_diagram.bmp)

### Configuration Details
Configuration                   | Value                    |
--------------------------------|--------------------------|
Processing Core                 | R5F0 Core 0              |
Core Frequency                  | 1000 MHz                 |
Ethernet Interface Type         | RGMII at 1 Gbps          |
Packet buffer memory            | MSRAM (uncached)         |
Scatter-gather TX               | Yes                      |
Scatter-gather RX               | Yes                      |
UDMA interrupt pacing           | NO                       |
RTOS                            | FreeRTOS                 |
RTOS application                | Modified [Enet CPSW Loopback Example](../../../examples/networking/enet_cpsw_loopback_example.md)   example   |
Host PC tool version            | nload                    |
Rx packet length                | 200 B                    |
Tx packet length                | 200 B                    |


### Layer 2 Latency
<table>
    <tr>
        <td style="text-align: center;"><b>Parameter</b></td>
        <td style="text-align: center;"><b>CPU<->CPSW   Latency Value (ns)</b></td>
        <td style="text-align: center;"><b>PHY (DP83867IR) Latency  (from datasheet) in ns</b></td>
        <td style="text-align: center;"><b>Total Latency   (ns)</b></td>
    </tr>
    <tr>
        <td>RX Latency</td>
        <td>12100</td>
        <td>288</td>
        <td>12388</td>
    </tr>
    <tr>
        <td>TX Latency</td>
        <td>6700</td>
        <td>384</td>
        <td>7084</td>
    </tr>
</table>


## TCP/IP Performance

### Configuration Details
Configuration                   | Value                                            |
--------------------------------|--------------------------------------------------|
Processing Core                 | R5F0 Core 0                                      |
Core Frequency                  | 1000 MHz                                         |
Ethernet Interface Type         | RGMII at 1 Gbps                                  |
Packet buffer memory            | MSRAM (cached)                                   |
Hardware checksum offload       | Enabled on both Tx and Rx Side                   |
Scatter-gather TX               | Yes                                              |
Scatter-gather RX               | Yes                                              |
UDMA interrupt pacing           | Yes (realized with timer based polling at 1ms interval) |
RTOS                            | FreeRTOS                                         |
RTOS application                | [Enet Lwip CPSW Example](../../../examples/networking/enet_lwip_cpsw.md) in examples         |
TCP/IP stack                    | LwIP version {{ VAR_LWIP_VERSION }}                   |
Host PC tool version            | iperf v2.0.5                                     |
Number of Rx packet buffers     | 32                                               |
Number of Tx packet buffers     | 16                                               |

#### TCP Throughput
<table>
    <tr>
        <td style="text-align: left;"><b>Test</b></td>
        <td style="text-align: center;"><b>Bandwidth (Mbps)</b></td>
        <td style="text-align: center;"><b>CPU Load (%) </b></td>
    </tr>
    <tr>
        <td>TCP RX</td><td>93.3</td><td>21.71</td>
    </tr>
    <tr>
        <td>TCP TX</td><td>93.3</td><td>21.71</td>
    </tr>
    <tr>
        <td>TCP Bidirectional</td><td>RX=93.3 TX=93.2</td><td>43.02</td>
    </tr>
</table>

<b>Host PC commands:</b>
- TCP Rx and Tx (Sequential):
    $```iperf -c <evm_ip> -r```
- TCP Rx and Tx (Bidirectional):
    $```iperf -c <evm_ip> -d```

#### UDP Throughput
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
        <td>5</td><td>24.3</td><td>0.1</td>
        <td>5</td><td>7.9</td><td>0</td>
        <td>25</td><td>16.9</td><td>0</td>
        <td>50</td><td>13.6</td><td>0</td>
    </tr>
    <tr>
        <td>10</td><td>38.2</td><td>19</td>
        <td>15</td><td>19.3</td><td>0.1</td>
        <td>50</td><td>31.7</td><td>0.1</td>
        <td>75</td><td>19.4</td><td>0</td>
    </tr>
    <tr>
        <td>15</td><td>38.3</td><td>46</td>
        <td>25</td><td>30.8</td><td>0.1</td>
        <td>75</td><td>40.4</td><td>14</td>
        <td>100</td><td>25.1</td><td>0.1</td>
    </tr>
    <tr>
        <td>UDP RX (Max)</td>
        <td>8</td><td>37.4</td><td>0.1</td>
        <td>31.7</td><td>38.3</td><td>0.3</td>
        <td>64</td><td>39.5</td><td>0.2</td>
        <td>182.8</td><td>44.2</td><td>0.2</td>
    </tr>
    <tr>
        <td>UDP TX (Max)</td>
        <td>24.4</td><td>18.2</td><td>0</td>
        <td>97.6</td><td>39.2</td><td>0</td>
        <td>195</td><td>40.5</td><td>0</td>
        <td>560</td><td>25.1</td><td>0</td>
    </tr>
</table>

<b>Host PC commands:</b>
- Test with datagram length of 64B:
     $```iperf -c <evm_ip> -u -l64 -b <bw> -r```
where \<bw\> is 5M, 10M, 15M, etc

- Test with datagram length of 256B:
     $```iperf -c <evm_ip> -u -l 256 -b <bw> -r```
where \<bw\> is 25M, 50M, 100M, etc

- Test with datagram length of 512B:
     $```iperf -c <evm_ip> -u -l 512 -b <bw> -r```
where \<bw\> is 25M, 50M, 100M, etc

- Test with datagram length of 1470B (max):
     $```iperf -c <evm_ip> -u -b <bw> -r```
where \<bw\> is 25M, 50M, 100M, etc

## IEEE 802.1AS (gPTP) Performance Numbers

### Configuration Details
Configuration                   | Value                                            |
--------------------------------|--------------------------------------------------|
Processing Core                 | Main R5F0 Core 0                                 |
Core Frequency                  | 1000 MHz                                         |
Ethernet Interface Type         | RGMII at 1 Gbps                                  |
Packet buffer memory            | MSRAM (cached)                                   |
UDMA interrupt pacing           | No (Disabled for gptp flow)                      |
RTOS                            | FreeRTOS
gptp Configuration              | Refer to [Ethernet TSN gPTP Examples](../../../examples/networking/enet_cpsw_tsn_gptp.md) on quick sync configuration|


### Performance
| Test | Measured value | 802.1AS Parameters                                                               |
|-----------------------|----------------|---------------------------------------------------------------------------------|
| 802.1AS Time to Initial Sync  | 700ms         | - sync interval = 15.625ms <br> - pdelay req = 15.625ms <br> - BMCA fixed configuration |
| 802.1AS Sync Accuracy         | 70ns          | - sync interval = 125ms <br> - pdelay req = 1s                                      |

## See Also
[Ethernet And Networking](../networking.rst)
[Enet Lwip CPSW Example](../../../examples/networking/enet_lwip_cpsw.md)
