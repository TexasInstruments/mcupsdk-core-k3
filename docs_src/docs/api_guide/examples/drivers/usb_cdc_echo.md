# USB CDC Echo {#EXAMPLES_DRIVERS_USB_CDC_ECHO}

This example configures the device as a USB CDC-ACM device using TinyUSB. It enumerates as two virtual COM ports on a host PC and echoes back the received data with case conversion.

# Introduction

The application:

- Initializes the TinyUSB USB core and CDC class
- Creates two virtual COM ports visible to the host
- Echoes alphabetic input back in lower-case on one port and upper-case on the other
- Is useful for validating CDC enumeration and host communication over USB

# Supported Combinations {#EXAMPLES_DRIVERS_USB_CDC_ECHO_COMBOS}

\cond SOC_AM275X 

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | r5fss0-0_freertos
 Toolchain      | ti-arm-clang
 Boards         | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/usb/device/usb_cdc_echo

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

- Launch a CCS debug session and run the executable (see [CCS Launch, Load and Run](../../getting_started/ccs_launch.md)).
- When the device is running, the host enumerates two CDC serial ports.

# Windows Host

- Open the Device Manager to confirm the two COM ports are present.

\imageStyle{usb_cdc_echo_example_enum.png,width:50%}
\image html COM ports (COM3 and COM4) displayed using Device Manager

- Connect to each port with a serial port communication program such as Tera Term.

\imageStyle{usb_cdc_echo_example_com3.png,width:50%}
\image html Using Tera Term to connect to port 

\imageStyle{usb_cdc_echo_example_com4.png,width:50%}
\image html Using Tera Term to connect to port 2

- Type ASCII characters into either port.
- Type in any alphabetic characters; the lower case of the input will be displayed on one COM port and the upper case of the input will be displayed on the other COM port.

\imageStyle{usb_cdc_echo_example_lower.png,width:50%}
\image html Lower-case input echoed

\imageStyle{usb_cdc_echo_example_upper.png,width:50%}
\image html Upper-case input echoed

- The first port echoes lower-case characters, while the second port echoes upper-case characters.

# Linux Host

- The ports appear as `/dev/ttyACM0` and `/dev/ttyACM1` in most cases.
- Adjust permissions if needed and open them using a serial terminal such as PuTTY.

\imageStyle{usb_cdc_echo_linux_ttyacm0.png,width:50%}
\image html Using PuTTY to connect to port 1

\imageStyle{usb_cdc_echo_linux_ttyacm1.png,width:50%}
\image html Using PuTTY to connect to port 2

- Type characters and observe the echoed output on both ports.

\imageStyle{usb_cdc_echo_linux_lower.png,width:50%}
\image html Lower-case input echoed

\imageStyle{usb_cdc_echo_linux_upper.png,width:50%}
\image html Upper-case input echoed

# See Also

\ref DRIVERS_USB