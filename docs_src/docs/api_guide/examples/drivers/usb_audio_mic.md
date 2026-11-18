# USB Audio Mic {#EXAMPLES_DRIVERS_USB_AUDIO_MIC}

This example configures the AM275x as a USB Audio Class microphone. It captures stereo audio from the 3.5 mm line-in jack (J2 Top) through McASP receive path and streams the audio to a host PC over USB.

# Introduction

The application:

- Initializes TinyUSB and the USB Audio device class
- Exposes the device as a USB Audio microphone device
- Captures audio samples using McASP and transfers them over the USB isochronous audio endpoint
- Demonstrates how to integrate the device-side USB audio stack with the McASP audio pipeline

This example is the device-side analog of a USB microphone and is intended for USB audio validation and host interoperability testing.

# Supported Combinations {#EXAMPLES_DRIVERS_USB_AUDIO_MIC_COMBOS}

\cond SOC_AM275X 

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | r5fss0-0_freertos
 Toolchain      | ti-arm-clang
 Boards         | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/usb/device/usb_audio_mic

\endcond

# Steps to Run the Example

- **When using CCS projects to build**, import the CCS project for the required combination and build it using the CCS project menu (see [Using SDK with CCS Projects](../../developer_guides/ccs_projects.md)).
- **When using makefiles to build**, note the required combination and build using the make command (see [Using SDK with Makefiles](../../developer_guides/makefile_build.md)).

# Hardware Setup

\cond SOC_AM275X

- To test the application, one can use a Windows/Linux PC as a USB host.
- Connect the J25 on {{ VAR_BOARD_NAME_LOWER }} to the USB host.

\endcond

# Run the Example

- Load and run the built example from CCS.
- Once the device enumerates, the board is recognized as a USB audio input device.
- Connect an analog source to the 3.5 mm audio line-in jack J2 (Top).
- Open a host audio application or command-line recorder and select the enumerated USB audio device as the input.

# Audio Configuration

- USB format: PCM
- Sample rate: 48 kHz
- Channels: 2
- Resolution: 32-bit
- Audio connection: 3.5 mm audio line-in jack J2 (Top)

# Windows Host

- Open **Sound settings** and verify that the board appears under **Input** devices.
- Select the board as the default recording device.
- Start recording using an application such as **Voice Recorder**, Audacity, or another recording tool.
- Adjust the host volume and mute settings if no audio is received.

# Linux Host

- List ALSA recording devices:

\code
  arecord -l
\endcode

\imageStyle{usb_mic_enum.png,width:50%}
\image html USB audio microphone device enumerated on the host

# See Also

\ref DRIVERS_USB

# Sample Output

Shown below is a sample output when the application is run,

\code
[USB] Audio microphone mode example started
\endcode