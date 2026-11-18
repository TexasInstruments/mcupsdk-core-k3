# SBL DFU Uniflash

This example is a USB DFU-based flash-writer application. It receives firmware image files over USB and programs the target flash at the offsets specified in the file header.

## Introduction

The example:

- Uses the TinyUSB DFU device class
- Works with the `usb_dfu_uniflash.py` script mentioned in the flash utilities documentation
- Initializes the bootloader-related SoC setup required for flash programming
- Receives one or more files over USB and performs flash write, verify, or erase operations based on the file metadata
- Is used as a USB-based flashing server for the device

This is similar in purpose to the UART-based uniflash flow, but uses DFU as the transport instead of UART. The host tool drives the protocol and `dfu-util` handles the DFU exchange.

## Supported Combinations

::::{only} SOC_AM275X

| Parameter | Value |
|---|---|
| CPU + OS | wkup-r5fss0-0 nortos |
| Toolchain | ti-arm-clang |
| Board | {{ VAR_BOARD_NAME_LOWER }} |
| Example folder | examples/drivers/boot/sbl_dfu_uniflash |

::::

## Steps to Run the Example

- **When using CCS projects to build**, import the CCS project for the required combination and build it using the CCS project menu (see [Using SDK with CCS Projects](../../developer_guides/ccs_projects.md)).
- **When using makefiles to build**, note the required combination and build using the make command (see [Using SDK with Makefiles](../../developer_guides/makefile_build.md)).

This is primarily a flashing application; it is loaded through the USB DFU path instead of the usual CCS debug flow.

## Host Setup

- Connect the board to the USB host PC.
- Use the DFU toolchain expected by the SDK flash utility.
- Run the corresponding flash script or host-side command to send the image file to the board.

## Example Flow

When a file is received over USB DFU, the firmware inspects the metadata in the file header and performs one of the following operations:

- Flash the image at the specified offset
- Verify the data written at the specified offset
- Erase the flash region for the requested size

The device stays active and continues to process incoming files until reset or power-cycle.

::::SOC_AM275X

### Run the Example

:::{admonition} Configuration file selection
For an HS-SE device:

- Use `default_sbl_dfu_ospi_hs.cfg` when flashing to OSPI NOR.
- Use `default_sbl_dfu_emmc_hs.cfg` when flashing to eMMC.

For an HS-FS device:

- Use `default_sbl_dfu_ospi_hs_fs.cfg` when flashing to OSPI NOR.
- Use `default_sbl_dfu_emmc_hs_fs.cfg` when flashing to eMMC.
:::

Run the following command from `${SDK_INSTALL_PATH}/tools/boot`.
The script automatically selects DFU transport for sending the dfu flashwriter. To force UART transport, provide the serial port with `-p`.

#### Using UART Transport

For Linux:

```bash
python3 usb_dfu_uniflash.py --cfg=sbl_prebuilt/am275x-evm/sbl_dfu_ospi_hs_fs.cfg -p /dev/ttyACM0
```

For Windows:

```bat
python usb_dfu_uniflash.py --cfg=sbl_prebuilt/am275x-evm/sbl_dfu_ospi_hs_fs.cfg -p COM4
```

Replace `/dev/ttyACM0` or `COM4` with the UART serial port assigned to the board.

#### Using ROM DFU Transport

For Linux:

```bash
python3 usb_dfu_uniflash.py --cfg=sbl_prebuilt/am275x-evm/sbl_dfu_ospi_hs_fs.cfg
```

For Windows:

```bat
python usb_dfu_uniflash.py --cfg=sbl_prebuilt/am275x-evm/sbl_dfu_ospi_hs_fs.cfg
```

When ROM DFU transport is used, set the board to ROM DFU boot mode before running the command. The script waits for the DFU device to enumerate and then sends the flash writer and configured flash images.

::::

## See Also

- [USB DFU](usb_dfu.md)
- [USB Device Driver](../../components/drivers/usb.md)
- [Flash Utilities](../../components/tools/tools_flash.md)
- [UART Uniflash examples](sbl_uart_uniflash.md)
