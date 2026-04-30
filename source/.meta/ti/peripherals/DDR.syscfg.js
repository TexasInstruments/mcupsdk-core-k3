// This implements only limited signals from the CPSW.
// The interfaces such as RMII, RGMII, etc are implemented in their own modules
//
// One or more use cases are defined here, typically LPDDR4 and DDR4.
// Note: not all devices will support DDR4 and therefore the file will need to be adjusted appropriately
//
// ALL AM62A DDR pins are of buffer type "DDR"
// They do not support any padcfg register options.
// They are powered by VDDS_DDR, VDDS_DDR_C
// VDDS_DDR = VDDS_DDR_C and support 1.1v or 1.2v  (specified in device data)
//
// Uses the custom pinmuxRequirementsDDR
//
// History:
//  x.xx  PaulM  WIP

// to do:
//
//  Need to implement the use case pin name updates as done in current sysconfig pinmux

const Common = system.getScript("/ti/peripherals/Common");
const ifaceName = "DDRSS";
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
