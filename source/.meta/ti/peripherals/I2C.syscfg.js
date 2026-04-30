// This implements the I2C interface
//
// instance may use standard LVCMOS buffers ot the I2C_OD buffer
//
// No use case options

// History:
//	x.xx  PaulM  WIP

const Common = system.getScript("/ti/peripherals/Common");
const ifaceName = "I2C";
exports = {
  displayName: ifaceName,
  maxInstances: system.deviceData.interfaces.I2C.peripherals.length,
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
