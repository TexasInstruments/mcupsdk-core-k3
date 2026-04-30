// This implements the EPWM interface
//

// History:
//	x.xx  PaulM  WIP

// To do
//	Implement use case for pins
//	Requires "one of" code to select wither A or B PWM outputs, and TZ inputs
//	need a better name and description for use case "SOC and TZn"

const Common = system.getScript("/ti/peripherals/Common");
const ifaceName = "EPWM";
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
        {
          name: "onePwm",
          displayName: "Single PWM Output",
          //description: "PWM mode"
        },
        {
          name: "onePwmSync",
          displayName: "Single PWM Output with Sync",
          //description: "Capture mode"
        },
        {
          name: "socTzn",
          displayName: "SOC and TZn",
          //description: "Capture mode"
        },
        {
          name: "twoPwm",
          displayName: "Dual PWM Outputs",
          //description: "PWM mode"
        },
        {
          name: "twoPwmSync",
          displayName: "Dual PWM Outputs with Sync",
          //description: "Capture mode"
        },
      ],
      default: "twoPwmSync",
      description: "Select Peripheral use case to customize pin settings",
    },
  ],
  displayName: ifaceName,
  maxInstances: system.deviceData.interfaces.EPWM.peripherals.length,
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
