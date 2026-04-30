const Common = system.getScript("/ti/peripherals/Common");
const ifaceName = "OSPI";
exports = {
  displayName: ifaceName,
  maxInstances: system.deviceData.interfaces.OSPI.peripherals.length,
  defaultInstanceName: "My" + ifaceName,
  config: Common.config(ifaceName),
  pinmuxRequirements: (inst) => Common.pinmuxRequirements(ifaceName, inst),
  validate: (inst, validation) => {
    let hasCSnSignalsEnabled = false;
    let ctr = 0;
    for (let key of Object.keys(inst.peripheral)) {
      if (key.indexOf("CSn") !== -1) {
        if (inst.peripheral[key].$used) {
          hasCSnSignalsEnabled = true;
          ctr += 1;
        }
      }
    }

    if (!hasCSnSignalsEnabled) {
      validation.logError("At least one CSn signal needs to be enabled.", inst, "useCases");
    }

    if (system.deviceData.device.indexOf("AM62L") !== -1) {
      if (ctr > 2) {
        validation.logError("Up to two enabled CSn signals allowed at a time.", inst, "useCases");
      }
    } else if (ctr > 1) {
      validation.logError("Only one enabled CSn signal allowed at a time.", inst, "useCases");
    }

    function isValidCIdentifier() {
      return /^[A-Za-z_][A-Za-z0-9_]*$/.test(inst.$name);
    }
    if (!isValidCIdentifier()) {
      validation.logInfo("The name entered is not a valid C identifier.", inst, "$name");
    }
  },
};
