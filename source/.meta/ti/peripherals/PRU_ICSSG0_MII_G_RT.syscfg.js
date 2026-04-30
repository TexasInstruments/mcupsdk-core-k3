const Common = system.getScript("/ti/peripherals/Common");
const ifaceName = "PRU_ICSSG0_MII_G_RT";
exports = {
  displayName: ifaceName,
  maxInstances: system.deviceData.interfaces.PRU_ICSSG0_MII_G_RT.peripherals.length,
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
