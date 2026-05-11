const Common = system.getScript("/ti/peripherals/Common");
const ifaceName = "CLOCKING";
exports = {
  displayName: ifaceName,
  maxInstances: system.deviceData.interfaces.MCASP
    ? system.deviceData.interfaces.MCASP.peripherals.length
    : system.deviceData.interfaces.CLOCKING.peripherals.length,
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
