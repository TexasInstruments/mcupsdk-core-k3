/*
 * Legacy CS pin absorber for MCSPI backwards compatibility.
 *
 * Old .syscfg files have: mcspiChannel[0].CSn.$suggestSolution = "SPI0_CS0"
 * This module absorbs that value and forwards it to the wrapper peripheral's
 * CS pin so the solver can use the old pad suggestion.
 */

/* Map a pad name to CS line (0-3) for the given SPI instance. Fast path: name encodes
 * CS directly ("SPI0_CS2"). Fallback: walk device pin mux table. Returns null on miss. */
function getCsLineFromPad(suggestion, instanceName) {
	/* Fast path: suggestion itself encodes the CS line (e.g. "SPI0_CS2") */
	let directMatch = suggestion.match(/_CS(\d)$/);
	if (directMatch) return parseInt(directMatch[1]);

	/* Full lookup: find device pin by designSignalName, or by ball name
	 * (suggestion may be "ball.<name>" instead of a signal name), walk mux table */
	let ballName = suggestion.startsWith("ball.") ? suggestion.slice(5) : null;
	let devicePin = Object.values(system.deviceData.devicePins)
		.find(p => p.designSignalName === suggestion || (ballName && p.name === ballName));
	if (!devicePin) return null;

	let muxSettings = devicePin.mux?.muxSetting;
	if (!muxSettings) return null;

	for (let i = 0; i < muxSettings.length; i++) {
		let ppName = muxSettings[i].peripheralPin?.name;
		if (!ppName || !ppName.startsWith(instanceName + "_")) continue;

		let csMatch = ppName.match(/CS(\d)$/);
		if (csMatch) return parseInt(csMatch[1]);
	}

	return null;
}

exports = {
	config: [
		{
			name: "$suggestSolution",
			default: "",
			deprecated: true,
		},
		{
			name: "$assign",
			default: "",
			deprecated: true,
		},
		/* Pin configurables — absorb old values if set */
		{
			name: "rx",
			default: "",
			deprecated: true,
		},
		{
			name: "pu_pd",
			default: "",
			deprecated: true,
		},
		{
			name: "drv_str",
			default: "",
			deprecated: true,
		},
	],

	migrateLegacyConfiguration: (inst) => {
		let suggestion = inst.$suggestSolution || inst.$assign;
		let useAssign = !inst.$suggestSolution && !!inst.$assign;
		if (!suggestion) return;

		/* Navigate: CSn → channel → MCSPI parent */
		let channel = inst.$ownedBy;
		if (!channel) return;
		let mcspiParent = channel.$ownedBy;
		if (!mcspiParent) return;

		/* Determine which channel index this is */
		let chArray = mcspiParent.mcspiChannel;
		if (!chArray) return;
		let chIndex = chArray.indexOf(channel);
		if (chIndex < 0) return;

		/* Determine interface name */
		let interfaceName = channel.interfaceName;
		if (!interfaceName) return;

		/* Get specific SPI instance name from parent (e.g., "SPI2", "MCU_SPI0").
		 * Could be $assign or $suggestSolution on the SPI/MCU_SPI peripheral. */
		let spiInst = mcspiParent[interfaceName];
		let instanceName = spiInst?.$assign || spiInst?.$suggestSolution;
		if (!instanceName) return;

		/* Handles SPI pads ("SPI0_CS2") and MCU pads where name doesn't encode CS line. */
		let csLine = getCsLineFromPad(suggestion, instanceName);
		if (csLine === null) return;

		/* Set the parent's CS line dropdown for this channel */
		try {
			mcspiParent["ch" + chIndex + "CsLine"] = String(csLine);
		} catch (e) { /* ignore if configurable doesn't exist */ }

		/* drv_str is promoted to wrapper instance level, matching peripheral.syscfg.js Phase 1 */
		if (inst.drv_str === "fast") {
			try {
				let pinmuxInst = mcspiParent[interfaceName + "_pinmux"];
				pinmuxInst['PADCONF'] = "All";
				pinmuxInst['BUFF_TYPE'] = "LVCMOS";
				pinmuxInst['DRV_STR'] = "Fast";
			} catch (e) { /* ignore if wrapper not ready */ }
		}

		/* Forward suggestion and pin configurables to the wrapper peripheral's CS pin */
		try {
			let peripheral = mcspiParent[interfaceName + "_pinmux"]?.peripheral;
			if (peripheral && peripheral["CS" + csLine]) {
				let csPin = peripheral["CS" + csLine];
				if (useAssign) {
					csPin.$assign = suggestion;
				} else {
					csPin.$suggestSolution = suggestion;
				}
				csPin.$used = true;
				/* Forward pin configurables if set */
				if (inst.rx !== "") {
					try { csPin.rx = inst.rx; } catch (e) { }
				}
				if (inst.pu_pd !== "") {
					try { csPin.pu_pd = inst.pu_pd; } catch (e) { }
				}
			}
		} catch (e) {
			/* Wrapper may not exist yet during initial load — ignore */
		}
	},
};
