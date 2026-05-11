
let pinmuxCommon = system.getScript("/drivers/pinmux/soc/pinmux_common");

function getPinConfigurables(interfaceName, pinName)
{
    return _.cloneDeep(
        system.deviceData.interfaces[interfaceName].interfacePins[pinName].configurables
    );
}

exports = {
    getPinModeOverRide: pinmuxCommon.getPinModeOverRide,
    getPinConfigurables,
    getPinConfigCStruct: pinmuxCommon.getPinConfigCStruct,
};
