const wrapper = system.getScript("/drivers/pinmux/wrappers/peripheral_wrapper");
const base = wrapper.wrap("/ti/peripherals/MCU_SPI");

module.exports = {
    ...base,

    config: [
        ...base.config,
        {
            name: "csIndices",
            default: "[]",
            hidden: true,
        },
    ],

    pinmuxRequirements: (inst) => {
        let reqs = base.pinmuxRequirements(inst);
        if (!reqs || reqs.length === 0) return reqs;

        /* Keep only the CS pins specified in csIndices */
        let csIndices = JSON.parse(inst.csIndices);
        let keepCS = new Set(csIndices.map(i => "CS" + i));

        reqs[0].resources = reqs[0].resources.filter(req => {
            if (req.name.startsWith("CS")) return keepCS.has(req.name);
            return true;
        });

        /* Force kept CS pins as used — /ti/peripherals/ may mark them optional */
        for (let r of reqs[0].resources) {
            if (keepCS.has(r.name)) r.used = true;
        }

        return reqs;
    },
};
