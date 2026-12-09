
let common = system.getScript("/common");

/* SOC specific overrides for pinmux data */

/* Override mux mode value for SoCs where device data has wrong values (e.g. MII_G_RT). */
function getPinModeOverRide(peripheralPin, muxSetting)
{
    let mode = muxSetting.mode;

    if( muxSetting.peripheralPin.peripheralName.includes("PRU_ICSS")
     && muxSetting.peripheralPin.peripheralName.includes("MII_G_RT") )
    {
        /* In MII_G_RT sub-peripheral within PRU_ICSS the mux value in device is not as expected.
         * Hence changing the value to match the requirement in SW
         */
        if(muxSetting.mode === "14")
            mode = "1";
        if(muxSetting.mode === "13")
            mode = "0";
    }

    return mode;
}

/* Returns mux mode integer for a resolved pin, applying SoC-specific overrides. */
function getPinMode(peripheralPin)
{
    let devicePin = system.deviceData.devicePins[peripheralPin.$solution.packagePinName];
    if (devicePin === undefined) return null
    let muxSetting = _.find(devicePin.mux.muxSetting,
                                function(muxSetting) {
                                    return (muxSetting.peripheralPin.name == peripheralPin.$solution.peripheralPinName);
                                }
                            );

    let muxMode = muxSetting.mode;

    /* work around to override issues in pinmux for a SOC */
    {
        muxMode = getPinModeOverRide(peripheralPin, muxSetting);
    }

    return muxMode;
}

/* True for SoCs requiring special handling for fast drive strength in code generation. */
function needsFastDriveStrengthFix()
{
    return ["am62x", "am62ax", "am62dx", "am62px"].includes(common.getSocName());
}

/* --- Helper Functions --- */

/* Returns all configurable defaults from SysConfig device database as a name→value map. */
function getDeviceDataDefaults(pin)
{
    let cfg = system.deviceData.peripheralPins[pin.$solution.peripheralPinName]?.interfacePin?.configurables;
    if (!cfg) return {};
    return _.reduce(cfg, (result, c) => { result[c.name] = c.default; return result; }, {});
}

/* Parses hex reset value string (e.g. "0x00060007") to integer for bit extraction. */
function parseResetValue(hexVal)
{
    return parseInt(hexVal.replace("0x", ""), 16);
}

/* Extracts single bit from integer reset value. */
function getRstBit(rstBits, bitPos)
{
    return ((rstBits >>> bitPos) & 1) !== 0;
}

/* Extracts multi-bit field [hi:lo] from integer reset value. */
function getRstField(rstBits, hi, lo)
{
    return (rstBits >>> lo) & ((1 << (hi - lo + 1)) - 1);
}

/* Returns debounce field value (bits 13:11) from pin config or hw reset fallback. */
function getDebounce(pinConfig, rstBits)
{
    let val = pinConfig.DEBOUNCE_SEL;
    if (val === undefined) return getRstField(rstBits, 13, 11);
    if (val === "Disabled") return 0;
    if (typeof val === "string" && val.includes("CFG"))
        return parseInt(val.replace("CFG", ""));
    return getRstField(rstBits, 13, 11);
}

/* Returns drive strength field value (bits 20:19): inst model > old pin model > hw reset. */
function getDriveStrength(pinConfig, rstBits)
{
    // inst.DRV_STR primary (with buffer type matching)
    if (pinConfig.inst_DRV_STR !== undefined) {
        let instBufType = pinConfig.inst_BUFF_TYPE;
        if (instBufType === pinConfig.bufferType) {
            if (instBufType === "LVCMOS") {
                if (pinConfig.inst_DRV_STR === "Nominal") return 0;
                if (pinConfig.inst_DRV_STR === "Slow") return 1;
                if (pinConfig.inst_DRV_STR === "Fast") return 2;
            }
            // 1P8_LVCMOS: use SLEW_RATE
            if (instBufType === "1P8_LVCMOS") {
                if (pinConfig.inst_SLEW_RATE === "Fast") return 0;
                if (pinConfig.inst_SLEW_RATE === "Slow") return 1;
                return getRstField(rstBits, 20, 19);
            }
        }
        return getRstField(rstBits, 20, 19);
    }

    // pin.drv_str fallback (old model)
    if (pinConfig.drv_str !== undefined) {
        if (pinConfig.drv_str === "fast") return 2;
        if (pinConfig.drv_str === "nom") return 0;
    }

    return getRstField(rstBits, 20, 19);
}

/* Adds macroName to options (set) or ~macroName to notOptions (clear) based on condition. */
function addBit(options, notOptions, condition, macroName)
{
    if (condition)
        options.push(macroName);
    else
        notOptions.push("~" + macroName);
}

/* Collects all pin configurables into one flat object for use by getPinConfigCStruct. */
function fetchPinConfigurables(pin, interfaceName, inst)
{
    let devicePin = system.deviceData.devicePins[pin.$solution.packagePinName];

    /* pu_pd/rx source: GPIO/MCU_GPIO wrapper instance (GPIOpin/MCU_GPIOpin); all others pin.
     * Wrapper holds user-set values for both new-format files and migrated old files. */
    let obj = (interfaceName === "GPIO" || interfaceName === "MCU_GPIO")
        ? inst?.[interfaceName + "_pinmux"]
        : pin;

    return {
        // Pin direct — from wrapper instance for GPIO/MCU_GPIO (pinOnly returns no config array)
        st_en: obj?.st_en ?? pin.st_en,
        FORCE_DS_EN: obj?.FORCE_DS_EN ?? pin.FORCE_DS_EN,
        DS_EN: obj?.DS_EN ?? pin.DS_EN,
        WKUP_EN: obj?.WKUP_EN ?? pin.WKUP_EN,
        WK_LVL: obj?.WK_LVL ?? pin.WK_LVL,
        DEBOUNCE_SEL: obj?.DEBOUNCE_SEL ?? pin.DEBOUNCE_SEL,
        ISO: obj?.ISO ?? pin.ISO,
        DSOUT: obj?.DSOUT ?? pin.DSOUT,
        DS_PULLUD: obj?.DS_PULLUD ?? pin.DS_PULLUD,
        VGPIO_SEL: obj?.VGPIO_SEL ?? pin.VGPIO_SEL,
        drv_str: obj?.drv_str ?? pin.drv_str,

        // Object — from GPIO/MCU_GPIO wrapper instance or pin (others)
        pu_pd: obj?.pu_pd ?? obj?.pull,
        rx: obj?.rx,

        // Instance (3) — primary source for drive strength.
        // Standard path: DRV_STR/BUFF_TYPE/SLEW_RATE live on the pinmux wrapper
        // (inst[interfaceName+"_pinmux"]). inst.DRV_STR is a fallback for modules
        // that expose drive strength directly on the instance.
        inst_DRV_STR:   inst?.[interfaceName + "_pinmux"]?.DRV_STR   ?? inst?.DRV_STR,
        inst_BUFF_TYPE: inst?.[interfaceName + "_pinmux"]?.BUFF_TYPE  ?? inst?.BUFF_TYPE,
        inst_SLEW_RATE: inst?.[interfaceName + "_pinmux"]?.SLEW_RATE  ?? inst?.SLEW_RATE,

        // Fallback data
        deviceDataDefaults: getDeviceDataDefaults(pin),
        rstBits: parseResetValue(devicePin.attributes.resetValue),
        bufferType: devicePin.attributes.bufferType
    };
}

/**
 * Generates a C struct entry for a single pin's padconf register configuration.
 * Hardware reset values used as fallback for unconfigured bits.
 * Returns "" if pin mode cannot be resolved.
 *
 * Padconf register bit map:
 *   3:0   PIN_MODE(x)                     mux mode (device data, MII_G_RT override)
 *   5:4   PIN_RESERVED5_4(x)              VGPIO_SEL or hw reset
 *   6     PIN_RESERVED6                   hw reset only
 *   7     PIN_WAKEUP_TYPE                 WK_LVL != "Disabled"
 *   8     PIN_WAKEUP_LEVEL_POLARITY       WK_LVL: High=1, Low=0, Disabled=hw reset
 *   10:9  PIN_RESERVED10_9(x)             hw reset only
 *   13:11 PIN_INPUT_DEBOUNCE_PERIOD(x)    DEBOUNCE_SEL: Disabled=0, CFG1-7=1-7
 *   14    PIN_SCHMITT_TRIGGER_INPUT_ENABLE st_en or hw reset
 *   15    PIN_DS_FORCE_EN                 FORCE_DS_EN or hw reset
 *   16    PIN_PULL_DISABLE                pu_pd == "nopull"
 *   17    PIN_PULL_DIRECTION              pu_pd: pu=1, pd=0, nopull=hw reset
 *   18    PIN_INPUT_ENABLE                rx or hw reset
 *   20:19 PIN_DRIVE_STRENGTH(x)           inst.DRV_STR > pin.drv_str > hw reset
 *   21    PIN_OUTPUT_DISABLE              always 0 (output enabled for configured pins)
 *   22    PIN_ISOLATION_OVERRIDE          ISO: Overridden=1, Preserved=0, Bypassed=hw reset; undefined=hw reset
 *   23    PIN_ISOLATION_BYPASS            ISO: Bypassed=1, Preserved=0, Overridden=hw reset
 *   24    PIN_DS_OVERRIDE_CONTROL         DS_EN or hw reset
 *   25    PIN_DS_INPUT_ENABLE             DSOUT == "Disabled" (counterintuitive: Disabled=input path active)
 *   26    PIN_DS_VALUE                    DSOUT: Output1=1, Output0=0, Disabled=hw reset
 *   27    PIN_DS_PULL_ENABLE              DS_PULLUD == "Disabled" (counterintuitive: Disabled=pull active)
 *   28    PIN_DS_PULL_DIRECTION           DS_PULLUD: PullUp=1, PullDown=0, Disabled=hw reset
 *   29    PIN_WAKEUP_ENABLE               WKUP_EN or hw reset
 *   31    PIN_PADCONF_LOCK                always 0
 */
function getPinConfigCStruct(pin, interfaceName, inst)
{
    let mode = getPinMode(pin);
    if (mode === null) return "";

    /* Pins without a padconf register (DDR, power, CSI differential) have resetValue === null. Skip them. */
    let devicePin = system.deviceData.devicePins[pin.$solution.packagePinName];
    if (!devicePin || devicePin.attributes.resetValue === null) return "";

    let pinConfig = fetchPinConfigurables(pin, interfaceName, inst);

    // APPLY device data defaults FIRST (before calling helpers)
    if (pinConfig.pu_pd === undefined && pinConfig.rx === undefined && pinConfig.drv_str === undefined) {
        pinConfig.pu_pd = pinConfig.deviceDataDefaults.pu_pd;
        pinConfig.rx = pinConfig.deviceDataDefaults.rx;
        pinConfig.drv_str = pinConfig.deviceDataDefaults.drv_str;
    }

    // Multibit configurables
    let modeVal = parseInt(mode);
    let debounceVal = getDebounce(pinConfig, pinConfig.rstBits);
    let driveStrVal = getDriveStrength(pinConfig, pinConfig.rstBits);
    let vgpioVal = pinConfig.VGPIO_SEL ?? getRstField(pinConfig.rstBits, 5, 4);
    let res10_9Val = getRstField(pinConfig.rstBits, 10, 9);

    // Collect all 24 single-bit fields
    let options = [];
    let notOptions = [];

    addBit(options, notOptions, getRstBit(pinConfig.rstBits, 6), "PIN_RESERVED6");

    // WK_LVL → bits 7,8
    if (pinConfig.WK_LVL !== undefined) {
        addBit(options, notOptions, pinConfig.WK_LVL !== "Disabled", "PIN_WAKEUP_TYPE");
        if (pinConfig.WK_LVL === "High")
            addBit(options, notOptions, true, "PIN_WAKEUP_LEVEL_POLARITY");
        else if (pinConfig.WK_LVL === "Low")
            addBit(options, notOptions, false, "PIN_WAKEUP_LEVEL_POLARITY");
        else /* "Disabled" — wakeup inactive, polarity irrelevant */
            addBit(options, notOptions, getRstBit(pinConfig.rstBits, 8), "PIN_WAKEUP_LEVEL_POLARITY");
    } else {
        addBit(options, notOptions, getRstBit(pinConfig.rstBits, 7), "PIN_WAKEUP_TYPE");
        addBit(options, notOptions, getRstBit(pinConfig.rstBits, 8), "PIN_WAKEUP_LEVEL_POLARITY");
    }

    addBit(options, notOptions, pinConfig.st_en ?? getRstBit(pinConfig.rstBits, 14), "PIN_SCHMITT_TRIGGER_INPUT_ENABLE");
    addBit(options, notOptions, pinConfig.FORCE_DS_EN ?? getRstBit(pinConfig.rstBits, 15), "PIN_DS_FORCE_EN");

    // pu_pd → bits 16,17
    if (pinConfig.pu_pd !== undefined) {
        addBit(options, notOptions, pinConfig.pu_pd === "nopull", "PIN_PULL_DISABLE");
        if (pinConfig.pu_pd === "pu")
            addBit(options, notOptions, true, "PIN_PULL_DIRECTION");
        else if (pinConfig.pu_pd === "pd")
            addBit(options, notOptions, false, "PIN_PULL_DIRECTION");
        else /* "nopull" — pull disabled, direction irrelevant */
            addBit(options, notOptions, getRstBit(pinConfig.rstBits, 17), "PIN_PULL_DIRECTION");
    } else {
        addBit(options, notOptions, getRstBit(pinConfig.rstBits, 16), "PIN_PULL_DISABLE");
        addBit(options, notOptions, getRstBit(pinConfig.rstBits, 17), "PIN_PULL_DIRECTION");
    }

    addBit(options, notOptions, pinConfig.rx ?? getRstBit(pinConfig.rstBits, 18), "PIN_INPUT_ENABLE");
    addBit(options, notOptions, false, "PIN_OUTPUT_DISABLE");

    // ISO → bits 22,23
    if (pinConfig.ISO !== undefined) {
        if (pinConfig.ISO === "Overridden")
            addBit(options, notOptions, true, "PIN_ISOLATION_OVERRIDE");
        else if (pinConfig.ISO === "Preserved")
            addBit(options, notOptions, false, "PIN_ISOLATION_OVERRIDE");
        else /* "Bypassed" — override not active, use reset */
            addBit(options, notOptions, getRstBit(pinConfig.rstBits, 22), "PIN_ISOLATION_OVERRIDE");

        if (pinConfig.ISO === "Bypassed")
            addBit(options, notOptions, true, "PIN_ISOLATION_BYPASS");
        else if (pinConfig.ISO === "Preserved")
            addBit(options, notOptions, false, "PIN_ISOLATION_BYPASS");
        else /* "Overridden" — bypass not active, use reset */
            addBit(options, notOptions, getRstBit(pinConfig.rstBits, 23), "PIN_ISOLATION_BYPASS");
    } else {
        addBit(options, notOptions, getRstBit(pinConfig.rstBits, 22), "PIN_ISOLATION_OVERRIDE");
        addBit(options, notOptions, getRstBit(pinConfig.rstBits, 23), "PIN_ISOLATION_BYPASS");
    }

    addBit(options, notOptions, pinConfig.DS_EN ?? getRstBit(pinConfig.rstBits, 24), "PIN_DS_OVERRIDE_CONTROL");

    // DSOUT → bits 25,26 ("Disabled" means use DS input path; Output0/Output1 select DS output value)
    if (pinConfig.DSOUT !== undefined) {
        addBit(options, notOptions, pinConfig.DSOUT === "Disabled", "PIN_DS_INPUT_ENABLE");
        if (pinConfig.DSOUT === "Output1")
            addBit(options, notOptions, true, "PIN_DS_VALUE");
        else if (pinConfig.DSOUT === "Output0")
            addBit(options, notOptions, false, "PIN_DS_VALUE");
        else /* "Disabled" — output path inactive, value irrelevant */
            addBit(options, notOptions, getRstBit(pinConfig.rstBits, 26), "PIN_DS_VALUE");
    } else {
        addBit(options, notOptions, getRstBit(pinConfig.rstBits, 25), "PIN_DS_INPUT_ENABLE");
        addBit(options, notOptions, getRstBit(pinConfig.rstBits, 26), "PIN_DS_VALUE");
    }

    // DS_PULLUD → bits 27,28 ("Disabled" means pull path active; PullUp/PullDown select direction)
    if (pinConfig.DS_PULLUD !== undefined) {
        addBit(options, notOptions, pinConfig.DS_PULLUD === "Disabled", "PIN_DS_PULL_ENABLE");
        if (pinConfig.DS_PULLUD === "PullUp")
            addBit(options, notOptions, true, "PIN_DS_PULL_DIRECTION");
        else if (pinConfig.DS_PULLUD === "PullDown")
            addBit(options, notOptions, false, "PIN_DS_PULL_DIRECTION");
        else /* "Disabled" — pull inactive, direction irrelevant */
            addBit(options, notOptions, getRstBit(pinConfig.rstBits, 28), "PIN_DS_PULL_DIRECTION");
    } else {
        addBit(options, notOptions, getRstBit(pinConfig.rstBits, 27), "PIN_DS_PULL_ENABLE");
        addBit(options, notOptions, getRstBit(pinConfig.rstBits, 28), "PIN_DS_PULL_DIRECTION");
    }

    addBit(options, notOptions, pinConfig.WKUP_EN ?? getRstBit(pinConfig.rstBits, 29), "PIN_WAKEUP_ENABLE");
    addBit(options, notOptions, false, "PIN_PADCONF_LOCK");

    // Format output
    let multibitStr = `PIN_MODE(${modeVal})`
        + ` | PIN_INPUT_DEBOUNCE_PERIOD(${debounceVal})`
        + ` | PIN_DRIVE_STRENGTH(${driveStrVal})`
        + ` | PIN_RESERVED5_4(${vgpioVal})`
        + ` | PIN_RESERVED10_9(${res10_9Val})`;

    let optStr = options.join(" | ");
    let notStr = notOptions.join(" & ");

    let settings = multibitStr;
    if (optStr && notStr)
        settings += " | \\\n        ((" + optStr + ") & (" + notStr + "))";
    else if (optStr)
        settings += " | \\\n        (" + optStr + ")";
    else if (notStr)
        settings += " | \\\n        (" + notStr + ")";

    let pinConfigString =
    `/* ${pin.$solution.peripheralPinName} -> ${pin.$solution.devicePinName} (${pin.$solution.packagePinName}) */
    {
        PIN_${pin.$solution.devicePinName.toUpperCase()},
        ${settings}
    },`

    return pinConfigString;
}

exports = {
    getPinModeOverRide,
    getPinMode,
    getPinConfigCStruct,
    needsFastDriveStrengthFix,
    fetchPinConfigurables,
};
