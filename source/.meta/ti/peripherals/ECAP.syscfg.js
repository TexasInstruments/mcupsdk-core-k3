// This implements the ECAP interface
//

// History:
//  x.xx  PaulM  WIP

// To do
//   Implement use case for pins

const Common = system.getScript("/ti/peripherals/Common");
const ifaceName = "ECAP";
exports = {
  config: [
    //{
    //	name: "cfgText",
    //	displayName: "Text",
    //	description: "Tooltip for Text",
    //  multiline: true,			// in case multiple lines are needed
    //	default: "Hello!"
    //},
    {
      name: "useCase",
      displayName: "Use Case",
      options: [
        { name: "pwm", displayName: "PWM", description: "PWM mode" },
        { name: "capture", displayName: "Capture", description: "Capture mode" },
      ],
      default: "capture",
      description: "Select Peripheral use case to customize pin settings",
    },
  ],

  displayName: ifaceName,
  maxInstances: system.deviceData.interfaces.ECAP.peripherals.length,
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
