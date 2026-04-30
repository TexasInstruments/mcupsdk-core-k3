// This implements the GPMC interface
//
// Experimenting using config options rather than use cases.
// However, need to have context based options
//
//

// History:
//	x.xx  PaulM  WIP

// To do
//	Implement use case for pins
//  add context based support for options

const Common = system.getScript("/ti/peripherals/Common");
const ifaceName = "GPMC";
exports = {
  config: [
    {
      name: "custom",
      displayName: "Custom Configuration",
      description: "Manually select the peripheral pin configuration",
      default: false,
    },

    // if custom is checked, then the remainder of the configs should be hidden -how

    {
      name: "memoryType",
      displayName: "Memory Type",
      default: "nand",
      options: [
        {
          name: "nand",
          displayName: "NAND",
          //description: "TBD"
        },
        {
          name: "nor",
          displayName: "NOR",
          //description: "TBD"
        },
      ],
    },

    {
      name: "dataSize",
      displayName: "Bus Size",
      default: "sixteen",
      options: [
        {
          name: "sixteen",
          displayName: "16-bits",
          //description: "TBD"
        },
        {
          name: "nor",
          displayName: "8-bits",
          //description: "TBD"
        },
      ],
    },

    {
      name: "sync",
      displayName: "Synchronus",
      description: "Enable synchronous operation",
      default: false,
    },
    {
      name: "multiplexed",
      displayName: "Multiplexed",
      description: "Multiplex address and data",
      default: false,
    },

    {
      name: "fclkAlwaysOn",
      displayName: "FCLK Runs Continuously",
      description: "FCLK continuously running ",
      default: false,
    },

    //{
    //	name: "cfgText",
    //	displayName: "Text",
    //	description: "Tooltip for Text",
    //  multiline: true,			// in case multiple lines are needed
    //	default: "Hello!"
    //},

    //{
    //	name: "useCase",
    //	displayName: "Use Case",
    //	options: [
    //		{
    //			name: "nand16b",
    //			displayName: "16-bit NAND",
    //			//description: "TBD"
    //		},
    //		{
    //			name: "nand8b",
    //			displayName: "8-bit NAND",
    //			//description: "TBD"
    //		},
    //		{
    //			name: "nor16bAsyncMulti",
    //			displayName: "Multiplexed 16b NOR type - Asynchronous",
    //			//description: "TBD"
    //		},
    //		{
    //			name: "nor16bSyncMulti",
    //			displayName: "Multiplexed 16b NOR type - Synchronous",
    //			//description: "TBD"
    //		},
    //		{
    //			name: "nor16bAsyncNonMulti",
    //			displayName: "Non Multiplexed 16b NOR type -Asynchronous",
    //			//description: "TBD"
    //		},
    //		{
    //			name: "nor16bSyncNonMulti",
    //			displayName: "Non Multiplexed 16b NOR type -Synchronous",
    //			//description: "TBD"
    //		},
    //		{
    //			name: "nor8bAsyncNonMulti",
    //			displayName: "Non Multiplexed 8b NOR type - Asynchronous",
    //			//description: "TBD"
    //		},
    //		{
    //			name: "nor8bSyncNonMulti",
    //			displayName: "Non Multiplexed 8b NOR type - Synchronous",
    //			//description: "TBD"
    //		},
    //		{
    //			name: "custom",
    //			displayName: "All pins of interface",
    //			//description: "TBD"
    //		},
    //	],
    //	default: "nand16b",
    //	description: "Select Peripheral use case to customize pin settings"
    //}
  ],

  displayName: ifaceName,
  maxInstances: system.deviceData.interfaces.GPMC.peripherals.length,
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
