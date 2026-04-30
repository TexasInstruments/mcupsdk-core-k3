// This implements the EQEP interface
//

// History:
//	x.xx  PaulM  WIP

// To do
//	Check if there is a need for use cases

const Common = system.getScript("/ti/peripherals/Common");
const ifaceName = "EQEP";
exports = {
  displayName: ifaceName,
  maxInstances: system.deviceData.interfaces.EQEP.peripherals.length,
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
