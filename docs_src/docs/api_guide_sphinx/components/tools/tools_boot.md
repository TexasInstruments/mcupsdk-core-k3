# Booting Tools

::::{only} SOC_AM62X or SOC_AM62AX or SOC_AM62DX or SOC_AM62PX or SOC_AM64X or SOC_AM243X or SOC_AM275X or SOC_AM263X or SOC_AM273X or SOC_AWR294X or SOC_J722S

:::{admonition} Note
To see the exact sequence of steps in which applications and secondary bootloader (SBL) are converted from compiler generated .out files to boot images, see the makefile `makefile_ccs_bootimage_gen` that is included in every example and secondary bootloader (SBL) CCS project.
:::

::::

::::{only} SOC_AM62LX

:::{admonition} Note
To see the exact sequence of steps in which applications are converted from compiler generated .out files to boot images, see the makefile `makefile_ccs_bootimage_gen` that is included in every example CCS project.
:::

::::


:::{admonition} Note
If you are using makefile based build, then see the file named `makefile` in the example folder.
:::


## Introduction

This section describes the various tools that are used to create boot images for all the SDK applications

## Important files and folders

<table>
<tr>
    <th>Folder/Files
    <th>Description
</tr>
<tr><td colspan="2" bgcolor=#F0F0F0> ${SDK_INSTALL_PATH}/tools/boot/</td></tr>

::::{only} SOC_AM62X or SOC_AM62AX or SOC_AM62DX or SOC_AM62PX or SOC_AM64X or SOC_AM243X or SOC_AM275X or SOC_AM263X or SOC_AM273X or SOC_AWR294X or SOC_J722S

<tr>
    <td>multicoreImageGen/
    <td>Tool to combine multiple RPRC into a single binary
</tr>
<tr>
    <td>out2rprc/
    <td>Tool to convert compiler generated ELF .out for a CPU to a compact and loadable binary representation, called RPRC.
</tr>
<tr>
    <td>sbl_prebuilt/
    <td>Pre-built secondary bootloader (SBL) images and flash configuration files for different supported EVMs
</tr>

::::

<tr>
    <td>signing/
    <td>Security signing scripts need to create boot images that can be booted by ROM bootloader (RBL)
</tr>

::::{only} SOC_AM62X or SOC_AM62AX or SOC_AM62DX or SOC_AM62PX or SOC_AM64X or SOC_AM243X or SOC_AM275X or SOC_AM263X or SOC_AM273X or SOC_AWR294X or SOC_J722S

<tr>
    <td>xipGen/
    <td>Tool to split a RPRC file generated from <code>out2rprc</code> into two files containing non-XIP and XIP sections.
</tr>
<tr>
    <td>uart_bootloader.py
    <td>Python script used to send the SBL and appimage binaries over UART using XMODEM protocol in UART boot mode
</tr>
<tr>
    <td>uart_uniflash.py
    <td>Python script used to flash SBL and applications to EVM flash using UART. See <a href="tools_flash.html">Flashing Tools</a> for more details.
</tr>
::::


:::{only} SOC_AM275X
   <tr>
       <td>genimage.py
       <td>Python script used to generate multicore elf image from individual core elf images.
   </tr>
:::

</table>


::::{only} SOC_AM275X

**MCELF Image Gen**
   - This tool takes individual core ELF files as input and combines their segments to create a single ELF file.

   - Shown below is the file format for an mcelf image file and its metacontent as seen by `readelf`


     ![MCELF Image File Format](../../images/am275x/tools_mcelf_format.png)
   - Segment data from each input ELF file is extracted and appended together to form a single list of segments.
   - The program header table fields are then re-calculated and the header table is regenerated using information from this new segment list.
   - Once that is done, from the updated program header, the ELF header is regenerated.
   - The first segment is the note segment. It can be customized to store information according to your application. By default the note segment contains vendor information, segment to core mapping and entry points.
   - The segment sizes can be manipulated using appropriate arguments.


     Argument                | Description
     ------------------------|-------------------
     `--core-img`            | Path to individual binaries of each core. It is a mandatory argument. Input is given in this format: `--core-img=0:<core0_binary.out> --core-img=1:<core1_binary.out>`
     `--output`              | The output file name. It is a mandatory argument. `--output=<file_name>.mcelf`
     `--merge-segments`      | Enable merging segments based on a tolerance limit. Default value is false.
     `--tolerance-limit`     | The maximum difference (in bytes) between the end address of previous segment and start address of current segment for merging the segments. Default value is zero.
     `--ignore-context`      | Enable merging of segments that are of different cores. Default value is false.
     `--xip`                 | XIP section's start and end address seperated by a colon. It creates a new file `<filename>.mcelf_xip`. Default value is 'none' (XIP is disabled). To enable XIP creation: `--xip=0x60100000:0x60200000`
     `--max_segment_size`    | Maximum allowed size of a loadable segment. This feature can only be used with merge_segments disabled. Default value is 8192 bytes.
     `--xlat`                | SOC specific Address Translation. (Under development, reserved for future use)
     `--sso`                 | Shared static objects. (Under development, reserved for future use)

   - The input for arguments 3-7 are defined in {MCU_SDK_PATH}/devconfig/devconfig.mak file.

   - Given below are the structs used in the bootloader library to parse a 32 bit MCELF binary

   ```C
   #define E_IDENT 16

   /* ELF HEADER */
   typedef struct Bootloader_ELFH32_s
   {
       uint8_t  e_ident[E_IDENT];
       uint16_t e_type;
       uint16_t e_machine;
       uint32_t e_version;
       uint32_t e_entry;
       uint32_t e_phoff;
       uint32_t e_shoff;
       uint32_t e_flags;
       uint16_t e_ehsize;
       uint16_t e_phentsize;
       uint16_t e_phnum;
       uint16_t e_shentsize;
       uint16_t e_shnum;
       uint16_t e_shstrndx;

   } Bootloader_ELFH32;

   /* PROGRAM HEADER */
   typedef struct Bootloader_ELFPH32_s
   {
   	uint32_t type;
       uint32_t offset;
       uint32_t vaddr;
       uint32_t paddr;
       uint32_t filesz;
       uint32_t memsz;
       uint32_t flags;
       uint32_t align;

   } Bootloader_ELFPH32;

   /* NOTE SEGMENT */
   typedef struct Bootloader_ELFNote_s
   {
       uint32_t namesz;
       uint32_t descsz;
       uint32_t type;
   } Bootloader_ELFNote;
   ```

   - Use the following command to invoke this script to generate a basic `.mcelf` image from input `.out` files without any segment manipulations

   ```bash
   $ cd tools/boot/multicoreELFImageGen

   $ {PYTHON} genimage.py --core-img={CORE_0_ID}:{core0_app.out} --core-img={CORE_1_ID}:{core1_app.out} --core-img={CORE_2_ID}:{core2_app.out} --core-img={CORE_3_ID}:{core3_app.out} --output={application.mcelf}
   ```

   - The various core ID to be used are as below.

   CORE          | CORE ID
   --------------|--------
   wkup-r5fss0-0 | 0
   r5fss0-0      | 1
   r5fss0-1      | 2
   r5fss1-0      | 3
   r5fss1-1      | 4
   c75ss0-0      | 5
   c75ss1-0      | 6

::::


::::{only} SOC_AM64X or SOC_AM243X or SOC_AM62X or SOC_AM62AX or SOC_AM62DX or SOC_AM62PX or SOC_AM62LX or SOC_AM263X or SOC_AM273X or SOC_AWR294X or SOC_J722S

## Out2RPRC

   - This tool converts the application executable (.out) into custom TI RPRC (.rprc) image - an image loadable by the secondary bootloader (SBL).
   - This tool strips out the initialized sections from the executable file (*.out) and places them in a compact format that the SBL can understand.
   - The output RPRC file is typically much smaller than the original executable (*.out) file.
   - The RPRC files are intermediate files in a format that is consumed by `MulticoreImageGen` tool that generates the final binary that is flashed (`*.appimage`)
   - The RPRC file format contains header to various sections in the executable like section run address, size and
     a overall header which mentions the number of sections and the start offset to the first section.
   - The RPRC magic word is `0x43525052` - which is ASCII equivalent for `RPRC`
   - Shown below is the file header and section format for RPRC files.


       ![RPRC File Format](../../images/tools/tools_rprc_format.png)
   - This tool is provided as a minified JS script. To convert the application executable into RPRC image file, it can be used as

     ```
     cd ${SDK_INSTALL_PATH}/tools/boot/out2rprc
     ${NODE} elf2rprc.js {input application executable file (.out)}
     ```

## Multi-core Image Gen
   - This tool converts the RPRC files created for each CPU into a single combined multicore application image that can be booted by the secondary bootloader (SBL)
   - Shown below is the file format for multicore image files.


     ![Multi-core Image File Format](../../images/tools/tools_multicore_format.png)
   - The number of meta headers present is equal to the number of cores included.
   - The meta header magic word is `0x5254534D` - which is ASCII equivalent for `MSTR`
   - In Windows or Linux, use the following command to convert RPRC images into a multicore `.appimage` file

     ```
     cd ${SDK_INSTALL_PATH}/tools/boot/multicoreImageGen
     ${NODE} multicoreImageGen.js --devID {DEV_ID} --out {Output image file (.appimage)} {core 1 rprc file}@{core 1 id} [ {core n rprc file}@{core n id} ... ]
     ```
       
::::


::::{only} SOC_AM64X or SOC_AM243X

   - In case of {{ VAR_SOC_NAME }}, `DEV_ID` is `55`.
   - The various core ID to be used are as below.

   CORE        | CORE ID
   ------------|--------
   r5fss0-0    | 4
   r5fss0-1    | 5
   r5fss1-0    | 6
   r5fss1-1    | 7
   m4fss0-0    | 14

::::


::::{only} SOC_AM273X

   - In case of {{ VAR_SOC_NAME }}, `DEV_ID` is `55`.
   - The various core ID to be used are as below.

   CORE        | CORE ID
   ------------|--------
   r5fss0-0    | 0
   r5fss0-1    | 1
   c66xdsp_0   | 2

::::


::::{only} SOC_AWR294X

   - In case of {{ VAR_SOC_NAME }}, `DEV_ID` is `55`.
   - The various core ID to be used are as below.

   CORE        | CORE ID
   ------------|--------
   r5fss0-0    | 0
   r5fss0-1    | 1
   c66xdsp_0   | 2
   r4          | 3

::::


::::{only} SOC_AM62X

   - In case of {{ VAR_SOC_NAME }}, `DEV_ID` is `55`.
   - The various core ID to be used are as below.

   CORE          | CORE ID
   --------------|--------
   r5fss0-0      | 4
   m4fss0-0      | 5
   hsm-m4fss0-0  | 6

::::


::::{only} SOC_AM62AX or SOC_AM62DX

   - In case of {{ VAR_SOC_NAME }}, `DEV_ID` is `55`.
   - The various core ID to be used are as below.

   CORE          | CORE ID
   --------------|--------
   r5fss0-0      | 4
   mcu-r5fss0-0  | 5
   hsm-m4fss0-0  | 6
   c75ss0-0      | 7

::::


::::{only} SOC_AM62PX

   - In case of {{ VAR_SOC_NAME }}, `DEV_ID` is `55`.
   - The various core ID to be used are as below.

   CORE          | CORE ID
   --------------|--------
   r5fss0-0      | 4
   mcu-r5fss0-0  | 5
   hsm-m4fss0-0  | 6

::::


::::{only} SOC_AM275X

**HSM MCELF Image Generator Tool**

:::{admonition} Note
Change DEVICE_TYPE to HS in ${SDK_INSTALL_PATH}/devconfig/devconfig.mak and then generate HSM MCELF image for HS-SE device.
:::

- This tool generates a HSM MCELF image by taking the HSM binary (.bin file) as input and wraps it into a MCELF image that can be booted by the SBL.
- The input file location can be mentioned in the `config.mak` file located at ${SDK_INSTALL_PATH}/tools/boot/HSMMCELFImageGen/board/{{ VAR_BOARD_NAME_LOWER }}
- The input file name for HSM bin file can be mentioned in the `config.mak` file.
    - `#Input binary name`
       `HSM_BINARY_NAME = HSM_min_sample.bin`

:::{admonition} Note
If `HSM_BINARY_NAME` is changed, the entry point label in `board/{{ VAR_BOARD_NAME_LOWER }}/linker.cmd` must also be updated. The label is derived from the binary file path by replacing path separators and dots with underscores and prefixing with `_binary_`. For example, `board/am275x-evm/HSM_min_sample.bin` maps to `_binary_board_am275x_evm_HSM_min_sample_bin_start`.
:::

- The output MCELF image name can be mentioned in the `config.mak` file.
    - `#Output appimage name`
      `HSM_APPIMAGE_NAME=hsm.mcelf`

- The HSM core boot ID and load address used by the tool are defined in the `config.mak` file.
    - `BOOTIMAGE_CORE_ID_HSM = 7`
    - `HSM_LOAD_ADDR=0x43C00000`

- Run the makefile at ${SDK_INSTALL_PATH}/tools/boot/HSMMCELFImageGen to generate the HSM MCELF image
    - For Windows

            cd ${SDK_INSTALL_PATH}/tools/boot/HSMMCELFImageGen
            gmake -s BOARD={{ VAR_BOARD_NAME_LOWER }} all

    - For Linux

            cd ${SDK_INSTALL_PATH}/tools/boot/HSMMCELFImageGen
            make -s BOARD={{ VAR_BOARD_NAME_LOWER }} all

- The HSM MCELF image will be generated at ${SDK_INSTALL_PATH}/tools/boot/HSMMCELFImageGen/board/{{ VAR_BOARD_NAME_LOWER }} after running the makefile
    - For GP device: `hsm.mcelf` and `hsm.mcelf.hs_fs`
    - For HS device: `hsm.mcelf.hs`

::::


**Signing Scripts**
- To run these scripts, one needs `openssl` installed as mentioned here, [OpenSSL](../../getting_started/download_and_install.md)

::::{only} SOC_AM62X or SOC_AM62AX or SOC_AM62DX or SOC_AM62PX or SOC_AM64X or SOC_AM243X or SOC_AM275X or SOC_AM263X or SOC_AM273X or SOC_AWR294X or SOC_J722S
   - Signing scripts are a collection of scripts needed to sign ROM images (image booted by ROM - mostly the SBL) and application images (image booted by the SBL)
   - The RBL requires the boot image (mostly SBL), to be signed always, even if we are not using secure boot.
   - We follow a combined boot method for ROM images. Here the ROM Bootloader (RBL) boots the SBL, SYSFW and BOARDCFG together. The boot image would be a binary concatenation of x509 Certificate, SBL, SYSFW, BOARDCFG (and the SYSFW inner certificate in case of HS device) binary blobs. We use a python script to generate this final boot image. This script has a dependency on `openssl` as mentioned before, so make sure you've installed it. To generate a combined boot image, one can do as below:
::::


::::{only} SOC_AM62LX
   - Signing scripts are a collection of scripts needed to sign ROM images (image booted by ROM - application images).
   - The RBL requires the boot image, to be signed always, even if we are not using secure boot.
   - We follow a combined boot method for ROM images. Here the ROM Bootloader (RBL) boots the application image, SYSFW and BOARDCFG together. The boot image would be a binary concatenation of x509 Certificate, SBL, SYSFW, BOARDCFG (and the SYSFW inner certificate in case of HS device) binary blobs. We use a python script to generate this final boot image. This script has a dependency on `openssl` as mentioned before, so make sure you've installed it. To generate a combined boot image, one can do as below:
::::


::::{only} SOC_AM62X or SOC_AM62AX or SOC_AM62DX or SOC_AM62PX or SOC_AM64X or SOC_AM243X or SOC_AM275X or SOC_AM263X or SOC_AM273X or SOC_AWR294X or SOC_J722S
   - For GP devices

     ```
     cd ${SDK_INSTALL_PATH}/tools/boot/signing
     ${PYTHON} rom_image_gen.py --swrv 1 --sbl-bin  <path-to-sbl-binary> --sysfw-bin <path-to-sysfw-binary> --boardcfg-blob <path-to-boardcfg-binary-blob> --boardcfg-sbldata-blob <path-to-boardcfg-sbldata-blob> --sbl-loadaddr ${SBL_RUN_ADDRESS} --sysfw-loadaddr ${SYSFW_LOAD_ADDR} --bcfg-loadaddr ${BOARDCFG_LOAD_ADDR} --bcfg-sbldata-loadaddr ${BOARDCFG_SBLDATA_LOAD_ADDR} --key ${BOOTIMAGE_CERT_KEY} --rom-image <path-to-output-image> --enable-sbldata yes --keyversion $(VERSION)
     ```
::::


::::{only} SOC_AM62X or SOC_AM62AX or SOC_AM62DX or SOC_AM62PX or SOC_AM64X or SOC_AM243X or SOC_AM275X or SOC_AM263X or SOC_AM273X or SOC_AWR294X or SOC_J722S
   - For HS devices, we have to pass the HS SYSFW binaries and also the SYSFW inner certificate to the signing script.

     ```
     cd ${SDK_INSTALL_PATH}/tools/boot/signing
     ${PYTHON} rom_image_gen.py --swrv 1 --sbl-bin <path-to-sbl-binary> --sysfw-bin <path-to-sysfw-binary> --sysfw-inner-cert <path-to-sysfw-inner-cert-binary> --boardcfg-blob <path-to-boardcfg-binary-blob> --boardcfg-sbldata-blob <path-to-boardcfg-sbldata-blob> --sbl-loadaddr ${SBL_RUN_ADDRESS} --sysfw-loadaddr ${SYSFW_LOAD_ADDR} --bcfg-loadaddr ${BOARDCFG_LOAD_ADDR} --bcfg-sbldata-loadaddr ${BOARDCFG_SBLDATA_LOAD_ADDR} --key ${BOOTIMAGE_CERT_KEY} --rom-image <path-to-output-image> --enable-sbldata yes --keyversion $(VERSION)
     ```
::::


::::{only} SOC_AM62LX
   - We have to pass the HS SYSFW binaries along with the SYSFW inner certificate to the signing script. The ATF binary is also sent to the script.

     ```
     cd ${SDK_INSTALL_PATH}/tools/boot/signing
     $(PYTHON) rom_image_gen.py --swrv 1 --sbl-bin <path-to-atf-binary> --sysfw-bin <path-to-sysfw-binary> --sysfw-inner-cert <path-to-sysfw-inner-cert-binary> --boardcfg-blob <path-to-boardcfg-binary-blob> --application-bin <path-to-application-binary> --sbl-loadaddr $(ATF_LOAD_ADDR) --sysfw-loadaddr $(SYSFW_LOAD_ADDR) --bcfg-loadaddr $(BOARDCFG_LOAD_ADDR) --application-loadaddr $(APPLICATION_LOAD_ADDRESS) --key $(BOOTIMAGE_CERT_KEY) --rom-image <path-to-output-image> --dual-stage-boot yes
     ```
::::


::::{only} SOC_AM62X or SOC_AM62AX or SOC_AM62DX or SOC_AM62PX or SOC_AM64X or SOC_AM243X or SOC_AM275X or SOC_AM263X or SOC_AM273X or SOC_AWR294X or SOC_J722S

   - For examples which is loaded by SBL, we use a different signing script. This is solely because of the x509 certificate template differences between ROM and SYSFW. In GP devices appimages are not signed. The signing happens only in HS devices. The script usage is:

     ```
     cd ${SDK_INSTALL_PATH}/tools/boot/signing
     $(PYTHON) appimage_x509_cert_gen.py --bin <path-to-the-binary> --authtype 0 --loadaddr 84000000 --key <signing-key-derived-from-devconfig> --output <output-image-name> --keyversion $(VERSION)
     ```

   - In the case of encryption, two extra options are also passed to the script like so:

     ```
     cd ${SDK_INSTALL_PATH}/tools/boot/signing
     $(PYTHON) appimage_x509_cert_gen.py --bin <path-to-the-binary> --authtype 0 --loadaddr 84000000 --key <signing-key-derived-from-devconfig> --enc y --enckey <encryption-key-derived-from-devconfig> --output <output-image-name> --keyversion $(VERSION)
     ```
::::


- These scripts are invoked in makefiles, and the image generation happens automatically along with the example build. So mostly these scripts need not be manually run.

- Here,

::::{only} SOC_AM62X or SOC_AM62AX or SOC_AM62DX or SOC_AM62PX or SOC_AM64X or SOC_AM243X or SOC_AM275X or SOC_AM263X or SOC_AM273X or SOC_AWR294X or SOC_J722S
  - `SBL_RUN_ADDRESS` is `0x43C00000`
::::


::::{only} SOC_AM62LX
  - `ATF_LOAD_ADDR` is `0x80000000`
  - `APPLICATION_LOAD_ADDRESS` is `0x82000000`
::::


::::{only} SOC_AM62X or SOC_AM62AX or SOC_AM62DX or SOC_AM62PX or SOC_AM64X or SOC_AM243X or SOC_AM275X or SOC_AM263X or SOC_AM273X or SOC_AWR294X or SOC_J722S
  - In the case of GP device, `BOOTIMAGE_CERT_KEY` is `app_degenerateKey.pem`
::::

- In the case of HS device, `BOOTIMAGE_CERT_KEY` is custMpk.pem.


:::{only} SOC_AM62X or SOC_AM62AX or SOC_AM62DX or SOC_AM62PX
   For more details about this see [Enabling Secure Boot](../../developer_guides/secure_boot.md)
:::


These scripts are invoked in makefiles, and the image generation happens
automatically along with the example build. So mostly these scripts need
not be manually run.
If the user build-system is different from TI's makefile system, it needs to
be ensured that the same is followed as part of the post build steps.

::::{only} SOC_AM62X or SOC_AM62AX or SOC_AM62DX or SOC_AM62PX or SOC_AM64X or SOC_AM243X or SOC_AM275X or SOC_AM263X or SOC_AM273X or SOC_AWR294X or SOC_J722S
   The devconfig has ENC_SBL_ENABLED=yes and that is why for HS-SE devices, the SBL
   image is encrypted by default.
::::


:::{only} SOC_AM64X or SOC_AM243X
**XIP Image Generator Tool**

   - This tool, splits a input RPRC application file, into two RPRC files,
      - First RPRC file, containing non-XIP sections and the application entry point
      - Second RPRC file, containing XIP sections. Here, adjacent sections are merged into one section

   - The final number of sections in both RPRC files taken together can be less
     than the sections in the input file due to section merging in the XIP RPRC file.


     ![XIP Image Generation Tool flow](../../images/tools/tools_xip_gen.png)
   - The non-XIP RPRC file should be flashed and booted via SBL as usual

   - The XIP RPRC file should be flashed via the SDK flash writer, using the command `--flash-xip`,
     the flash writer in this case will flash sections at the flash address mentioned in the RPRC section header.

   - To see the detailed options supported by the tool, run this tool with the option `--help`.
     Example, output in Windows is shown below,

          > cd {SDK_INSTALL_PATH}/tools/boot/xipGen
     > xipGen.exe

       XIP Image Creation Tool  - (c) Texas Instruments 2021, created on Apr 19 2021

       Usage: xipGen [options]

       Description,
       This tool, splits a input RPRC application file, into two RPRC files,
       - First RPRC file, containing non-XIP sections. The application entry point is assumed
           to be in non-XIP region.
       - Second RPRC file, containing XIP sections. The RPRC entry point is set to 0 and
           adjacent XIP sections are merged

       Note, the final number of sections in both RPRC files taken together can be less
       than the sections in the input file due to section merging in the XIP RPRC file.

       The non-XIP RPRC file should be flashed and booted via SBL as usual

       The XIP RPRC file should be flashed via the SDK flash writer, the flash writer will
       flash sections at the flash address mentioned in the RPRC sections

       Options,
       --input, -i : input RPRC file,
       --output, -o : output RPRC file of non-XIP sections,
       --output-xip, -x : output RPRC file of XIP sections,
       --flash-start-addr, -f : XIP flash address space start, specified in hex. If not specified 0x60000000 is used
       --flash-size, -s : XIP flash address space size in units of mega bytes, specified as integer. If not specified 256 MB is used
       --verbose, -v : Verbose prints are enabled during the tool execution
       --help, -h : Shows this help
:::


::::{only} SOC_AM62X or SOC_AM62AX or SOC_AM62DX or SOC_AM62PX or SOC_AM64X or SOC_AM243X or SOC_AM275X or SOC_AM263X or SOC_AM273X or SOC_AWR294X or SOC_J722S
## UART Bootloader Python Script
   - This script is used in UART boot mode for sending the SBL and appimage binaries to the EVM via UART using XMODEM protocol
   - Make sure that python3 and its dependent modules are installed in the host machine as mentioned in [Python3](../../getting_started/download_and_install.md)
   - Booting via UART is slow, but is useful if application loading via CCS or OSPI boot is not an option
   ::::{only} SOC_AM62X
   - Make sure the UART port used for terminal is identified as mentioned in [Setup UART Terminal](../../getting_started/am62x_evm_setup.md)
   - Make sure you have the EVM power cable and UART cable connected as shown in [Cable Connections](../../getting_started/am62x_evm_setup.md)
   ::::

   ::::{only} SOC_AM62AX
   - Make sure the UART port used for terminal is identified as mentioned in [Setup UART Terminal](../../getting_started/am62ax_evm_setup.md)
   - Make sure you have the EVM power cable and UART cable connected as shown in [Cable Connections](../../getting_started/am62ax_evm_setup.md)
   ::::

   ::::{only} SOC_AM62DX
   - Make sure the UART port used for terminal is identified as mentioned in [Setup UART Terminal](../../getting_started/am62dx_evm_setup.md)
   - Make sure you have the EVM power cable and UART cable connected as shown in [Cable Connections](../../getting_started/am62dx_evm_setup.md)
   ::::

   ::::{only} SOC_AM62PX
   - Make sure the UART port used for terminal is identified as mentioned in [Setup UART Terminal](../../getting_started/am62px_evm_setup.md)
   - Make sure you have the EVM power cable and UART cable connected as shown in [Cable Connections](../../getting_started/am62px_evm_setup.md)
   ::::

   ::::{only} SOC_AM275X
   - Make sure the UART port used for terminal is identified as mentioned in [Setup UART Terminal](../../getting_started/am275x_evm_setup.md)
   - Make sure you have the EVM power cable and UART cable connected as shown in [Cable Connections](../../getting_started/am275x_evm_setup.md)
   ::::

   ::::{only} SOC_AM62LX
   - Make sure the UART port used for terminal is identified as mentioned in [Setup UART Terminal](../../getting_started/am62lx_evm_setup.md)
   - Make sure you have the EVM power cable and UART cable connected as shown in [Cable Connections](../../getting_started/am62lx_evm_setup.md)
   ::::

   - To boot applications using this script, **POWER OFF the EVM**
   ::::{only} SOC_AM62X
   - Switch to [UART BOOT MODE](../../getting_started/am62x_evm_setup.md).
   ::::
   ::::{only} SOC_AM62AX
   - Switch to [UART BOOT MODE](../../getting_started/am62ax_evm_setup.md).
   ::::
   ::::{only} SOC_AM62DX
   - Switch to [UART BOOT MODE](../../getting_started/am62dx_evm_setup.md).
   ::::
   ::::{only} SOC_AM62PX
   - Switch to [UART BOOT MODE](../../getting_started/am62px_evm_setup.md).
   ::::
   ::::{only} SOC_AM275X
   - Switch to [UART BOOT MODE](../../getting_started/am275x_evm_setup.md).
   ::::
   ::::{only} SOC_AM62LX
   - Switch to [UART BOOT MODE](../../getting_started/am62lx_evm_setup.md).
   ::::
   - **POWER ON the EVM**
   - To confirm that the board is in UART boot mode, open the UART terminal and confirm that you see the character 'C' getting printed on the console every 2-3 seconds.
   - Now close the terminal. This is important as the script won't be able to function properly if the UART terminal is open.
   - Update the appimage path on sbl_prebuilt/{board}/default_sbl_uart_hs_fs.cfg file
   :::{admonition} Note
   For HS-SE device, use default_sbl_uart_hs.cfg as the cfg file. 
   :::
   - Open a command prompt and run the below command to send the SBL and application binary to the EVM 
     - on Linux    
          cd ${SDK_INSTALL_PATH}/tools/boot
  python uart_bootloader.py -p /dev/ttyUSB0 --cfg=sbl_prebuilt/{board}/default_sbl_uart_hs_fs.cfg

     - on Windows
          cd ${SDK_INSTALL_PATH}/tools/boot
     python uart_bootloader.py -p -p COM<x> --cfg=sbl_prebuilt/{board}/default_sbl_uart_hs_fs.cfg
     
   - When you execute this, the script first sends the uart bootloader, and then the multicore appimage
   - After the multicore appimage is successfully parsed, the uart bootloader sends an acknowledgment to the script
   and waits for 5 seconds before running the application binary
   - Upon receiving the ack, the script will exit successfully
   - Connect to the UART terminal within 5 seconds to see logs from the application
   - Below are the logs of the script after all the files have been sent
          Sending the UART bootloader sbl_prebuilt/{board}/sbl_uart.release.tiimage ...
     Sent bootloader sbl_prebuilt/{board}/sbl_uart.release.tiimage of size 243975 bytes in 23.94s.

     Sending the application ../../examples/drivers/udma/udma_memcpy_polling/{board}/r5fss0-0_nortos/ti-arm-clang/udma_memcpy_polling.release.appimage ...
     Sent application ../../examples/drivers/udma/udma_memcpy_polling/{board}/r5fss0-0_nortos/ti-arm-clang/udma_memcpy_polling.release.appimage of size 99580 bytes in 11.74s.
     [STATUS] Application load SUCCESS !!!
     Connect to UART in 5 seconds to see logs from UART !!!
::::


::::{only} SOC_AM275X
## USB Bootloader Python Script
   - This script is used for booting applications via SBL DFU (Device Firmware Upgrade) using USB
   - The script automates the entire boot flow and handles MCELF (Multicore ELF) parsing and fragmentation
   - Make sure that python3 and its dependent modules are installed in the host machine as mentioned in [Python3](../../getting_started/download_and_install.md)
   - Make sure the UART port used for terminal is identified as mentioned in [Setup UART Terminal](../../getting_started/am275x_evm_setup.md)
   - Make sure you have the EVM power cable, UART cable, and USB cable connected as shown in [Cable Connections](../../getting_started/am275x_evm_setup.md)

   **Features**
   - **Automatic Transport Selection**:
     - If serial port provided via `-p` → UART XMODEM for SBL transfer
     - No serial port → ROM DFU for SBL transfer
   - **MCELF Parsing**: Parses multicore ELF images and extracts:
     - X.509 certificates
     - ELF headers (32-bit and 64-bit support)
     - Program headers and note segment (core mapping)
     - Loadable segments with metadata
   - **Fragmented Transfer Protocol**: Implements object-based DFU protocol
     - Sends metadata objects (8KB max)
     - Sends segment objects with headers
     - Sends completion markers
   - **Session Management**: Generates unique session IDs and tracks transfer state
   - **Error Handling**: Retry logic for transient USB errors
   - **Progress Display**: Shows real-time transfer progress

   **Command Line Options**

   | Option | Description | Default |
   |---|---|---|
   | `--cfg` | Configuration file path | Required |
   | `-p, --serial-port` | Serial port for UART bootstrap (e.g., /dev/ttyUSB0) | None (uses ROM DFU) |
   | `--verbose` | Enable verbose debug logging | False |

   **Usage Examples**

   - **ROM DFU Bootstrap** (Recommended)
     - **POWER OFF the EVM**
     - Switch to [DFU BOOT MODE](../../getting_started/am275x_evm_setup.md)
     - **POWER ON the EVM**
     - Run the script:

       For Linux:

           cd ${SDK_INSTALL_PATH}/tools/boot
           python3 usb_bootloader.py --cfg=sbl_prebuilt/am275x-evm/sbl_dfu_hs_fs.cfg

       For Windows:

           cd ${SDK_INSTALL_PATH}/tools/boot
           python usb_bootloader.py --cfg=sbl_prebuilt\am275x-evm\sbl_dfu_hs_fs.cfg

   - **UART Bootstrap**
     - **POWER OFF the EVM**
     - Switch to [UART BOOT MODE](../../getting_started/am275x_evm_setup.md)
     - **POWER ON the EVM**
     - Confirm 'C' character appears on UART terminal every 2-3 seconds
     - Close the UART terminal
     - Run the script with serial port:

       For Linux:

           cd ${SDK_INSTALL_PATH}/tools/boot
           python3 usb_bootloader.py --cfg=sbl_prebuilt/am275x-evm/sbl_dfu_hs_fs.cfg -p /dev/ttyUSB0

       For Windows:

           cd ${SDK_INSTALL_PATH}/tools/boot
           python usb_bootloader.py --cfg=sbl_prebuilt\am275x-evm\sbl_dfu_hs_fs.cfg -p COM<x>

   :::{admonition} Note
   For HS-SE device, use `sbl_dfu_hs.cfg` as the configuration file.
   :::

   **Script Workflow**

   1. Parse configuration file and resolve file paths
   2. Select bootstrap transport (UART if serial port provided, otherwise ROM DFU)
   3. Wait for device enumeration (ROM DFU or UART)
   4. Send SBL DFU bootloader via selected transport
   5. Wait for SBL DFU to enumerate (1s settle time)
   6. For each MCELF image:
      - Parse MCELF structure (certificate, ELF headers, segments)
      - Create and send metadata object (header + first 4KB)
      - For each PT_LOAD segment:
        - Create and send segment object (header + segment data)
      - Send IMG_TRANSFER_DONE marker
   7. Send TRANSFER_COMPLETED marker
   8. Report transfer statistics and boot status

   **Script Output**

       Parsing config file ...
       Parsing config file ... SUCCESS. Found 3 command(s) !!!

       Executing command 1 of 3 ...
       Found SBL DFU bootloader ... sending sbl_dfu.release.hs_fs.tiimage
       Sending sbl_dfu.release.hs_fs.tiimage ...
       Sent bootloader sbl_dfu.release.hs_fs.tiimage of size 453577 bytes in 1.36s.

       Executing command 2 of 3 ...
       Sending application1.mcelf.hs_fs ...
       Transferring: 100%|████████| 52.7k/52.7k [00:03<00:00, 20.2kbytes/s]
       Sent application1.mcelf.hs_fs of size 52734 bytes in 3.21s.

       Executing command 3 of 3 ...
       Sending application2.mcelf.hs_fs ...
       Transferring: 100%|████████| 48.2k/48.2k [00:02<00:00, 19.8kbytes/s]
       Sent application2.mcelf.hs_fs of size 48256 bytes in 2.95s.

   **DFU Object Protocol Details**

   The script implements a custom fragmented protocol on top of standard USB DFU:

   - **METADATA Object (0x01)**: Contains X.509 cert, ELF headers, program headers, note segment
   - **SEGMENT Object (0x02)**: Contains raw segment data for direct loading to core memory
   - **IMG_TRANSFER_DONE Marker (0x03)**: Signals completion of one MCELF image
   - **TRANSFER_COMPLETED Marker (0x04)**: Signals all images sent, triggers boot

   Each object has a 36-byte header with magic number (0xBF0000BF), message type, session ID, segment metadata, core ID, and load address.

   For more details, see [SBL DFU](../../examples/drivers/sbl_dfu.md)
::::


:::{only} SOC_J722S
**QNX Appimage Generator Tool**
   - This tool generates a QNX Appimage by taking the (ATF, OPTEE, IFS-QNX) as input.
   - Copy pre-built Linux Binaries to {SDK_INSTALL_PATH}/tools/boot/qnxAppimageGen/board/qnxBinaries
   - The input file names for ATF, OPTEE and QNX can also be mentioned in the `config.mak` file.
       - `#Input QNX binaries`\n
          `ATF_BIN_NAME=bl31.bin`\n
          `OPTEE_BIN_NAME=bl32.bin`\n
          `QNX_BIN_NAME=qnx-ifs`\n
   - The load address for ATF, OPTEE and QNX need to be mentioned in the `config.mak` file.
       - `#QNX image load address`\n
         `ATF_LOAD_ADDR=0x0701a0000`\n
         `OPTEE_LOAD_ADDR=0x9e800000`\n
         `QNX_LOAD_ADDR=0x80080000`\n
   - The output appimage name can be mentioned in the `config.mak` file.
       - `#Output appimage name`\n
         `QNX_BOOTIMAGE_NAME=qnx.appimage.hs_fs`\n
   - Run the makefile at {SDK_INSTALL_PATH}/tools/boot/qnxAppimageGen to generate the QNX appimage
       - For Linux

               cd ${SDK_INSTALL_PATH}/tools/boot/qnxAppimageGen
               make -s BOARD={{ VAR_BOARD_NAME_LOWER }} all

   - The QNX appimage wil be generated at {SDK_INSTALL_PATH}/tools/boot/qnxAppimageGen/board/{{ VAR_BOARD_NAME_LOWER }} after running the makefile
:::


:::::{only} SOC_AM64X or SOC_AM62X or SOC_AM62AX or SOC_AM62PX or SOC_J722S or SOC_AM62DX
**Linux Appimage Generator Tool**

:::{admonition} Note
Change DEVICE_TYPE to HS in ${SDK_INSTALL_PATH}/devconfig/devconfig.mak and then generate Linux Appimage for HS-SE device.
:::

- This tool generates a Linux Appimage by taking the Linux binaries (ATF, OPTEE, SPL) as input and generates a Linux appimage containing the input Linux binaries.

::::{only} SOC_AM62X or SOC_AM62AX or SOC_AM62PX
- In the falcon mode, A53 SPL is replaced by the Linux kernel so that Linux can boot up directly. For more information on obtaining Kernel and DTB, refer to Processor-SDK-Linux.
::::
::::{only} SOC_AM62X or SOC_AM62AX or SOC_AM62PX or SOC_J722S or SOC_AM62DX
- The input file location can be mentioned in the `config.mak` file located at {SDK_INSTALL_PATH}/tools/boot/linuxAppimageGen/board/{{ VAR_BOARD_NAME_LOWER }}
- **PSDK_LINUX_PATH** mentions the path of Processor-SDK-Linux installer.
::::

::::{only} SOC_AM62X
- **PSDK_LINUX_PREBUILT_IMAGES** mentions the path of prebuilt images necessary for Linux appimage.
  - PSDK_LINUX_PREBUILT_IMAGES?=\$(PSDK_LINUX_PATH)/board-support/prebuilt-images/am62xx-evm
  - In case of AM62X-SK-LP board,
    - PSDK_LINUX_PREBUILT_IMAGES?=\$(PSDK_LINUX_PATH)/board-support/prebuilt-images/am62xx-lp-evm
  - In case of AM62X-SIP-SK board,
    - PSDK_LINUX_PREBUILT_IMAGES?=\$(PSDK_LINUX_PATH)/board-support/prebuilt-images/am62xxsip-evm
::::

::::{only} SOC_AM62AX
- **PSDK_LINUX_PREBUILT_IMAGES** mentions the path of prebuilt images necessary for Linux appimage.
  - PSDK_LINUX_PREBUILT_IMAGES?=\$(PSDK_LINUX_PATH)/board-support/prebuilt-images
::::

::::{only} SOC_AM62PX
- **PSDK_LINUX_PREBUILT_IMAGES** mentions the path of prebuilt images necessary for Linux appimage.
  - PSDK_LINUX_PREBUILT_IMAGES?=\$(PSDK_LINUX_PATH)/board-support/prebuilt-images/am62pxx-evm-display-cluster
  - By default for linux appimage, the config takes input from display cluster prebuilt images that implements changes required for early splash and display sharing with SBL boot flow.
  - In order to use default linux boot with SBL flow, use
    - PSDK_LINUX_PREBUILT_IMAGES?=\$(PSDK_LINUX_PATH)/board-support/prebuilt-images/am62pxx-evm.
::::

::::{only} SOC_AM62DX
- **PSDK_LINUX_PREBUILT_IMAGES** mentions the path of prebuilt images necessary for Linux appimage.
  - PSDK_LINUX_PREBUILT_IMAGES?=\$(PSDK_LINUX_PATH)/board-support/prebuilt-images
::::

::::{only} SOC_AM64X
- The input file names for ATF, OPTEE and SPL can also be mentioned in the `config.mak` file.
  - `#Input linux binaries`\n
    `ATF_BIN_NAME=bl31.bin`\n
    `OPTEE_BIN_NAME=bl32.bin`\n
    `SPL_BIN_NAME=u-boot-spl.bin-am64xx-evm`\n
- The load address for ATF, OPTEE and SPL need to be mentioned in the `config.mak` file.
  - `#Linux image load address`\n
    `ATF_LOAD_ADDR=0x0701a0000`\n
    `OPTEE_LOAD_ADDR=0x9e800000`\n
    `SPL_LOAD_ADDR=0x80080000`\n
::::

::::{only} SOC_AM62X
- The input file names for ATF, OPTEE and SPL can also be mentioned in the `config.mak` file.
  - `#Input linux binaries`\n
    `ATF_BIN_NAME=bl31.bin`\n
    `OPTEE_BIN_NAME=bl32.bin`\n
    `SPL_BIN_NAME=u-boot-spl.bin-am62xx-evm`\n
  - In the falcon mode\n
    `ATF_BIN_NAME=bl31.bin`\n
    `OPTEE_BIN_NAME=bl32.bin`\n
    `KERN_BIN_NAME=Image`\n
    `FDT_BIN_NAME=k3-am625-sk.dtb`\n
::::

::::{only} SOC_AM62AX
- The input file names for ATF, OPTEE and SPL can also be mentioned in the `config.mak` file.
  - `#Input linux binaries`\n
    `ATF_BIN_NAME=bl31.bin`\n
    `OPTEE_BIN_NAME=bl32.bin`\n
    `SPL_BIN_NAME=u-boot-spl.bin-am62axx-evm`\n
  - In the falcon mode\n
    `ATF_BIN_NAME=bl31.bin`\n
    `OPTEE_BIN_NAME=bl32.bin`\n
    `KERN_BIN_NAME=Image`\n
    `FDT_BIN_NAME=k3-am62a7-sk.dtb`\n
::::

::::{only} SOC_AM62PX
- The input file names for ATF, OPTEE and SPL can also be mentioned in the `config.mak` file.
  - `#Input linux binaries`\n
    `ATF_BIN_NAME=bl31.bin`\n
    `OPTEE_BIN_NAME=bl32.bin`\n
    `SPL_BIN_NAME=u-boot-spl.bin-am62pxx-evm`\n
  - In the falcon mode\n
    `ATF_BIN_NAME=bl31.bin`\n
    `OPTEE_BIN_NAME=bl32.bin`\n
    `KERN_BIN_NAME=Image`\n
    `FDT_BIN_NAME=k3-am62p5-sk.dtb`\n
::::

::::{only} SOC_AM62DX
- The input file names for ATF, OPTEE and SPL can also be mentioned in the `config.mak` file.
  - `#Input linux binaries`\n
    `ATF_BIN_NAME=bl31.bin`\n
    `OPTEE_BIN_NAME=bl32.bin`\n
    `SPL_BIN_NAME=u-boot-spl.bin-am62dxx-evm`\n
::::

::::{only} SOC_AM62X or SOC_AM62AX or SOC_AM62PX or SOC_AM62DX
- The load address for ATF, OPTEE and SPL need to be mentioned in the `config.mak` file.
  - `#Linux image load address`\n
    `ATF_LOAD_ADDR=0x80000000`\n
    `OPTEE_LOAD_ADDR=0x9e800000`\n
    `SPL_LOAD_ADDR=0x80080000`\n
  - In the falcon mode\n
    `ATF_LOAD_ADDR=0x80000000`\n
    `OPTEE_LOAD_ADDR=0x9e800000`\n
    `KERN_LOAD_ADDR=0x82000000`\n
    `FDT_LOAD_ADDR=0x88000000`\n
::::

::::{only} SOC_AM62X
:::{admonition} Note
In case of **AM62x SIP** board, the load address for ATF, OPTEE and SPL is:
- `#Linux image load address`\n
  `ATF_LOAD_ADDR=0x80000000`\n
  `OPTEE_LOAD_ADDR=0x80080000`\n
  `SPL_LOAD_ADDR=0x82000000`\n
- In the falcon mode\n
  `ATF_LOAD_ADDR=0x80000000`\n
  `OPTEE_LOAD_ADDR=0x80080000`\n
  `KERN_LOAD_ADDR=0x82000000`\n
  `FDT_LOAD_ADDR=0x88000000`\n
:::
::::

::::{only} SOC_AM62X or SOC_AM62AX or SOC_AM62PX or SOC_J722S or SOC_AM62DX
- The output appimage name can be mentioned in the `config.mak` file.
  - `#Output appimage name`\n
    `LINUX_BOOTIMAGE_NAME=linux.appimage`\n

- Run the makefile at {SDK_INSTALL_PATH}/tools/boot/linuxAppimageGen to generate the Linux appimage
  - For Windows

    ```
    cd ${SDK_INSTALL_PATH}/tools/boot/linuxAppimageGen
    gmake -s BOARD={{ VAR_BOARD_NAME_LOWER }} all
    ```

  - For Linux

    ```
    cd ${SDK_INSTALL_PATH}/tools/boot/linuxAppimageGen
    make -s BOARD={{ VAR_BOARD_NAME_LOWER }} all
    ```
::::
::::{only} SOC_AM62X or SOC_AM62AX or SOC_AM62PX
- For Falcon

  ```
  cd ${SDK_INSTALL_PATH}/tools/boot/linuxAppimageGen
  make -s BOARD={{ VAR_BOARD_NAME_LOWER }} all FALCON_MODE=1
  ```
::::

::::{only} SOC_AM62X
- In case of AM62X-SK-LP board, use `am62x-sk-lp` as the BOARD in make command
- In case of AM62X-SIP-SK board, use `am62x-sip-sk` as the BOARD in make command
::::

::::{only} SOC_AM62X or SOC_AM62AX or SOC_AM62PX or SOC_J722S or SOC_AM62DX
- The Linux appimage wil be generated at {SDK_INSTALL_PATH}/tools/boot/linuxAppimageGen/board/{{ VAR_BOARD_NAME_LOWER }} after running the makefile

::::
:::::


:::::{only} SOC_AM62X or SOC_AM62AX or SOC_AM62PX or SOC_AM62DX or SOC_AM275X or SOC_J722S
## HSM Appimage Generator Tool

:::{admonition} Note
Change DEVICE_TYPE to HS in ${SDK_INSTALL_PATH}/devconfig/devconfig.mak and then generate Linux Appimage for HS-SE device.
:::

::::{only} SOC_AM62X or SOC_AM62AX or SOC_AM62DX or SOC_AM62PX or SOC_AM64X or SOC_AM243X or SOC_AM263X or SOC_AM273X or SOC_AWR294X
:::{admonition} Attention
GCC AARCH64 compiler installation is required for HSM appimage generation. Refer [GCC AARCH64 Compiler](../../getting_started/download_and_install.md)
:::
::::

- This tool generates a HSM Appimage by taking the HSM binaries (.bin file) as input and generates an appimage containing the input HSM binary.
- The tool also generates signed raw HSM binaries for direct loading to HSM RAM at address 0x43C00000, in addition to the AppImage format loaded via DDR.
- The input file location can be mentioned in the `config.mak` file located at {SDK_INSTALL_PATH}/tools/boot/HSMAppimageGen/board/{{ VAR_BOARD_NAME_LOWER }}
- The input file name for HSM bin file can be mentioned in the `config.mak` file.
  - `#Input binary name`\n
    `HSM_BINARY_NAME = HSM_min_sample.bin`\n
- The output appimage name can be mentioned in the `config.mak` file.
  - `#Output appimage name`\n
    `HSM_APPIMAGE_NAME=hsm.appimage`\n
- Run the makefile at {SDK_INSTALL_PATH}/tools/boot/HSMAppimageGen to generate the HSM appimage and signed raw binary
  - For Windows

    ```
    cd ${SDK_INSTALL_PATH}/tools/boot/HSMAppimageGen
    gmake -s BOARD={{ VAR_BOARD_NAME_LOWER }} all
    ```

  - For Linux

    ```
    cd ${SDK_INSTALL_PATH}/tools/boot/HSMAppimageGen
    make -s BOARD={{ VAR_BOARD_NAME_LOWER }} all
    ```

::::{only} SOC_AM62X
- Incase of AM62X-SK-LP baord use `am62x-sk-lp` as the BOARD in make command
- Incase of AM62X-SIP-SK board, use `am62x-sip-sk` as the BOARD in make command
::::

- The makefile generates the following outputs:
- The raw signed binaries support both encrypted and non-encrypted configurations (controlled by `ENC_ENABLED` in devconfig)
- The HSM appimage and raw signed binary will be generated at {SDK_INSTALL_PATH}/tools/boot/HSMAppimageGen/board/{{ VAR_BOARD_NAME_LOWER }} after running the makefile
:::::


::::{only} SOC_AM64X or SOC_AM243X

**SoC ID parser Python Script**

   - Boot ROM reports SoC ID on UART console of the device when UART boot mode is selected. It reports on both GP and HS devices and it provides insights into device configuration which would be helpful for debugs.

   - uart_boot_socid.py is a python based parser to convert the hexadecimal numbers reported by ROM to human readable text, below are the steps involved to use this parser. This will be helpful in debugging the device boot issue. This will also help to see important information about device like device type, prime/non-prime, key count, key revision, MPK hash etc.

   - Steps to use the parser:

   1) Copy the soc id reported in UART console to socid.txt (socid.txt)

   2) execute

      $python uart_boot_socid.py socid.txt
   
   - Example Output:

   SoC ID Header Info: \n  \n

   NumBlocks : [2] \n   \n

   SoC ID Public ROM Info: \n \n

   SubBlockId : 1 \n
   SubBlockSize : 26 \n
   DeviceName : am64x  \n
   DeviceType : HSSE \n
   DMSC ROM Version : [0, 1, 1, 1] \n
   R5 ROM Version : [0, 1, 1, 1] \n \n

   SoC ID Secure ROM Info: \n \n

   Sec SubBlockId : 2 \n
   Sec SubBlockSize : 166 \n
   Sec Prime : 0 \n
   Sec Key Revision : 1 \n
   Sec Key Count : 1 \n
   Sec TI MPK Hash : aa1f8e3095042e5c71ac40ede5b4e8c85fa87e03305ae0ea4f47933e89f4164aeb5a12ae13778f49de0622c1a578e6e747981d8c44a130f89a336a887a7955ee \n
   Sec Cust MPK Hash : 1f6002b07cd9b0b7c47d9ca8d1aae57b8e8784a12f636b2b760d7d98a18f189760dfd0f23e2b0cb10ec7edc7c6edac3d9bdfefe0eddc3fff7fe9ad875195527d \n
   Sec Unique ID : fd6e232b89dfc6ea125c2fa09f25f95034e08a54797490c32bf47c64bf4c8f21 \n

::::

