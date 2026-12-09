/* Thin wrapper around /ti/peripherals/MCU_GPIOpin that adds canShareWith so GPIO
 * instances on different driver module instances can share the same pad. */
const orig = system.getScript("/ti/peripherals/MCU_GPIOpin");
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
    ],
    pinmuxRequirements: (inst) => {
        let reqs = orig.pinmuxRequirements(inst);
        if (reqs?.[0]) reqs[0].canShareWith = "/drivers/gpio/gpio";
        return reqs;
    },
};
