/* Backwards-compat shim for per-pin resources (e.g. inst.UART.RXD.$assign in old files).
 * Stores values so old files load; peripheral.syscfg.js migrateLegacyConfiguration forwards
 * to the new /ti/peripherals/ path. */

exports = {
	displayName: "Pin (Backwards Compatible)",
	config: [
		{
			name: "$assign",
			default: "",
			nonSerializable: true,
			hidden: true,
		},
		{
			name: "$suggestSolution",
			default: "",
			nonSerializable: true,
			hidden: true,
		},
		{
			name: "$assignAllowConflicts",
			default: "",
			nonSerializable: true,
			hidden: true,
		},
		{
			name: "rx",
			displayName: "Input Enable",
			default: false,
			nonSerializable: true,
			hidden: true,
		},
		{
			name: "pu_pd",
			displayName: "Pull-up/Pull-down",
			default: "",
			nonSerializable: true,
			hidden: true,
		},
		{
			name: "drv_str",
			displayName: "Drive Strength",
			default: "",
			nonSerializable: true,
			hidden: true,
		},
		{
			name: "$used",
			default: true,
			nonSerializable: true,
			hidden: true,
		},
	],
};
