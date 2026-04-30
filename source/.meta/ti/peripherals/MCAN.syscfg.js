// This implements the MCAN interface
//
// This will need use cases

// History:
//	x.xx  PaulM  WIP

// ToD0:
//	Add use case specific implementations
//  select which method should be used for RX only selection

const Common = system.getScript("/ti/peripherals/Common");
const ifaceName = "MCAN";
const mcanRxTXPins = ["RX", "TX"];
const mcanrxOnlyPins = ["TX"];

exports = {
  displayName: ifaceName,
  config: [
    {
      name: "useCase",
      displayName: "Use Case",
      options: [
        { name: "rxOnly", displayName: "RX Only" },
        { name: "rxTx", displayName: "TX and Rx" },
      ],
      default: "rxTx",
    },
    // Alternate option to implement use case
    {
      name: "rxOnly",
      displayName: "RX Only",
      description: "RX mode only uses the RX pin",
      default: false,
    },
  ],

  maxInstances: system.deviceData.interfaces.MCAN.peripherals.length,
  defaultInstanceName: "My" + ifaceName,
  config: Common.config(ifaceName),
  pinmuxRequirements: (inst) => Common.pinmuxRequirements(ifaceName, inst),
  validate: (inst, validation) => {
    function isValidCIdentifier() {
      return /^[A-Za-z_][A-Za-z0-9_]*$/.test(inst.$name);
    }
    if (!isValidCIdentifier()) {
      validation.logInfo("The name entered is not a valid C identifier.", inst, "$name");
    }
  },

  // the following needs debugged:

  //pinmuxRequirements: (inst) => {
  //	const mcanReqs = Common.pinmuxRequirements(ifaceName)[0];
  //
  //	if (inst.useCase === "rxOnly") {
  //		mcanReqs.resources = _.filter(mcanReqs.resources, (r) => _.includes(mcanRxOnlyPins, r.name));

  //		_.each(mcanTxOnlyPins, (pinName) => {
  //			const pinResource = _.find(mcanReqa.resources, (r) => r.name === pinName);

  //			_.pullAll(pinResource.config, [Common.defaultPullConfig, Common.RxActiveConfig]);
  //			pinResource.config.push({ ...Common.defaultPullConfig, default: "nopull", readOnly: false });
  //			pinResource.config.push({ ...Common.defaultRxActiveConfig, default: true, readOnly: true });
  //		});

  //	}

  //	return [mcanReqa];
  //},
};
