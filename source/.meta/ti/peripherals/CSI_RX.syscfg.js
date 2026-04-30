// This implements the CSI_RX interface
//
// No use cases needed here

// History:
//  x.xx  PaulM  WIP

const Common = system.getScript("/ti/peripherals/Common");
const ifaceName = "CSI";
exports = {
  displayName: ifaceName,
  maxInstances: 1,
  maxInstances: system.deviceData.interfaces.CSI.peripherals.length,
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
