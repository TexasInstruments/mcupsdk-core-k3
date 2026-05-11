
let common = system.getScript("/common");

/* SOC specific overrides for pinmux data */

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

function isV0_1GpioSoc()
{
    return ["am275x", "am62dx", "am62lx"].includes(common.getSocName());
}

function needsFastDriveStrengthFix()
{
    return ["am62x", "am62ax", "am62dx", "am62px"].includes(common.getSocName());
}

/**
 * Generates a C struct entry for a single pin's padconf register configuration.
 *
 * pu_pd and drv_str sourced from obj (pin or inst depending on interface).
 * rx always sourced from obj.
 * If all three remain undefined, falls back to SysConfig UI defaults from
 * deviceData.peripheralPins configurables.
 * Returns "" if pin mode cannot be resolved.
 */
function getPinConfigCStruct(pin, interfaceName, inst)
{
    let mode = getPinMode(pin);
    if (mode === null) return "";

    let pu_pd = undefined;
    let drv_str = undefined;

    /* Source for rx/pu_pd: module instance for v0_1 GPIO, pin otherwise */
    let obj;
    if( isV0_1GpioSoc()
     && (interfaceName === "GPIO" || interfaceName === "MCU_GPIO" || interfaceName === "GPI"))
    {
        obj = inst;
    }
    else
    {
        obj = pin;
    }

    if (obj.pu_pd !== undefined)
        pu_pd = obj.pu_pd;
    if (obj.pull !== undefined)
        pu_pd = obj.pull;
    if (pin.drv_str !== undefined)
        drv_str = pin.drv_str;

    let rx = obj.rx;

    /* if no values provided for pu_pd, rx and drv_str, use defaults as defined in deviceData */
    if (pu_pd === undefined && rx === undefined && drv_str === undefined)
    {
        let peripheralPinDefaultConfig = system.deviceData.peripheralPins[pin.$solution.peripheralPinName]?.interfacePin?.configurables;

        if (peripheralPinDefaultConfig)
        {
            const instanceLikeObj = _.reduce(peripheralPinDefaultConfig, (result, configurable) => {
                result[configurable.name] = configurable.default;
                return result;
            }, {});

            pu_pd = instanceLikeObj.pu_pd;
            rx = instanceLikeObj.rx;
            drv_str = instanceLikeObj.drv_str;
        }
    }

    let settings = "( ";
    settings += `PIN_MODE(${mode}) `;
    if (rx === true)
        settings += "| PIN_INPUT_ENABLE ";
    switch (pu_pd) {
        case "pu":
            settings += "| PIN_PULL_DIRECTION ";
            break;
        case "pd":
            break;
        case "nopull":
            settings += "| PIN_PULL_DISABLE ";
            break;
    }
    if (drv_str === "fast")
        settings += "| PIN_DRV_STR_FAST ";
    if (drv_str === "nom")
        settings += "| PIN_DRV_STR_NOMINAL ";
    settings += ")";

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
    isV0_1GpioSoc,
    needsFastDriveStrengthFix,
};
