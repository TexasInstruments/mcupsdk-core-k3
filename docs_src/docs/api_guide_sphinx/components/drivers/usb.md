# USB Device Driver

## Introduction

The USB software stack consists of the following layers:

- **Application:** The USB device application implements a USB class such as CDC, DFU, or Audio.
- **TinyUSB:** TinyUSB provides the USB device core and USB class implementations.
- **TinyUSB porting layer:** This layer connects TinyUSB requests to the AM275x USB device driver.
- **USB device driver:** This is the hardware-specific software layer for the AM275x Synopsys DWC3 USB controller.
- **SoC porting layer:** This layer configures clocks, PHY, interrupts, pinmux, and the USB2SS wrapper.

Application developers should normally use TinyUSB APIs. Applications that require direct hardware control can use the USB device driver APIs described in the sections below.

::::{only} SOC_AM275X

```{figure} ../../../api_guide/images/am275x/usb_cdc_tinyusb_arch.png
:align: center
**AM275x USB software stack**
```
::::

## Supported Features

### TinyUSB

::::{only} SOC_AM275X
TinyUSB is an open-source cross-platform USB Host/Device stack for embedded system, designed to be memory-safe with no dynamic allocation and thread-safe with all interrupt events are deferred then handled in the non-ISR task function.

:::{admonition} Note
Supported TinyUSB version is 0.20.0
:::

The AM275x examples currently demonstrate the following USB device classes:

- USB CDC-ACM
- USB DFU
- USB Audio microphone
- USB Audio speaker

TinyUSB provides the USB device core and class implementations. The AM275x examples run TinyUSB in device mode.
::::

### USB Device Driver

The USB device driver provides a programming interface for the Synopsys DWC3 USB controller and supports:

- USB device instance creation and deletion
- USB device mode configuration
- USB device endpoint handling
- USB device data transfer
- USB device interrupts and DMA

### SoC Porting Layer

The SoC porting layer for USB device driver is the glue layer between the SoC and the USB device driver and does the below,

- Configures the USB bus clock
- Configures the USB PHY reference clock
- Initializes the USB PHY
- Initializes the USB2SS wrapper
- Configures the controller interrupt
- Configures the required pinmux and device mode settings

## SysConfig Features

The USB examples use SysConfig to configure the USB peripheral and generated hardware initialization files.

SysConfig can initialize:

- The USB device instance
- Clock configuration
- Pinmux configuration
- Interrupt configuration
- USB Device classes configuration

## USB Examples

- [USB CDC Echo](../../examples/drivers/usb_cdc_echo.md)
- [USB DFU](../../examples/drivers/usb_dfu.md)
- [USB Audio Microphone](../../examples/drivers/usb_audio_mic.md)
- [USB Audio Speaker](../../examples/drivers/usb_audio_speaker.md)
- [SBL DFU Uniflash](../../examples/drivers/sbl_dfu_uniflash.md)
- [SBL DFU](../../examples/drivers/sbl_dfu.md)

## Features Not Supported

- USB host mode
- USB dual-role or OTG mode
- USB 3.0 
- Other TinyUSB class drivers that do not have a corresponding example 

## Important Files and Directory Structure

::::{only} SOC_AM275X
| Path | Description |
|---|---|
| `source/drivers/usb/tinyusb/tinyusb/src` | TinyUSB core and class source files |
| `source/drivers/usb/tinyusb/tinyusb/src/device` | TinyUSB USB device core |
| `source/drivers/usb/tinyusb/portable/am275x` | AM275x-specific TinyUSB porting files |
| `source/drivers/usb/syn/v0/include` | USB device driver public and DWC3 headers |
| `source/drivers/usb/syn/v0/src` | USB DWC3 core implementation |
| `source/drivers/usb/syn/v0/soc/am275x` | AM275x USB SoC, PHY, and wrapper implementation |
| `examples/drivers/usb/device` | AM275x USB device examples |
::::

## Additional References

- [TinyUSB project](https://github.com/hathach/tinyusb)
- [USB CDC Echo example](../../examples/drivers/usb_cdc_echo.md)
- [USB DFU example](../../examples/drivers/usb_dfu.md)
- [USB Audio Microphone example](../../examples/drivers/usb_audio_mic.md)
- [USB Audio Speaker example](../../examples/drivers/usb_audio_speaker.md)
