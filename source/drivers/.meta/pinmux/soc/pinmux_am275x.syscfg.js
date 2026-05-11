
let pinmuxCommon = system.getScript("/drivers/pinmux/soc/pinmux_common");

function getPinConfigurables(interfaceName, pinName)
{
    if (interfaceName === "GPIO" || interfaceName === "MCU_GPIO" || interfaceName == "GPI") {
        return _.cloneDeep(
            system.deviceData.interfaces[interfaceName]
                .interfacePins[interfaceName].pinMappings[pinName]
                .interfacePin.configurables
        );
    }
    return _.cloneDeep(
        system.deviceData.interfaces[interfaceName].interfacePins[pinName].configurables
    );
}

exports = {
    getPinModeOverRide: pinmuxCommon.getPinModeOverRide,
    getPinConfigurables,
    getPinConfigCStruct: pinmuxCommon.getPinConfigCStruct,
};
