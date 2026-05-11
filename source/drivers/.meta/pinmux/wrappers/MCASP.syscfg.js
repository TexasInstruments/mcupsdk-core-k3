/*
 * MCASP wrapper — adds canShareWith so the parent (clock pins) and each
 * serializer binding (AXR pins) can share one physical MCASP peripheral.
 */
const wrapper = system.getScript("/drivers/pinmux/wrappers/peripheral_wrapper");
const base    = wrapper.wrap("/ti/peripherals/MCASP");

module.exports = {
    ...base,

    pinmuxRequirements: (inst) => {
        let reqs = base.pinmuxRequirements(inst);
        if (reqs && reqs.length > 0) reqs[0].canShareWith = "MCASP_shared";
        return reqs;
    },
};
