/*
 * Peripheral wrapper factory for pin control.
 *
 * Wraps any /ti/peripherals/<IFACE> module, preserving its full config
 * (useCases, PADCONF, BUFF_TYPE, DRV_STR, etc.) while adding pin filtering.
 *
 * Must be called at module load time via a thin shell file so that the
 * original's config is available when SysConfig builds the module definition:
 *
 *   // /drivers/pinmux/OSPI.syscfg.js
 *   const wrapper = system.getScript("/drivers/pinmux/peripheral_wrapper");
 *   module.exports = wrapper.wrap("/ti/peripherals/OSPI");
 *
 * The parent driver passes pin lists via moduleInstances args as
 * JSON-encoded strings (SysConfig configurables don't support array types):
 *
 *   args: {
 *       removedPins:    JSON.stringify(["CSn1", "CSn2", "CSn3"]),
 *       forcedUsedPins: JSON.stringify(["CSn0"]),
 *       shareTag:       "IFACE_shared",
 *       canSharePins:   JSON.stringify(["CSn0"]),
 *   }
 *
 * removedPins:    pins to strip from the solver entirely
 * forcedUsedPins: pins to force $used = true (overrides use-case "optional")
 * shareTag:       owned instances with the same tag may share one peripheral
 * canSharePins:   pins allowed to be claimed by more than one instance
 * pinDefaults:    per-pin configurable defaults, overriding device data, e.g.
 *                   JSON.stringify({ RWDS: { rx: true }, CMD: { pu_pd: "nopull" } })
 *                 Use only where device data is wrong for the driver.
 */

function wrap(originalModulePath) {
    const original = system.getScript(originalModulePath);

    return {
        ...original,

        config: [
            ...original.config.map(c => c.name === "useCases" ? { ...c, hidden: true } : c),
            {
                name: "removedPins",
                default: "[]",
                hidden: true,
            },
            {
                name: "forcedUsedPins",
                default: "[]",
                hidden: true,
            },
            {
                name: "shareTag",
                default: "",
                hidden: true,
            },
            {
                name: "canSharePins",
                default: "[]",
                hidden: true,
            },
            {
                name: "pinDefaults",
                default: "{}",
                hidden: true,
            },
        ],

        pinmuxRequirements: (inst) => {
            let reqs = original.pinmuxRequirements(inst);
            if (!reqs || reqs.length === 0) return reqs;

            let removed = JSON.parse(inst.removedPins);
            let forcedUsed = JSON.parse(inst.forcedUsedPins);
            let canShare = JSON.parse(inst.canSharePins);
            let pinDefaults = JSON.parse(inst.pinDefaults);

            if (removed.length > 0) {
                reqs[0].resources = reqs[0].resources.filter(
                    (r) => !removed.includes(r.name)
                );
            }

            for (let r of reqs[0].resources) {
                if (forcedUsed.includes(r.name)) {
                    r.used = true;
                }
                if (canShare.includes(r.name)) {
                    r.canShareWith = inst.shareTag;
                }
                for (let [cfgName, value] of Object.entries(pinDefaults[r.name] || {})) {
                    let c = (r.config || []).find((x) => x.name === cfgName);
                    if (c) {
                        c.default = value;
                    }
                }
            }

            if (inst.shareTag) {
                reqs[0].canShareWith = inst.shareTag;
            }

            return reqs;
        },
    };
}

exports = { wrap };
