/* Value the new pinmux pin generates for a configurable when the user sets nothing:
 * driver pinDefaults, then the selected use case's override, then the device-pin default.
 * Legacy pins are seeded with this, so "legacy value != seed" means "set by the old file". */
function effectiveDefault(inst, pin, cfgName) {
	return JSON.parse(inst.pinDefaults || "{}")[pin.name]?.[cfgName]
		?? system.getScript("/common").getUseCasePinDefault(inst.interfaceName, inst.useCases, pin.name, cfgName)
		?? pin.configurables?.find((c) => c.name === cfgName)?.default;
}

exports = {
	/* deprecated: absorbs old .syscfg values without writing them back.
	 * interfaceName: injected by parent; nonSerializable/hidden (not user-facing).*/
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
			name: "interfaceName",
			default: "",
			nonSerializable: true,
			hidden: true,
		},
		/* Copies of the args the parent driver gives its pinmux module, so legacy pins
		 * are seeded with the value the new pin will actually generate. */
		{
			name: "useCases",
			default: "",
			nonSerializable: true,
			hidden: true,
		},
		{
			name: "pinDefaults",
			default: "{}",
			nonSerializable: true,
			hidden: true,
		},
		{
			name: "interfaceTypeName",
			default: "",
			nonSerializable: true,
			hidden: true,
		},
	],

	moduleInstances: (inst) => {
		if (!inst.interfaceName) return [];

		/* Use interfaceTypeName for device-data lookup when the legacy child name
		 * (interfaceName) differs from the actual interface type, e.g. "RGMII1" vs "RGMII". */
		const ifaceType = inst.interfaceTypeName || inst.interfaceName;
		const interfaceData = system.deviceData.interfaces[ifaceType];
		if (!interfaceData) return [];

		let common = system.getScript("/common");
		/* All pins (not just use-case pins): old files may set any pin. */
		let pins = common.getInterfacePins(ifaceType);

		return pins.map(pin => {
			let args = { $name: inst.$name + "_" + pin.name };
			for (let cfgName of ["rx", "pu_pd"]) {
				let value = effectiveDefault(inst, pin, cfgName);
				if (value !== undefined) args[cfgName] = value;
			}
			return { name: pin.name, moduleName: "/drivers/pinmux/pin", args };
		});
	},

	migrateLegacyConfiguration: (inst) => {
		if (!inst.interfaceName) return;

		/* Nothing to forward if no legacy data was set. */
		if (!inst.$assign && !inst.$suggestSolution && !inst.$assignAllowConflicts) return;

		const ifaceType = inst.interfaceTypeName || inst.interfaceName;
		const interfaceData = system.deviceData.interfaces[ifaceType];
		if (!interfaceData) return;

		function getPeripheral() {
			return inst.$ownedBy[inst.interfaceName+"_pinmux"]?.peripheral;
		}

		if (!getPeripheral()) {
			return;
		}

		const pinmuxInst = inst.$ownedBy[inst.interfaceName+"_pinmux"];
		const pins = Object.values(system.deviceData.interfaces[ifaceType].interfacePins);

		/* Phase 1: BUFF_TYPE must be set before pin assignments — a filter change
		 * after $assign triggers re-solve and can reject assignments already made. */
		const needsDriveStrength = pins.some((pin) => {
			const oldPin = inst[pin.name];
			return oldPin && (pin.configurables || []).some((c) =>
				c.name === "drv_str" && !c.readOnly && oldPin[c.name] === "fast"
			);
		});

		if (needsDriveStrength) {
			try {
				pinmuxInst['PADCONF'] = "All";
				pinmuxInst['BUFF_TYPE'] = "LVCMOS";
				pinmuxInst['DRV_STR'] = "Fast";
			} catch (e) {
				console.warn(
					`[backwardsCompatible] Could not migrate drive strength ` +
					`for interface "${inst.interfaceName}": ${e.message}`
				);
			}
		}

		/* Phase 2: Forward peripheral-level assignments from old path to new path */
		if (inst.$assign) {
			getPeripheral().$assign = inst.$assign;
		}
		if (!inst.$assign && inst.$assignAllowConflicts) {
			/* Old pattern used $assignAllowConflicts as a combined peripheral-assignment
			 * + conflict-tolerance flag. Forward as a plain $assign; sharing is handled
			 * by canShareWith on the peripheral wrapper, not the userOverride path. */
			try {
				if (getPeripheral()) {
					getPeripheral().$assign = inst.$assignAllowConflicts;
				}
			} catch (e) {
				console.warn(
					`[backwardsCompatible] Could not migrate $assignAllowConflicts ` +
					`for interface "${inst.interfaceName}": ${e.message}`
				);
			}
		}
		if (inst.$suggestSolution) {
			try {
				getPeripheral().$suggestSolution = inst.$suggestSolution;
			} catch (e) {
				console.warn(
					`[backwardsCompatible] Could not migrate $suggestSolution ` +
					`for interface "${inst.interfaceName}": ${e.message}`
				);
			}
		}

		/* Phase 3: Forward pin assignments and configurables.
		 * drv_str skipped — promoted to DRV_STR in Phase 1 (newPin["drv_str"] == undefined).
		 * Read-only configurables caught by try/catch. */
		pins.forEach((pin) => {
			const oldPin = inst[pin.name];
			const newPin = getPeripheral()[pin.name];
			if (!oldPin || !newPin) {
				return;
			}

			/* Forward $used=false: old file explicitly excluded this pin; omitting it
			 * causes solver resource-conflict errors on pins that should be skipped. */
            try {
                if (!oldPin.$assign && !oldPin.$suggestSolution && !oldPin.$assignAllowConflicts && oldPin.$used !== false) {
                    return;
                }
                newPin.$used = (oldPin.$used === false) ? false : true;
            } catch (e) {
                /* $used may be read-only on some pin types — ignore */
            }

			if (oldPin.$assign) {
				newPin.$assign = oldPin.$assign;
			}
			if (!oldPin.$assign && oldPin.$assignAllowConflicts) {
				try {
					newPin.$assign = oldPin.$assignAllowConflicts;
				} catch (e) {
					console.warn(
						`[backwardsCompatible] Could not migrate $assignAllowConflicts ` +
						`for pin "${pin.name}" on interface "${inst.interfaceName}": ${e.message}`
					);
				}
			}
			if (oldPin.$suggestSolution) {
				try {
					newPin.$suggestSolution = oldPin.$suggestSolution;
				} catch (e) {
					console.warn(
						`[backwardsCompatible] Could not migrate $suggestSolution ` +
						`for pin "${pin.name}" on interface "${inst.interfaceName}": ${e.message}`
					);
				}
			}

			(pin.configurables || []).forEach((configurable) => {
				if (newPin[configurable.name] == undefined) {
					return;
				}

				const oldValue = oldPin[configurable.name];

				/* Skip if not explicitly set: undefined, empty string, or equal to the value
				 * the legacy pin was seeded with (= what the new pin generates anyway). */
				let seeded = effectiveDefault(inst, pin, configurable.name);
				if (seeded === undefined) seeded = configurable.default;
				if (oldValue === undefined || oldValue === '' || oldValue === seeded) {
					return;
				}

				try {
					newPin[configurable.name] = oldValue;
				} catch (exception) {
					console.warn(
						`[backwardsCompatible] Could not migrate "${configurable.name}" ` +
						`for pin "${pin.name}" on interface "${inst.interfaceName}": ${exception.message}`
					);
				}
			});
		});
	}
};
