# USB DFU

This example demonstrates a USB Device Firmware Upgrade (DFU) device using TinyUSB. The device receives firmware image data from the host and echoes back the upload payload for validation, while also exposing the DFU download/upload flow expected by `dfu-util`.

## Introduction

The application:

- Initializes the TinyUSB DFU device class
- Accepts firmware image downloads over USB
- Stores received data in a local buffer
- Sends the received data back to the host on upload request
- Prints the received file contents over UART0 after the manifest phase completes

This is a USB class-based flash/firmware transfer example and is intended to validate DFU enumeration and transfer behavior.

## Supported Combinations

::::{only} SOC_AM275X

| Parameter | Value |
|---|---|
| CPU + OS | r5fss0-0 freertos |
| Toolchain | ti-arm-clang |
| Board | {{ VAR_BOARD_NAME_LOWER }} |
| Example folder | examples/drivers/usb/device/usb_dfu |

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

- Launch the executable from CCS or load it using the relevant project flow.
- When the application is running, the DFU device is detected on the host PC.

  - Windows:

    ```bash
    dfu-util -l
    ```

  - Linux:

    ```bash
    sudo dfu-util -l
    ```

- If the device enumerates successfully, the DFU device is visible to the host.

```{figure} ../../../api_guide/images/examples/usb/usb_dfu_enum.png
:align: center
**DFU device detected on the host**
```

- If the DFU device is not detected, most likely the WinUSB driver is not installed.

### Download Data to the Device

- Open the UART terminal for the board to view the output.
- Use a file containing test data, for example `test_data.txt`.

  - Windows:

    ```bash
    dfu-util -a 0 -i 0 -D test_data.txt
    ```

  - Linux:

    ```bash
    sudo dfu-util -a 0 -i 0 -D test_data.txt
    ```

```{figure} ../../../api_guide/images/examples/usb/dfu_cmd.png
:align: center
**DFU download command**
```

- After the download completes, the application logs the received file content over UART0.

```{figure} ../../../api_guide/images/examples/usb/dfu_download.png
:align: center
**Content of the received file displayed on the serial port**
```

### Upload Data from the Device

- Run the following command:

  - Windows:

    ```bash
    dfu-util -a 0 -i 0 -U upload_data.txt
    ```

  - Linux:

    ```bash
    sudo dfu-util -a 0 -i 0 -U upload_data.txt
    ```

```{figure} ../../../api_guide/images/examples/usb/dfu_upload_data.png
:align: center
**Data sent by the DFU device to the DFU host**
```

- Once the DFU upload transaction is successful, open `upload_data.txt` to inspect the received contents.

## See Also

- [USB Device Driver](../../components/drivers/usb.md)
- [SBL DFU Uniflash](sbl_dfu_uniflash.md)
- [Flash utilities](../../components/tools/tools_flash.md)
