# SBL DFU

## Introduction

**SBL_DFU** is a bootloader that boots multicore applications received via USB DFU (Device Firmware Upgrade). It is analogous to the UART bootloader (SBL UART).

- DFU is a standard USB device class for firmware upgrades. This bootloader uses DFU to transfer application images from the host PC to the device RAM.
  - It uses the DFU class from the TinyUSB stack. Please refer to [USB Device Driver](../../components/drivers/usb.md) for more information.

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

:::{note}
The bootloader uses a small metadata buffer (8KB) for storing ELF headers and certificates. Application segments are loaded directly to their target addresses, so the maximum image size is limited only by available device RAM.
:::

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

```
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
```

## Supported Combinations

::::{only} SOC_AM275X

| Parameter | Value |
|---|---|
| CPU + OS | wkup-r5fss0-0 freertos |
| Toolchain | ti-arm-clang |
| Board | {{ VAR_BOARD_NAME_LOWER }} |
| Example folder | examples/drivers/boot/sbl_dfu |

::::

## Steps to Run the Example

Since this is a bootloader and is used as an SOC initialization binary, the example will be run every time you boot an application using this bootloader. It is generally sent via ROM DFU or UART (depending on boot mode), unlike other examples which are usually loaded with CCS. Nevertheless, you can build this example using makefiles or via CCS by importing it as a project.

- **When using CCS projects to build**, import the CCS project for the required combination and build it using the CCS project menu (see [Using SDK with CCS Projects](../../developer_guides/ccs_projects.md)).
- **When using makefiles to build**, note the required combination and build using the make command (see [Using SDK with Makefiles](../../developer_guides/makefile_build.md)).

## Example Usage

- Make sure the dfu-util tool is installed on your host PC.
  - On Windows, ensure appropriate USB generic drivers are installed.
- Prepare your MCELF application image(s) to boot

The application boot is a 4-step process:

### Step 1: Put Device into DFU Boot Mode

Configure the boot mode switches on your EVM to DFU boot mode (see [EVM Setup](../../developer_guides/evm_setup.md)).

### Step 2: Verify DFU Device Enumeration

Connect the USB cable between the EVM and the host PC. Verify that the correct DFU device is detected by running:

```bash
dfu-util -l
```

You should see the AM275x ROM DFU device listed.

### Step 3: Send SBL DFU Bootloader via ROM DFU
### Step 4: Send Application MCELF via SBL DFU

:::{important}
**Do NOT use dfu-util directly to send MCELF images!**

The raw MCELF file must be parsed and fragmented by the `usb_bootloader.py` script. The script:
- Parses the MCELF structure (ELF headers, segments, note segment)
- Fragments the image into DFU objects with proper headers
- Sends objects in the correct sequence (metadata → segments → markers)

Sending a raw MCELF with dfu-util will fail because the bootloader expects the fragmented protocol.
:::

Use the **usb_bootloader.py script** (see next section) to send MCELF images.

### Run the Script

For Linux:
```bash
python3 ${SDK_INSTALL_PATH}/tools/boot/usb_bootloader.py --cfg=${SDK_INSTALL_PATH}/tools/boot/sbl_prebuilt/am275x-evm/sbl_dfu_hs_fs.cfg
```

For Windows:
```bat
python %SDK_INSTALL_PATH%\tools\boot\usb_bootloader.py --cfg=%SDK_INSTALL_PATH%\tools\boot\sbl_prebuilt\am275x-evm\sbl_dfu_hs_fs.cfg
```

### Script Output Example

```

Parsing config file ...
Parsing config file ... SUCCESS. Found 7 command(s) !!!

Executing command 1 of 7 ...
Found SBL DFU bootloader ... sending sbl_prebuilt/am275x-evm/sbl_dfu.release.hs_fs.tiimage
Sending sbl_dfu.release.hs_fs.tiimage ...
Sent bootloader sbl_prebuilt/am275x-evm/sbl_dfu.release.hs_fs.tiimage of size 453577 bytes in 1.36s.                                                                              
Executing command 2 of 7 ...
Sending ../../examples/drivers/ipc/ipc_rpmsg_echo/am275x-evm/r5fss0-0_freertos/ti-arm-clang/ipc_rpmsg_echo.release.mcelf.hs_fs ...
Transferring: 100%|██████████████████████████████████████████████████████████████████████████████████████████████████████████████████████| 52.7k/52.7k [00:03<00:00, 20.2kbytes/s]

```


## See Also

- [USB Device Driver](../../components/drivers/usb.md)
- [USB Bootloader Python Script](../../components/tools/tools_boot.md#usb-bootloader-python-script)
- [Multicore ELF Format](../../developer_guides/mcelf_format.md)
