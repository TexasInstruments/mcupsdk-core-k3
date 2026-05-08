/* Thin wrapper around /ti/peripherals/MCU_GPIOpin that adds canShareWith so GPIO
 * instances on different driver module instances can share the same pad. */
const orig = system.getScript("/ti/peripherals/MCU_GPIOpin");
module.exports = {
    ...orig,
    config: orig.config.filter(c => c.name !== "$name"),
    pinmuxRequirements: (inst) => {
        let reqs = orig.pinmuxRequirements(inst);
        if (reqs?.[0]) reqs[0].canShareWith = "/drivers/gpio/gpio";
        return reqs;
    },
};
