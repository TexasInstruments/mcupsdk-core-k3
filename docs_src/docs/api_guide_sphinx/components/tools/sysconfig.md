# SysConfig

(SYSCONFIG_MIGRATION_GUIDE)=
## SysConfig Migration Guide

This section describes what changes for users when moving to the updated SysConfig pinmux support in MCU+ SDK.
Pad settings now come from TI SysConfig device data, the same source used by the TI pinmux tool.
Existing `.syscfg` files load without edits, but the generated pinmux code and some pad settings change.

Applies to AM275x, AM62x, AM62Ax, AM62Dx, AM62Lx and AM62Px.

### Requirements

- SysConfig **1.28.1** is required. Earlier versions such as 1.26.x are not supported.

### Opening Existing Projects

- Existing `.syscfg` files open without errors and keep their locked pin assignments (`$assign`) and explicitly set pad settings (for example `rx`, `pu_pd`).
- Each driver instance now shows an **<Interface> Pinmux** sub-module (for example **UART Pinmux**). Peripheral and pin selection, pin locks and pad settings are configured here.
- The first save of an existing `.syscfg` file rewrites it in the new format. Expect a diff in the file even when no settings were changed.
- Pins that had drive strength set to `fast` are migrated to the **PADCONF**, **BUFF_TYPE** and **DRV_STR** settings on the pinmux sub-module.

### Behaviour Changes

<table>
    <tr>
        <th> Module
        <th> Change
        <th> Remarks
    </tr>
    <tr>
        <td>UART
        <td>Input receiver (rx) disabled on TXD and RTSn, including MCU and WKUP domain UARTs
        <td>Output-only pins. Pin function is unchanged
    </tr>
    <tr>
        <td>EPWM
        <td>Input receiver (rx) disabled on A, B and SYNCO
        <td>Output-only pins. Pin function is unchanged
    </tr>
    <tr>
        <td>HyperBus
        <td>Input receiver (rx) disabled on WPn
        <td>Output-only pin. Pin function is unchanged
    </tr>
    <tr>
        <td>MMCSD
        <td>Input receiver (rx) disabled on CLK
        <td>Output-only pin. Pin function is unchanged
    </tr>
    <tr>
        <td>MMCSD
        <td>Pinmux shown per interface based on that interface's PHY type. Interfaces using a hardware PHY have no pinmux sub-module
        <td>Previously the PHY type of MMC0 was applied to all interfaces
    </tr>
    <tr>
        <td>MCSPI
        <td>Chip select pins are selected on the parent instance using the **Channel N CS Line** options instead of within each channel
        <td>The number of channels must match the number of active CS lines. Duplicate CS lines are flagged as errors
    </tr>
    <tr>
        <td>MCASP
        <td>Transmit clock pins (AFSX, ACLKX) appear only when TX is enabled; receive clock pins (AFSR, ACLKR) only when RX is enabled
        <td>Each serializer owns its own AXR pin. Pad settings of serializer pins follow the parent MCASP instance
    </tr>
    <tr>
        <td>MCASP (AM275x)
        <td>External clock pins are now configured in the generated pinmux
        <td>Previously these pins were left unconfigured
    </tr>
    <tr>
        <td>GPIO
        <td>RX and pull settings moved from the GPIO instance to the pin in the **GPIO Pinmux** sub-module. On AM275x, ADC GPI uses the GPIO interface and cannot be enabled together with MCU_GPIO
        <td>Existing settings are migrated automatically
    </tr>
    <tr>
        <td>Panel (HDMI)
        <td>The I2C instance used by the HDMI bridge is no longer locked
        <td>Selecting a different I2C instance than the bridge requires raises a validation error
    </tr>
    <tr>
        <td>All drivers
        <td>Writes to read-only pin settings in `.syscfg` files are reported as errors
        <td>For example `epwm1.EPWM.SYNCI.rx = false;`. Remove such lines
    </tr>
</table>

### Generated Code Changes

- The full pad configuration register is now written for every pin. Fields not set by the user take the hardware reset value.
- Schmitt trigger and deep-sleep input/pull are now enabled on all pins; previously these bits were written as 0. This matches the TI pinmux tool output.
- Lines in the generated `ti_pinmux_config.c` use a different, longer expression format. Register values differ from earlier releases even where the pin function is unchanged.
- Comments in the generated pinmux code show the instance name (for example `CONFIG_EPWM0`) instead of the peripheral name (for example `EHRPWM0`).
- `pinmux.h` provides new macros for the remaining pad configuration fields (Schmitt trigger, input debounce, deep-sleep, wakeup, isolation and pad lock) for use in hand-written Pinmux_PerCfg_t tables.

### Action Required

1. **Lock pins you depend on with `$assign`.** Pins that are not locked may be placed on different balls by the newer SysConfig solver. This has been seen in some GPIO examples.
2. **Remove writes to read-only pin settings** from `.syscfg` files if SysConfig reports them as errors.
3. **Review MCSPI chip select configuration** and confirm the **Channel N CS Line** selections match the intended CS pins.
