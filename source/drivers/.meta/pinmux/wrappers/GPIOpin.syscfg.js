const orig = system.getScript("/ti/peripherals/GPIOpin");

/* Pads that have an ADC AINx mux option — usable as GPI analog inputs. */
const GPI_BALLS = new Set(
    Object.values(system.deviceData.devicePins)
        .filter(dp => dp.mux && dp.mux.muxSetting.some(
            ms => ms.peripheralPin && /^ADC\d+_AIN\d+$/.test(ms.peripheralPin.name)
        ))
        .map(dp => dp.name)
);

module.exports = {
    ...orig,
    config: [
        ...orig.config.filter(c => c.name !== "$name" && c.name !== "st_en"),
        {
            name: "st_en",
            displayName: "Schmitt Trigger",
            description: "Receiver Schmitt Trigger enable",
            default: true,
            readOnly: false,
        },
        {
            name: "adcGpiMode",
            default: false,
            nonSerializable: true,
            hidden: true,
        },
    ],
    pinmuxRequirements: (inst) => {
        let reqs = orig.pinmuxRequirements(inst);
        if (reqs?.[0]) {
            reqs[0].canShareWith = "/drivers/gpio/gpio";
            if (inst.adcGpiMode) {
                reqs[0].filter = (devicePin) => GPI_BALLS.has(devicePin.name);
            }
        }
        return reqs;
    },
};
