// This implements the McASP interface
//
// This will need use cases

// History:
//	x.xx  PaulM  WIP

// ToDo:
//	Need to add use case dependent config - remove CLKR and FSR from menu of Synchronous is checked.
//	Need to add one of x AXR serializers.

const Common = system.getScript("/ti/peripherals/Common");
const ifaceName = "MCASP";
exports = {
  config: [
    //{
    //	name: "useCase",
    //	displayName: "Use Case",
    //	options: [
    //		{ name: "rxOnly", displayName: "RX Only" },
    //		{ name: "rxTx", displayName: "TX and Rx" }
    //	],
    //	default: "rxTx",
    //},
    // Alternate option to implement use case
    {
      name: "synchronous",
      displayName: "Synchronous",
      description: "Synchronous mode internally connects CLKX to CLKR and FSx to FSR",
      default: false,
    },
  ],

  displayName: ifaceName,
  maxInstances: system.deviceData.interfaces.MCASP.peripherals.length,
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
};
