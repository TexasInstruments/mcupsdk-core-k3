/* Backwards-compat shim for GPIO pinmux assignments.
 *
 *   v0  (AM62x):       gpio1.GPIO.$assign = "GPIO1"; gpio1.GPIO.gpioPin.$assign = "MMC1_SDWP"
 *                      GPIO.$assign = bank name (not a pad); pad is on gpioPin.
 *   v0_1 (AM275x/Lx):  gpio1.GPIO.$assign = "MCASP1_AXR3"
 *                      GPIO.$assign = pad name directly (preferred path).
 *                      Old MCU_GPIO files may have pad on gpioPin.$assign instead.
 *   GPI  (AM275x):     gpio2.GPI.$assign = "GPI1_81" (bank, ignored); pad on gpioPin.
 *                      GPI interface removed in new SysConfig; migrates to GPIO_pinmux.
 *
 * gpioVersion ("v0" or "v0_1") is injected by the parent driver so migration
 * can branch cleanly without inspecting the content of $assign.
 *
 * Cannot use /drivers/pinmux/peripheral: pinOnly binding is named "GPIO"/"MCU_GPIO"
 * (not "peripheral") and has no sub-resources, causing standard migration to skip.
 */
exports = {
    config: [
        {
            name: "$assign",
            default: "",
            deprecated: true,
        },
        {
            name: "$suggestSolution",
            default: "",
            deprecated: true,
        },
        {
            name: "$assignAllowConflicts",
            default: "",
            deprecated: true,
        },
        {
            /* Injected by parent; identifies "GPIO" or "MCU_GPIO" for migration. */
            name: "interfaceName",
            default: "",
            nonSerializable: true,
            hidden: true,
        },
        {
            /* Injected by parent; "v0" or "v0_1". Controls pad extraction in migration:
             *   v0   — pad is on gpioPin.$assign / gpioPin.$suggestSolution
             *   v0_1 — pad is on GPIO.$assign (preferred) or gpioPin.$assign (old MCU_GPIO files) */
            name: "gpioVersion",
            default: "",
            nonSerializable: true,
            hidden: true,
        },
        {
            /* Injected by parent for ADC GPI (AM275x): interfaceName is "GPIO" but pad
             * is on gpioPin (like MCU_GPIO), not on inst.$assign (which holds the GPI
             * bank name). Suppresses v0_1 GPIO direct-pad branch in migration. */
            name: "isGPI",
            default: false,
            nonSerializable: true,
            hidden: true,
        },
    ],

    moduleInstances: (inst) => {
        if (!inst.interfaceName) return [];
        /* gpioPin child needed only when old files used gpioPin sub-resource:
         *   v0 (all interfaces): pad always on gpioPin.$assign
         *   v0_1 MCU_GPIO: old files used gpioPin.$assign (same layout as v0)
         * v0_1 GPIO: pad on GPIO.$assign directly — no gpioPin in old files. */
        if (inst.gpioVersion === "v0_1" && inst.interfaceName === "GPIO" && !inst.isGPI) return [];
        return [{ name: "gpioPin", moduleName: "/drivers/pinmux/wrappers/gpio_pin_shim",
                  args: { $name: inst.$name + "_gpioPin" } }];
    },

    migrateLegacyConfiguration: (inst) => {
        const iface = inst.interfaceName;
        if(!iface) return;

        /* Locate the sibling pinmux child owned by the same GPIO driver instance. */
        const pinmuxInst = inst.$ownedBy?.[iface + "_pinmux"];
        if (!pinmuxInst) return;
     
        /* v0_1 GPIO: pad on GPIO.$assign (= inst.$assign); no gpioPin sub-resource.
         * All others (v0, v0_1 MCU_GPIO): pad on gpioPin sub-resource. */
        const source = (inst.gpioVersion === "v0_1" && iface === "GPIO" && !inst.isGPI)
                            ? inst : inst.gpioPin;
        if (!source) return;

        if (source.drv_str === "fast") {
            try {
                pinmuxInst.BUFF_TYPE = "LVCMOS";
                pinmuxInst.DRV_STR  = "Fast";
            } catch (e) {}
        }

        if (source.$assign) {
            try { pinmuxInst[iface].$assign = source.$assign; } catch (e) {}
        }
        if (source.$suggestSolution) {
            /* GPI→GPIO: old file used $suggestSolution for the pin (peripheral was $assign-locked).
             * Solver ignores $suggestSolution on load (useSuggestedSolution=false); use $assign
             * to preserve the intended locked-pin behavior. All other cases: keep as $suggestSolution. */
            if (inst.isGPI)
                try { pinmuxInst[iface].$assign = source.$suggestSolution; } catch (e) {}
            else
                try { pinmuxInst[iface].$suggestSolution = source.$suggestSolution; } catch (e) {}
        }
        if (source.$assignAllowConflicts) {
            try { pinmuxInst[iface].$assign = source.$assignAllowConflicts; } catch (e) {}
        }

        /* pu_pd/rx: v0_1 GPIO stores them on the module instance (gConfig), not the
         * legacy shim. v0 and v0_1 MCU_GPIO store them on the gpioPin shim. */
        if (inst.gpioVersion === "v0_1" && iface === "GPIO" && !inst.isGPI) {
            const moduleInst = inst.$ownedBy;
            if (moduleInst?.pu_pd && moduleInst.pu_pd !== "nopull")
                try { pinmuxInst.pu_pd = moduleInst.pu_pd; } catch (e) {}
            if (moduleInst?.rx === true)
                try { pinmuxInst.rx = true; } catch (e) {}
        } else {
            if (source.pu_pd && source.pu_pd !== "")
                try { pinmuxInst.pu_pd = source.pu_pd; } catch (e) {}
            /* GPI: ADC analog inputs always require rx=true (input buffer enable).
             * Old files relied on GPI device data default (rx=true); the gpioPin shim
             * default is false (sentinel), so forward unconditionally for isGPI. */
            if (source.rx === true || inst.isGPI)
                try { pinmuxInst.rx = true; } catch (e) {}
        }

    },
};
