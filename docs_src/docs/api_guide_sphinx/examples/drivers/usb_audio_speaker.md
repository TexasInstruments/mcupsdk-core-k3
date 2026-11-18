# USB Audio Speaker

This example configures the AM275x as a USB Audio Class speaker device. It receives audio data from a host PC over USB and plays it out through from audio line out jack (J3 Top) using McASP transmit path.

## Introduction

The application:

- Initializes TinyUSB and the USB Audio device class
- Exposes the board as a USB audio speaker device
- Receives audio data over the USB isochronous endpoint
- Forwards the data to the McASP audio playback path
- Demonstrates USB audio host to device streaming

This example validates USB audio playback and host interoperability for speaker class audio devices.

## Supported Combinations

::::{only} SOC_AM275X

| Parameter | Value |
|---|---|
| CPU + OS | r5fss0-0 freertos |
| Toolchain | ti-arm-clang |
| Board | {{ VAR_BOARD_NAME_LOWER }} |
| Example folder | examples/drivers/usb/device/usb_audio_speaker |

::::

## Steps to Run the Example

- **When using CCS projects to build**, import the CCS project for the required combination and build it using the CCS project menu (see [Using SDK with CCS Projects](../../developer_guides/ccs_projects.md)).
- **When using makefiles to build**, note the required combination and build using the make command (see [Using SDK with Makefiles](../../developer_guides/makefile_build.md)).

### Hardware Setup

::::{only} SOC_AM275X

- To test the application, one can use a Windows/Linux PC as a USB host.
- Connect the J25 on {{ VAR_BOARD_NAME_LOWER }} to the USB host.

::::

### Run the Example

- Load and run the built example from CCS.
- Once the device enumerates, the board is recognized as a USB audio output device.
- Connect powered speakers or headphones to the 3.5 mm audio line-out jack J3 (Top).
- Open a host audio application or media player and select the enumerated USB audio device as the output.

### Audio Configuration

- USB format: PCM
- Sample rate: 48 kHz
- Channels: 2
- Resolution: 32-bit
- Audio connection: 3.5 mm audio line-out jack J3 (Top)

### Windows Host

- Open **Sound settings** and verify that the board appears under **Output** devices.
- Select the board as the default playback device.
- Play a supported 48 kHz, stereo PCM audio file or stream.
- Verify that audio is present on J3 (Top).
- Adjust the host volume and the board USB audio volume/mute control if required.

### Linux Host

- List ALSA playback devices:

  ```bash
  aplay -l
  ```
```{figure} ../../../api_guide/images/am275x/usb_speaker_enum.png
:align: center
**USB audio speaker device enumerated on the host**
```

## See Also

- [USB Audio Mic](usb_audio_mic.md)
- [USB CDC Echo](usb_cdc_echo.md)
- [USB Device Driver](../../components/drivers/usb.md)

## Sample Output

Shown below is a sample output when the application is run,

```
[USB] Audio speaker mode example initialized
```
