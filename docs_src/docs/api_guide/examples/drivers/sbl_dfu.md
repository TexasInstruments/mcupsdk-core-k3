# SBL DFU {#EXAMPLES_DRIVERS_SBL_DFU}

## Introduction

**SBL_DFU** is a bootloader that boots multicore applications received via USB DFU (Device Firmware Upgrade). It is analogous to the UART bootloader (SBL UART).

- DFU is a standard USB device class for firmware upgrades. This bootloader uses DFU to transfer application images from the host PC to the device RAM.
  - It uses the DFU class from the TinyUSB stack. Please refer to \ref DRIVERS_USB for more information.

- SBL DFU implements a **fragmented object-based protocol** where the host-side script (`usb_bootloader.py`) parses MCELF images and sends them as a series of **DFU objects** with metadata headers:
  1. **Metadata Object**: Contains ELF headers, program headers, and certificate information
  2. **Segment Objects**: Individual loadable segments with core ID and load address
  3. **Image Transfer Done Marker**: Signals completion of one MCELF image
  4. **Transfer Completed Marker**: Signals all images have been sent

- The SBL DFU bootloader receives these objects via USB DFU and:
  - Parses and validates the metadata object to extract ELF structure
  - Loads each segment object directly to the target core's memory address
  - Performs authentication (if required)
  - Initializes CPU cores and boots the application after all images are received

- This allows for:
  - **Memory-efficient loading**: Segments are loaded directly to their final destination without buffering the entire image
  - **Multicore support**: The Note segment in the MCELF format specifies which core each segment should run on

- Refer to the [USB DFU 1.1 specification](https://www.usb.org/sites/default/files/DFU_1.1.pdf) to learn more about the USB DFU class.

\note The bootloader uses a small metadata buffer (8KB) for storing ELF headers and certificates. Application segments are loaded directly to their target addresses, so the maximum image size is limited only by available device RAM.

## Object-Based DFU Protocol

The host-side `usb_bootloader.py` script implements a custom protocol on top of standard USB DFU:

### DFU Object Structure

Each DFU object consists of:
- **Header**: Contains magic number, message type, session ID, segment metadata
- **Payload**: Variable-length data (metadata, segment data, or empty for markers)

### Message Types

1. **SBL_DFU_MSG_METADATA (0x01)**
   - Sent once per MCELF image
   - Contains: X.509 certificate, ELF headers, program headers, note segment
   - Buffered in device RAM for parsing

2. **SBL_DFU_MSG_SEGMENT (0x02)**
   - Sent for each PT_LOAD segment in the MCELF
   - Contains: Raw segment data to load at specified address
   - Loaded directly to target core's memory from USB receive buffer

3. **SBL_DFU_MSG_IMG_TRANSFER_DONE (0x03)**
   - Sent after all segments of one MCELF image
   - Triggers authentication finalization (if enabled)
   - Signals readiness for next image

4. **SBL_DFU_MSG_TRANSFER_COMPLETED (0x04)**
   - Sent after all MCELF images in the session
   - Triggers CPU initialization and boot sequence

### Transfer Flow Example

For a multicore application with 2 MCELF images:

\code
Session Start
├─ Image 0 → Core A
│  ├─ METADATA object (ELF headers + cert)
│  ├─ SEGMENT object 1
│  ├─ SEGMENT object 2
│  └─ IMG_TRANSFER_DONE marker
├─ Image 1 → Core B
│  ├─ METADATA object (ELF headers + cert)
│  ├─ SEGMENT object 1
│  └─ IMG_TRANSFER_DONE marker
└─ TRANSFER_COMPLETED marker → Boot Application
\endcode

# Supported Combinations  {#EXAMPLES_DRIVERS_SBL_DFU_COMBOS}

\cond SOC_AM275X

 Parameter      | Value
 ---------------|-----------
 CPU + OS       | r5fss0-0_freertos
 Toolchain      | ti-arm-clang
 Boards         | @VAR_BOARD_NAME_LOWER
 Example folder | examples/drivers/boot/sbl_dfu

\endcond

# Steps to Run the Example

- **When using CCS projects to build**, import the CCS project for the required combination and build it using the CCS project menu (see [Using SDK with CCS Projects](../../developer_guides/ccs_projects.md)).
- **When using makefiles to build**, note the required combination and build using the make command (see [Using SDK with Makefiles](../../developer_guides/makefile_build.md)).

This is primarily a flashing application; it is loaded through the USB DFU path instead of the usual CCS debug flow.

# Host Setup

- Connect the board to the USB host PC.
- Use the DFU toolchain expected by the SDK flash utility.
- Run the corresponding flash script or host-side command to send the image file to the board.

# Example Flow

When a file is received over USB DFU, the firmware inspects the metadata in the file header and performs one of the following operations:

- Flash the image at the specified offset
- Verify the data written at the specified offset
- Erase the flash region for the requested size

The device stays active and continues to process incoming files until reset or power-cycle.

\cond SOC_AM275X

### Run the Example

Configuration file selection

For an HS-SE device:

- Use `default_sbl_dfu_ospi_hs.cfg` when flashing to OSPI NOR.
- Use `default_sbl_dfu_emmc_hs.cfg` when flashing to eMMC.

For an HS-FS device:

- Use `default_sbl_dfu_ospi_hs_fs.cfg` when flashing to OSPI NOR.
- Use `default_sbl_dfu_emmc_hs_fs.cfg` when flashing to eMMC.
\endcond

Run the following command from `${SDK_INSTALL_PATH}/tools/boot`.
The script automatically selects DFU transport for sending the dfu flashwriter. To force UART transport, provide the serial port with `-p`.

## Using UART Transport

For Linux:

\code
python3 usb_dfu_uniflash.py --cfg=sbl_prebuilt/am275x-evm/sbl_dfu_ospi_hs_fs.cfg -p /dev/ttyACM0
\endcode

For Windows:

\code
python usb_dfu_uniflash.py --cfg=sbl_prebuilt/am275x-evm/sbl_dfu_ospi_hs_fs.cfg -p COM4
\endcode

Replace `/dev/ttyACM0` or `COM4` with the UART serial port assigned to the board.

## Using ROM DFU Transport

For Linux:

\code
python3 usb_dfu_uniflash.py --cfg=sbl_prebuilt/am275x-evm/sbl_dfu_ospi_hs_fs.cfg
\endcode

For Windows:

\code
python usb_dfu_uniflash.py --cfg=sbl_prebuilt/am275x-evm/sbl_dfu_ospi_hs_fs.cfg
\endcode

When ROM DFU transport is used, set the board to ROM DFU boot mode before running the command. The script waits for the DFU device to enumerate and then sends the flash writer and configured flash images.

# See Also

\ref DRIVERS_USB
