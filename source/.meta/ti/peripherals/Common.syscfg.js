/*
 * SRART - New fields based on actual register so it's easier to match settings w/ Documentation
 * =====================================================================================
 */

function getBitfieldResetValue(registerReset, bitfieldName) {
  registerReset = registerReset.replace("0x", "");
  registerReset = parseInt(registerReset, 16).toString(2).padStart(32, "0");
  registerReset = registerReset.split("").reverse().join(""); // Reversing the string as bit 31 is originally on position 0 in th string

  let bitNameToBitPos = {
    // KEY: Bit name; VALUE: Bit position in padconf register
    VGPIO_SEL: "5-4",
    WK_LVL_EN: "7",
    WK_LVL_POL: "8",
    DEBOUNCE_SEL: "13-11",
    ST_EN: "14",
    FORCE_DS_EN: "15",
    PULLUDEN: "16",
    PULLTYPESEL: "17",
    RXACTIVE: "18",
    DRV_STR: "20-19",
    TX_DIS: "21",
    ISO_OVR: "22",
    ISO_BYP: "23",
    DS_EN: "24",
    DSOUT_DIS: "25",
    DSOUT_VAL: "26",
    DS_PULLUD_EN: "27",
    DS_PULLTYPE_SEL: "28",
    WKUP_EN: "29",
  };

  let getRstVal = function (bitName) {
    let bitPos = bitNameToBitPos[bitName];
    if (bitPos.includes("-")) {
      // Bit field
      let bitFldRstVal = registerReset.slice(parseInt(bitPos.split("-")[1]), parseInt(bitPos.split("-")[0]) + 1);
      bitFldRstVal = parseInt(bitFldRstVal.split("").reverse().join(""), 2); // Reversing back the reset value and converting to decimal
      return bitFldRstVal;
    } else {
      // Single bit
      return parseInt(registerReset[parseInt(bitPos)]);
    }
  };

  let bitNameToBitRst = {};
  _.each(bitNameToBitPos, (BitPos, bitName) => {
    // Getting the reset values for all bits
    let rstVal = getRstVal(bitName);
    bitNameToBitRst[bitName] = rstVal;
  });

  return bitNameToBitRst[bitfieldName];
}

function get_WKUP_EN(ifacePinName, ifaceName, inst) {
  //TBD- we cannot set reset values propertly since isnt is not yet availbale also when
  //changing muxmode dropdown the pinmuxRequirements is not getting called
  if (false) {
    //if (inst.peripheral !== undefined) {
    let tmpSolution = JSON.parse(JSON.stringify(inst.peripheral[ifacePinName]));
    let devicePinAttributes = getDevicePinAttributes(tmpSolution.$solution.packagePinName);
    console.log(devicePinAttributes);

    let reset =
      devicePinAttributes.resetValue !== null ? getBitfieldResetValue(devicePinAttributes.resetValue, "WKUP_EN") : 0;

    return {
      name: "WKUP_EN",
      displayName: "Wakeup Enable",
      description: "Wakeup enable",
      default: reset === 0 ? false : true,
    };
  } else {
    return {
      name: "WKUP_EN",
      displayName: "Wakeup Enable",
      description: "Wakeup enable",
      default: false,
    };
  }
}

function get_DS_PULLUD(ifacePinName, ifaceName, inst) {
  if (false) {
    //if (inst.peripheral !== undefined) {
    let tmpSolution = JSON.parse(JSON.stringify(inst.peripheral[ifacePinName]));
    let devicePinAttributes = getDevicePinAttributes(tmpSolution.$solution.packagePinName);

    let reset_DS_PULLUD_EN = 1;
    let reset_DS_PULLTYPE_SEL = 0;

    if (devicePinAttributes.resetValue !== null) {
      reset_DS_PULLUD_EN = getBitfieldResetValue(devicePinAttributes.resetValue, "DS_PULLUD_EN");
      reset_DS_PULLTYPE_SEL = getBitfieldResetValue(devicePinAttributes.resetValue, "DS_PULLTYPE_SEL");
    }

    let defaultString = "";

    if (reset_DS_PULLUD_EN === 1) {
      defaultString = "Disabled";
    } else {
      if (reset_DS_PULLTYPE_SEL === 0) {
        defaultString = "PullDown";
      } else {
        defaultString = "PullUp";
      }
    }

    return {
      name: "DS_PULLUD",
      displayName: "Deep Sleep Pull Up/Down",
      description: "Deep Sleep Pull Up/Down selection",
      default: defaultString,
      options: [
        {
          name: "Disabled",
          displayName: "Disabled",
          description: "Offmode Pull Up/Pull Down disabled",
        },
        {
          name: "PullDown",
          displayName: "Offmode Pull Down",
          description: "Offmode Pull Down selected",
        },
        {
          name: "PullUp",
          displayName: "Offmode Pull Up",
          description: "Offmode Pull Up selected",
        },
      ],
    };
  } else {
    return {
      name: "DS_PULLUD",
      displayName: "Deep Sleep Pull Up/Down",
      description: "Deep Sleep Pull Up/Down selection",
      default: "Disabled",
      options: [
        {
          name: "Disabled",
          displayName: "Disabled",
          description: "Offmode Pull Up/Pull Down disabled",
        },
        {
          name: "PullDown",
          displayName: "Offmode Pull Down",
          description: "Offmode Pull Down selected",
        },
        {
          name: "PullUp",
          displayName: "Offmode Pull Up",
          description: "Offmode Pull Up selected",
        },
      ],
    };
  }
}

function get_DSOUT(ifacePinName, ifaceName, inst) {
  if (false) {
    //if (inst.peripheral !== undefined) {
    let tmpSolution = JSON.parse(JSON.stringify(inst.peripheral[ifacePinName]));
    let devicePinAttributes = getDevicePinAttributes(tmpSolution.$solution.packagePinName);

    let reset_DSOUT_DIS = 1;
    let reset_DSOUT_VAL = 0;

    if (devicePinAttributes.resetValue !== null) {
      reset_DSOUT_DIS = getBitfieldResetValue(devicePinAttributes.resetValue, "DSOUT_DIS");
      reset_DSOUT_VAL = getBitfieldResetValue(devicePinAttributes.resetValue, "DSOUT_VAL");
    }

    let defaultString = "";

    if (reset_DSOUT_DIS === 1) {
      defaultString = "Disabled";
    } else {
      if (reset_DSOUT_VAL === 0) {
        defaultString = "Output0";
      } else {
        defaultString = "Output1";
      }
    }

    return {
      name: "DSOUT",
      displayName: "Deep Sleep Output",
      description: "Deep Sleep output value",
      default: defaultString,
      options: [
        {
          name: "Disabled",
          displayName: "Disabled",
          description: "Output value is disabled",
        },
        {
          name: "Output0",
          displayName: "Output 0",
          description: "Output value is 0",
        },
        {
          name: "Output1",
          displayName: "Output 1",
          description: "Output value is 1",
        },
      ],
    };
  } else {
    return {
      name: "DSOUT",
      displayName: "Deep Sleep Output",
      description: "Deep Sleep output value",
      default: "Disabled",
      options: [
        {
          name: "Disabled",
          displayName: "Disabled",
          description: "Output value is disabled",
        },
        {
          name: "Output0",
          displayName: "Output 0",
          description: "Output value is 0",
        },
        {
          name: "Output1",
          displayName: "Output 1",
          description: "Output value is 1",
        },
      ],
    };
  }
}

function get_DS_EN(ifacePinName, ifaceName, inst) {
  if (false) {
    //if (inst.peripheral !== undefined) {
    let tmpSolution = JSON.parse(JSON.stringify(inst.peripheral[ifacePinName]));
    let devicePinAttributes = getDevicePinAttributes(tmpSolution.$solution.packagePinName);

    let reset =
      devicePinAttributes.resetValue !== null ? getBitfieldResetValue(devicePinAttributes.resetValue, "DS_EN") : 0;

    return {
      name: "DS_EN",
      displayName: "Deep Sleep",
      description: "Deep Sleep override control",
      default: reset === 0 ? false : true,
    };
  } else {
    return {
      name: "DS_EN",
      displayName: "Deep Sleep",
      description: "Deep Sleep override control",
      default: false,
    };
  }
}

function get_ISO(ifacePinName, ifaceName, inst) {
  if (false) {
    //if (inst.peripheral !== undefined) {
    let tmpSolution = JSON.parse(JSON.stringify(inst.peripheral[ifacePinName]));
    let devicePinAttributes = getDevicePinAttributes(tmpSolution.$solution.packagePinName);

    let reset_ISO_OVR = 1;
    let reset_ISO_BYP = 0;

    if (devicePinAttributes.resetValue !== null) {
      reset_ISO_OVR = getBitfieldResetValue(devicePinAttributes.resetValue, "ISO_OVR");
      reset_ISO_BYP = getBitfieldResetValue(devicePinAttributes.resetValue, "ISO_BYP");
    }

    let defaultString = "";

    if (reset_ISO_OVR === 1) {
      defaultString = "Overridden";
    } else {
      if (reset_ISO_BYP === 0) {
        defaultString = "Preserved";
      } else {
        defaultString = "Bypassed";
      }
    }

    return {
      name: "ISO",
      displayName: "Isolation Bypass",
      description: "Isolation Bypass.",
      default: defaultString,
      options: [
        {
          name: "Preserved",
          displayName: "IO Isolation Preserved",
          description: "IO Isolation is preserved",
        },
        {
          name: "Bypassed",
          displayName: "IO Isolation Bypassed",
          description: "IO Isolation is bypassed",
        },
        {
          name: "Overridden",
          displayName: "IO Isolation Overridden",
          description: "IO Isolation is overridden",
        },
      ],
    };
  } else {
    return {
      name: "ISO",
      displayName: "Isolation Bypass",
      description: "Isolation Bypass.",
      default: "Preserved",
      options: [
        {
          name: "Preserved",
          displayName: "IO Isolation Preserved",
          description: "IO Isolation is preserved",
        },
        {
          name: "Bypassed",
          displayName: "IO Isolation Bypassed",
          description: "IO Isolation is bypassed",
        },
        {
          name: "Overridden",
          displayName: "IO Isolation Overridden",
          description: "IO Isolation is overridden",
        },
      ],
    };
  }
}

function get_DRV_STR_SEL_Menu(DRV_STR_SEL_ENABLED, ifacePinName, ifaceName, inst) {
  if (DRV_STR_SEL_ENABLED) {
    if (false) {
      //if (inst.peripheral !== undefined) {
      let tmpSolution = JSON.parse(JSON.stringify(inst.peripheral[ifacePinName]));
      let devicePinAttributes = getDevicePinAttributes(tmpSolution.$solution.packagePinName);

      let reset_DRV_STR = 0;

      if (devicePinAttributes.resetValue !== null) {
        reset_DRV_STR = getBitfieldResetValue(devicePinAttributes.resetValue, "DRV_STR");
      }

      let defaultString = "Nom";

      if (reset_DRV_STR === 0) {
        defaultString = "Nom";
      } else {
        defaultString = "Fast";
      }

      return {
        name: "DRV_STR_SEL",
        displayName: "Drive Strength",
        description:
          "Drive Strength Control. Selects the drive strength value for LVCMOS pins. (Does not apply to other pin types)",
        default: defaultString,
        options: [
          {
            name: "Nom",
            displayName: "Nom",
          },
          {
            name: "Fast",
            displayName: "Fast",
          },
        ],
      };
    } else {
      return {
        name: "DRV_STR_SEL",
        displayName: "Drive Strength",
        description:
          "Drive Strength Control. Selects the drive strength value for LVCMOS pins. (Does not apply to other pin types)",
        default: "Nom",
        options: [
          {
            name: "Nom",
            displayName: "Nom",
          },
          {
            name: "Fast",
            displayName: "Fast",
          },
        ],
      };
    }
  } else {
    return {
      name: "DRV_STR_SEL_DIS",
      displayName: "Drive Strength",
      description:
        "Drive Strength Control. Selects the drive strength value for LVCMOS pins. (Does not apply to other pin types)",
      default: "N/A",
      readOnly: true,
      options: [
        {
          name: "N/A",
          displayName: "N/A",
        },
      ],
    };
  }
}

function get_SLEW_RATE_Menu(DRV_STR_SEL_ENABLED, ifacePinName, ifaceName, inst) {
  if (DRV_STR_SEL_ENABLED) {
    if (false) {
      //if (inst.peripheral !== undefined) {
      let tmpSolution = JSON.parse(JSON.stringify(inst.peripheral[ifacePinName]));
      let devicePinAttributes = getDevicePinAttributes(tmpSolution.$solution.packagePinName);

      let reset_DRV_STR = 0;

      if (devicePinAttributes.resetValue !== null) {
        reset_DRV_STR = getBitfieldResetValue(devicePinAttributes.resetValue, "DRV_STR");
      }

      let defaultString = "Nom";

      if (reset_DRV_STR === 0) {
        defaultString = "Nom";
      } else {
        defaultString = "Fast";
      }

      return {
        name: "DRV_STR_SEL",
        displayName: "Drive Strength",
        description:
          "Drive Strength Control. Selects the drive strength value for LVCMOS pins. (Does not apply to other pin types)",
        default: defaultString,
        options: [
          {
            name: "Nom",
            displayName: "Nom",
          },
          {
            name: "Fast",
            displayName: "Fast",
          },
        ],
      };
    } else {
      return {
        name: "SLEW_RATE_SEL",
        displayName: "Slew Rate",
        description: "Selects output slew rate value. For 1P8-LVCMOS Buffer Type Only: Slew Control",
        default: "Fast",
        options: [
          {
            name: "Fast",
            displayName: "Fast",
          },
          {
            name: "Slow",
            displayName: "Slow",
          },
        ],
      };
    }
  } else {
    return {
      name: "SLEW_RATE_SEL_DIS",
      displayName: "Slew Rate",
      description: "Selects output slew rate value. For 1P8-LVCMOS Buffer Type Only: Slew Control",
      default: "N/A",
      readOnly: true,
      options: [
        {
          name: "N/A",
          displayName: "N/A",
        },
      ],
    };
  }
}

function getConfigurableDefaultValue(configurableName, configurables) {
  if (configurables === undefined) {
    return undefined;
  }

  for (let configurable of configurables) {
    if (configurable.name === configurableName) {
      return configurable.default;
    }
  }

  return undefined;
}

function get_rx(ifacePinName, ifaceName, inst) {
  if (false) {
    //if (inst.peripheral !== undefined) {
    let tmpSolution = JSON.parse(JSON.stringify(inst.peripheral[ifacePinName]));
    let devicePinAttributes = getDevicePinAttributes(tmpSolution.$solution.packagePinName);

    let reset =
      devicePinAttributes.resetValue !== null ? getBitfieldResetValue(devicePinAttributes.resetValue, "rx") : 0;

    return {
      name: "rx",
      displayName: "Rx",
      description: "Input enable for the Pad",
      default: reset === 0 ? false : true,
    };
  } else {
    let defaultValue = undefined;

    if (system.deviceData.interfaces[ifaceName].interfacePins[ifacePinName] !== undefined) {
      defaultValue = getConfigurableDefaultValue(
        "rx",
        system.deviceData.interfaces[ifaceName].interfacePins[ifacePinName].configurables
      );
    }

    return {
      name: "rx",
      displayName: "Rx",
      description: "Input enable for the Pad",
      default: defaultValue !== undefined ? defaultValue : false,
    };
  }
}

function getPullType(isOpenDrain, ifacePinName, ifaceName, inst) {
  let defaultValue = undefined;

  if (system.deviceData.interfaces[ifaceName].interfacePins[ifacePinName] !== undefined) {
    defaultValue = getConfigurableDefaultValue(
      "pu_pd",
      system.deviceData.interfaces[ifaceName].interfacePins[ifacePinName].configurables
    );
  }

  if (false) {
    //if (inst.peripheral !== undefined) {
    let tmpSolution = JSON.parse(JSON.stringify(inst.peripheral[ifacePinName]));
    let devicePinAttributes = getDevicePinAttributes(tmpSolution.$solution.packagePinName);

    let reset_PULLUDEN = 1;
    let reset_PULLTYPESEL = 0;

    if (devicePinAttributes.resetValue !== null) {
      reset_PULLUDEN = getBitfieldResetValue(devicePinAttributes.resetValue, "PULLUDEN");
      reset_PULLTYPESEL = getBitfieldResetValue(devicePinAttributes.resetValue, "PULLTYPESEL");
    }

    let defaultString = "";

    if (reset_PULLUDEN === 1) {
      defaultString = "Disabled";
    } else {
      if (reset_PULLTYPESEL === 0) {
        defaultString = "PullDown";
      } else {
        defaultString = "PullUp";
      }
    }

    return {
      name: "pu_pd",
      displayName: "Pull Up/Down",
      description: "Pad Pullup / Pulldown type selection",
      default: defaultString,
      readOnly: isOpenDrain,
      options: [
        {
          name: "nopull",
          displayName: "No Pull",
          description: "Pullup / Pulldown disabled",
        },
        {
          name: "pd",
          displayName: "Pull Down",
          description: "Pulldown selected",
        },
        {
          name: "pu",
          displayName: "Pull Up",
          description: "Pullup selected",
        },
      ],
    };
  } else {
    return {
      name: "pu_pd",
      displayName: "Pull Up/Down",
      description: "Pad Pullup / Pulldown type selection",
      default: defaultValue !== undefined ? defaultValue : "nopull",
      readOnly: isOpenDrain,
      options: [
        {
          name: "nopull",
          displayName: "No Pull",
          description: "Pullup / Pulldown disabled",
        },
        {
          name: "pd",
          displayName: "Pull Down",
          description: "Pulldown selected",
        },
        {
          name: "pu",
          displayName: "Pull Up",
          description: "Pullup selected",
        },
      ],
    };
  }
}

const st_en = {
  name: "st_en",
  displayName: "Schmitt Trigger",
  description: "Receiver Schmitt Trigger enable",
  default: true,
  readOnly: true,
};

function get_DEBOUNCE_SEL_Menu(DEBOUNCE_SEL_ENABLED) {
  if (DEBOUNCE_SEL_ENABLED) {
    return {
      name: "DEBOUNCE_SEL",
      displayName: "Debounce",
      description: "Selects the debouce period for the pad",
      default: "Disabled",
      options: [
        {
          name: "Disabled",
          displayName: "Disabled",
          description: "Debounce disabled",
        },
        {
          name: "CFG1",
          displayName: "CFG1",
          description: "Select debounce configuration defined by MCU_CTRL_MMR_DEBOUNCE_CFG1",
        },
        {
          name: "CFG2",
          displayName: "CFG2",
          description: "Select debounce configuration defined by MCU_CTRL_MMR_DEBOUNCE_CFG2",
        },
        {
          name: "CFG3",
          displayName: "CFG3",
          description: "Select debounce configuration defined by MCU_CTRL_MMR_DEBOUNCE_CFG3",
        },
        {
          name: "CFG4",
          displayName: "CFG4",
          description: "Select debounce configuration defined by MCU_CTRL_MMR_DEBOUNCE_CFG4",
        },
        {
          name: "CFG5",
          displayName: "CFG5",
          description: "Select debounce configuration defined by MCU_CTRL_MMR_DEBOUNCE_CFG5",
        },
        {
          name: "CFG6",
          displayName: "CFG6",
          description: "Select debounce configuration defined by MCU_CTRL_MMR_DEBOUNCE_CFG6",
        },
      ],
    };
  } else {
    return {
      name: "DEBOUNCE_SEL_DIS",
      displayName: "Debounce",
      description: "Selects the debouce period for the pad",
      readOnly: true,
      default: "N/A",
      options: [
        {
          name: "N/A",
          displayName: "N/A",
          description: "Debounce not available for this signal.",
        },
      ],
    };
  }
}

const WK_LVL = {
  name: "WK_LVL",
  displayName: "Wakeup Polarity",
  description: "Level Sensitive Wakeup Polarity. This bit is not relevant unless WK_LVL_EN is set to 1'b1.",
  default: "Disabled",
  options: [
    {
      name: "Disabled",
      displayName: "Disabled",
      description: "Disabled. Wakeup is triggered by change of the pin input value.",
    },
    {
      name: "Low",
      displayName: "Low",
      description: "Low. A low (0) value on the pin causes a wakeup",
    },
    {
      name: "High",
      displayName: "High",
      description: "High. A high (1) value on the pin causes a wakeup",
    },
  ],
};

const FORCE_DS_EN = {
  name: "FORCE_DS_EN",
  displayName: "Force Deep Sleep",
  description: "Enable pad Deep Sleep controls by overriding DMSC gating",
  default: false,
};

/*
 * END - New fields based on actual register so it's easier to match settings w/ Documentation
 * =====================================================================================
 */

function getBufferTypes(ifaceName) {
  let bufferTypeDict = {};
  for (let signal in system.deviceData.interfaces[ifaceName].interfacePins) {
    if (system.deviceData.interfaces[ifaceName].interfacePins[signal].pinMappings !== undefined) {
      for (let interfacePin of system.deviceData.interfaces[ifaceName].interfacePins[signal].pinMappings) {
        for (let pinMappingIndex in interfacePin.pinMappings) {
          let devicePin = interfacePin.pinMappings[pinMappingIndex];
          if (devicePin.attributes.bufferType !== null) {
            bufferTypeDict[devicePin.attributes.bufferType] = "";
          }
        }
      }
    }
  }

  let tmpArray = [{ name: "Any", displayName: "Any" }];

  for (let key in bufferTypeDict) {
    tmpArray.push({ name: key, displayName: key });
  }
  return tmpArray;
  //console.log(system.deviceData.interfaces[ifaceName].interfacePins);
}

function getPadConfSettingMenu(ifaceName) {
  let bufferType = {
    name: "BUFF_TYPE",
    displayName: "Buffer Type",
    description: "Specify which buffer type to solve for (buffer type dictates  drive strength support)",
    default: "Any",
    options: (inst) => {
      if (inst.peripheral !== undefined) {
        return getBufferTypes(inst.peripheral.$interface.name);
      }

      return [
        {
          name: "LVCMOS",
          displayName: "N/A",
        },
      ];
    },
    onChange: (inst) => {
      if (inst.BUFF_TYPE === "LVCMOS") {
        inst.$uiState["DRV_STR"].hidden = false;
        inst.$uiState["SLEW_RATE"].hidden = true;
      } else if (inst.BUFF_TYPE === "1P8_LVCMOS") {
        inst.$uiState["DRV_STR"].hidden = true;
        inst.$uiState["SLEW_RATE"].hidden = false;
      } else {
        inst.$uiState["DRV_STR"].hidden = true;
        inst.$uiState["SLEW_RATE"].hidden = true;
      }
    },
  };

  let anyPins = {
    name: "ANY_PINS",
    legacyNames: ["$numPins"],
    displayName: "Pinset Selection",
    description: "",
    default: -1,
    readOnly: false,
    options: (inst) => {
      if (inst.peripheral !== undefined) {
        let currentUseCase = getUseCases(inst.peripheral.$interface.name)[inst.useCases];

        if (currentUseCase.useCasePinSets.length > 0) {
          let tmpArray = _.map(currentUseCase.useCasePinSets[0].useCasePin, (value, index) => {
            //let pinSetName = value.name.split("_")[0];
            let pinSetName = value.name.replace(/\d+$/, "");

            let tmpString = index + 1 + " " + pinSetName;

            return {
              name: index + 1,
              displayName: "Any " + tmpString + " pins",
            };
          });
          return tmpArray;
        }
      }

      return [
        {
          name: -1,
          displayName: "N/A",
        },
      ];
    },
  };

  let direction = {
    name: "IODIRECTION",
    displayName: "Direction:",
    description: "Specify input, output, or input/outout direction since not all GPIO pins support input and output.",
    default: "IO",
    options: [
      {
        name: "IO",
        displayName: "Input and Output",
      },
      {
        name: "IOD",
        displayName: "Input and Output Open-drain",
      },
      {
        name: "I",
        displayName: "Input",
      },
      {
        name: "ID",
        displayName: "Input Open-drain",
      },
      {
        name: "O",
        displayName: "Output",
      },
      {
        name: "OD",
        displayName: "Output Open-drain",
      },
    ],
  };

  let sameRegister = {
    name: "SAME_REGISTER",
    displayName: "Same Register:",
    description: "Keeps solution within the same GPIO register; Allows faster switching of grouped signals.",
    default: false,
  };

  let driveStength = {
    name: "DRV_STR",
    displayName: "Drive Strength",
    description: "Enable pins with Drive Strength settings (For LVCMOS Buffer Type Only).",
    default: "Nominal",
    hidden: true,
    options: [
      {
        name: "Nominal",
        displayName: "Nominal",
      },
      {
        name: "Fast",
        displayName: "Fast",
      },
    ],
  };

  let slewRate = {
    name: "SLEW_RATE",
    displayName: "Slew Rate",
    description: "Enable pins with Slew Rate settings (For 1P8-LVCMOS Buffer Type Only).",
    default: "Fast",
    hidden: true,
    options: [
      {
        name: "Fast",
        displayName: "Fast",
      },
      {
        name: "Slow",
        displayName: "Slow",
      },
    ],
  };

  let padConfSettingsMenu = [
    {
      name: "PADCONF",
      displayName: "PADCONF Settings",
      description: "Enable/Disable additinal PADCONF register bitfield settings.",
      default: "Basic",
      options: [
        {
          name: "Basic",
          displayName: "Basic Settings",
        },
        {
          name: "All",
          displayName: "All Settings",
        },
      ],
    },
  ];

  function hasPinSets() {
    for (let useCaseName in system.deviceData.interfaces[ifaceName].useCases) {
      if (
        system.deviceData.interfaces[ifaceName].useCases[useCaseName].useCasePinSets !== undefined &&
        system.deviceData.interfaces[ifaceName].useCases[useCaseName].useCasePinSets.length > 0
      ) {
        return true;
      }
    }
    return false;
  }
  if (hasPinSets()) {
    padConfSettingsMenu.push(anyPins);
  }

  /**
   * Given an interface and an interface pin, return true if any of the device pins expose the given attribute
   */
  function muxableOptionsIncludeAttribute(interfaceName, interfacePinName, attribute) {
    //console.log(interfaceName, interfacePinName, attribute);
    return _.some(getMuxableDevicePins(interfaceName, interfacePinName), (devicePin) => {
      if (devicePin.attributes.resetValue !== null) {
        return attribute === devicePin.attributes.bufferType;
      } else {
        return false;
      }
    });
  }

  /**
   * Given an interface and an interface pin, return the list of device pins that can could be assigned to it.
   */
  function getMuxableDevicePins(interfaceName, interfacePinName) {
    return _.flatMap(
      system.deviceData.interfaces[interfaceName].interfacePins[interfacePinName].pinMappings,
      (peripheralPinMapping) => {
        return peripheralPinMapping.pinMappings;
      }
    );
  }

  function hasMuxableOptions(type) {
    let result = false;

    _.each(system.deviceData.interfaces[ifaceName].interfacePins, (interfacePin) => {
      if (muxableOptionsIncludeAttribute(ifaceName, interfacePin.name, type)) {
        result = true;
      }
    });

    return result;
  }

  let hasLVCMOSpins = hasMuxableOptions("LVCMOS");
  let has1P8_LVCMOSpins = hasMuxableOptions("1P8_LVCMOS");

  if (hasLVCMOSpins || has1P8_LVCMOSpins) {
    //patch for System interface which acts as a Misc bucket where all kinds of singals are stuffed there, and this
    // buffertype settings cannot accomodate the mixed buffer type pads
    if (ifaceName.indexOf("SYSTEM") === -1) {
      padConfSettingsMenu.push(bufferType);
      padConfSettingsMenu.push(driveStength);
      padConfSettingsMenu.push(slewRate);
    }
  }

  return padConfSettingsMenu;
}

function getUseCases(ifaceName) {
  let tmpUseCases = {};
  let useCases = system.deviceData.interfaces[ifaceName].useCases;
  // sort by key to get the default (indexed via index _0 in the name) useCase
  // this will give us the default use case with ID suffixed _0
  useCases = _.pick(useCases, _.keys(useCases).sort());

  _.forOwn(useCases, (value, key) => {
    tmpUseCases[key] = value;
  });

  return tmpUseCases;
}

function getUseCaseMenuArray(useCases) {
  let tmpArray = [];

  _.forOwn(useCases, (value, key) => {
    tmpArray.push({
      name: key,
      displayName: value.description,
      description: value.description,
    });
  });

  // so sort by Description strings, this is how it was done in the old tool,
  // so visually the menu items are sorted by string, but the actual backend is sorted by keys
  // TBD sort the array, this function is actually for objects
  // tmpArray = _.fromPairs(_.sortBy(_.toPairs(tmpArray), ([, value]) => value.description));

  return tmpArray;
}

function getHeaderMenus(config, ifaceName) {
  let tmpConfig = [...config];

  let useCases = getUseCases(ifaceName);

  tmpConfig.push({
    name: "useCases",
    displayName: "Use Case ",
    description: "Select an use case to configure pins based on predefined settings.",
    default: _.keys(useCases)[0],
    legacyNames: ["$useCase"],
    options: getUseCaseMenuArray(useCases),
  });

  // Overriding the name of the peripheral to not check whether the name is a valid C identifier
  tmpConfig.push({ name: "$name", isCIdentifier: false });

  return tmpConfig;
}

function getPeripheralPinAttributes(ifacePinName, ifaceName) {
  for (let peripheral in system.deviceData.peripherals) {
    if (system.deviceData.peripherals[peripheral].interfaces[ifaceName] !== undefined) {
      for (let peripheralPinName in system.deviceData.peripherals[peripheral].peripheralPins) {
        //some pins do not match the instance prefix convention
        if (system.deviceData.peripherals[peripheral].name + "_" + ifacePinName === peripheralPinName) {
          return system.deviceData.peripherals[peripheral].peripheralPins[peripheralPinName].attributes;
        }
        //for pins with INSTANCEXXX_PINNAME do this
        else if (peripheralPinName.indexOf(ifacePinName) !== -1) {
          return system.deviceData.peripherals[peripheral].peripheralPins[peripheralPinName].attributes;
        }
      }
    }
  }

  return {};
}

function getDevicePinAttributes(packagePinName) {
  return system.deviceData.devicePins[packagePinName].attributes;
}

function get_IO_DIRECTION(ioDirection) {
  return {
    name: "IODIR",
    displayName: "Pin Type",
    description: "PIN TYPE: Signal direction and type (see device Datasheet)",
    default: ioDirection !== undefined && ioDirection != null ? ioDirection : "NaN",
    readOnly: true,
    options: [
      {
        name: "I",
        displayName: "I",
        description: "Input",
      },
      {
        name: "O",
        displayName: "O",
        description: "Output",
      },
      {
        name: "OD",
        displayName: "OD",
        description: "Output, with open-drain output function",
      },
      {
        name: "IO",
        displayName: "IO",
        description: "Input, Output, or simultaneously Input and Output",
      },
      {
        name: "IOD",
        displayName: "IOD",
        description: "Input, Output, or simultaneously Input and Output with open-drain output function",
      },
      {
        name: "IOZ",
        displayName: "IOZ",
        description: "Input, Output, or simultaneously Input and Output with three-state output function",
      },
      {
        name: "OZ",
        displayName: "OZ",
        description: "Output with three-state output function",
      },
      {
        name: "A",
        displayName: "A",
        description: "Analog",
      },
      {
        name: "PWR",
        displayName: "PWR",
        description: "Power",
      },
      {
        name: "GND",
        displayName: "GND",
        description: "Ground",
      },
      {
        name: "CAP",
        displayName: "CAP",
        description: "LDO Capacitor",
      },
      {
        name: "NaN",
        displayName: "NaN",
        description: "Error, cannot find IO direction for this signal",
      },
    ],
  };
}

function get_DEBOUNCE(ifacePinName, ifaceName, inst) {
  let peripheralPinAttributes = getPeripheralPinAttributes(ifacePinName, ifaceName);

  //to be fixed for gpio when we get the menus working
  if (ifaceName === "GPIO") {
    return get_DEBOUNCE_SEL_Menu(false);
  }

  if (inst.peripheral === undefined || inst.peripheral[ifacePinName] === undefined) {
    return get_DEBOUNCE_SEL_Menu(false);
  }

  let tmpSolution = JSON.parse(JSON.stringify(inst.peripheral[ifacePinName]));

  if (
    peripheralPinAttributes.debounce === undefined ||
    peripheralPinAttributes.debounce === null ||
    tmpSolution.$used === false
  ) {
    return get_DEBOUNCE_SEL_Menu(false);
  }
  return get_DEBOUNCE_SEL_Menu(true);
}

function get_DRV_STR(ifacePinName, ifaceName, inst) {
  //if signal has no assigned pin, return disabled menu
  if (inst.peripheral === undefined || inst.peripheral[ifacePinName] === undefined) {
    return get_DRV_STR_SEL_Menu(false, ifacePinName, ifaceName, inst);
  }

  let tmpSolution = JSON.parse(JSON.stringify(inst.peripheral[ifacePinName]));

  if (tmpSolution.$used === false) {
    return get_DRV_STR_SEL_Menu(false, ifacePinName, ifaceName, inst);
  }

  if (tmpSolution.$solution.devicePinName === null) {
    return get_DRV_STR_SEL_Menu(false, ifacePinName, ifaceName, inst);
  }

  //console.log(JSON.stringify(inst.peripheral[ifacePinName], undefined, 4));
  let devicePinAttributes = getDevicePinAttributes(tmpSolution.$solution.packagePinName);

  if (
    devicePinAttributes.bufferType.toUpperCase() !== "LVCMOS" &&
    devicePinAttributes.bufferType.toUpperCase() !== "1P8_LVCMOS"
  ) {
    return get_DRV_STR_SEL_Menu(false, ifacePinName, ifaceName, inst);
  }

  if (devicePinAttributes.bufferType.toUpperCase() === "LVCMOS") {
    return get_DRV_STR_SEL_Menu(true, ifacePinName, ifaceName, inst);
  } else if (devicePinAttributes.bufferType.toUpperCase() === "1P8_LVCMOS") {
    return get_SLEW_RATE_Menu(true, ifacePinName, ifaceName, inst);
  }
}

//GPMC and McASP TBD check here
let bufferTypeFilterExceptions = {
  ADC: {
    LVCMOS: {
      AIN0: true,
      AIN1: true,
      AIN2: true,
      AIN3: true,
      AIN4: true,
      AIN5: true,
      AIN6: true,
      AIN7: true,
    },
    "1P8_LVCMOS": {
      AIN0: true,
      AIN1: true,
      AIN2: true,
      AIN3: true,
      AIN4: true,
      AIN5: true,
      AIN6: true,
      AIN7: true,
    },
    N16FFC_ADC12BFC_4CH: {
      EXT_TRIGGER0: true,
      EXT_TRIGGER1: true,
      EXT_TRIGGER2: true,
      EXT_TRIGGER3: true,
    },
  },
  MMC1: {
    SDIO: {
      SDCD: true,
      SDWP: true,
    },
    LVCMOS: {
      CLK: true,
      CMD: true,
      DAT0: true,
      DAT1: true,
      DAT2: true,
      DAT3: true,
      DAT4: true,
      DAT5: true,
      DAT6: true,
      DAT7: true,
    },
  },
  MMC2: {
    SDIO: {
      SDCD: true,
      SDWP: true,
    },
    LVCMOS: {
      CLK: true,
      CMD: true,
      DAT0: true,
      DAT1: true,
      DAT2: true,
      DAT3: true,
      DAT4: true,
      DAT5: true,
      DAT6: true,
      DAT7: true,
    },
  },
  USB: {
    USB2PHY: {
      DRVVBUS: true,
      REXT: true,
      SSRX0N: true,
      SSRX0P: true,
      SSTX0N: true,
      SSTX0P: true,
    },
    LVCMOS: {
      DM: true,
      DP: true,
      RCALIB: true,
      VBUS: true,
      ID: true,
      REXT: true,
      SSRX0N: true,
      SSRX0P: true,
      SSTX0N: true,
      SSTX0P: true,
    },
    "TORRENT-PHY": {
      DM: true,
      DP: true,
      DRVVBUS: true,
      ID: true,
      RCALIB: true,
      SSRX0N: true,
      SSRX0P: true,
      SSTX0N: true,
      SSTX0P: true,
      VBUS: true,
    },
  },
  CPSW3G: {
    SDIO: {
      RFT_CLK: true,
    },
  },
  PCIE: {
    "TORRENT-PHY": {
      CLKREQn: true,
      RXN0: true,
      RXP0: true,
      TXN0: true,
      TXP0: true,
    },
    LVCMOS: {
      REFCLKN: true,
      REFCLKP: true,
      REXT: true,
      RXN0: true,
      RXP0: true,
      TXN0: true,
      TXP09: true,
    },
  },
  CLOCKING: {
    N16FFC_HFXOSC: {
      AUDIO_EXT_REFCLK0: true,
      AUDIO_EXT_REFCLK1: true,
      AUDIO_EXT_REFCLK2: true,
      CLKOUT0: true,
      EXT_REFCLK1: true,
      MCU_EXT_REFCLK0: true,
      MCU_OBSCLK0: true,
      MCU_SYSCLKOUT0: true,
      OBSCLK0: true,
      OBSCLK1: true,
      SYSCLKOUT0: true,
      WKUP_CLKOUT0: true,
      WKUP_LFOSC0_XI: true,
      WKUP_LFOSC0_XO: true,
    },
    N16FFC_LFXOSC: {
      AUDIO_EXT_REFCLK0: true,
      AUDIO_EXT_REFCLK1: true,
      AUDIO_EXT_REFCLK2: true,
      CLKOUT0: true,
      EXT_REFCLK1: true,
      MCU_EXT_REFCLK0: true,
      MCU_OBSCLK0: true,
      MCU_OSC0_XI: true,
      MCU_OSC0_XO: true,
      MCU_SYSCLKOUT0: true,
      OBSCLK0: true,
      OBSCLK1: true,
      OSC1_XI: true,
      OSC1_XO: true,
      SYSCLKOUT0: true,
      WKUP_CLKOUT0: true,
    },
    LVCMOS: {
      MCU_OSC0_XI: true,
      MCU_OSC0_XO: true,
      MCU_SYSCLKOUT0: true,
      OSC1_XI: true,
      OSC1_XO: true,
      SYSCLKOUT0: true,
      WKUP_LFOSC0_XI: true,
      WKUP_LFOSC0_XO: true,
    },
  },
};

function getPinsWithNoPadConfRegisters() {
  var pinsNoPadconfRegs = {};
  _.each(system.deviceData.devicePins, (devicePin) => {
    let pinName = devicePin.designSignalName;
    pinName = pinName.toUpperCase();
    let controlRegisterOffset = devicePin.controlRegisterOffset;
    if (controlRegisterOffset == "NOT FOUND") {
      let signalName = "NOT_FOUND";
      let ifaceName = "NOT_FOUND";
      let perName = "NOT_FOUND";
      let ballName = devicePin.ball;
      if (devicePin.mux !== undefined) {
        let periphPin = devicePin.mux.muxSetting["0"].peripheralPin;
        signalName = periphPin.name;
        _.each(system.deviceData.peripheralPins, (peripheralPin) => {
          // Looking up the interface name associated with the signalName
          if (peripheralPin.name === signalName) {
            let interfacePinId = peripheralPin.interfacePin.id;
            _.each(system.deviceData.interfaces, (iface) => {
              _.each(iface.interfacePins, (ifacePin) => {
                if (ifacePin.id === interfacePinId) {
                  ifaceName = iface.name; // Getting the interface associated with the signalName
                  return false; // Exit the loop
                }
              });
            });
            return false; // Exit the loop
          }
        });
        perName = periphPin.peripheralName;
      }
      if (ifaceName !== "NOT_FOUND") {
        signalName = signalName.toUpperCase();
        let pinData = {
          signalName: signalName,
          ballName: ballName,
          pinName: pinName,
        };
        pinsNoPadconfRegs[ifaceName] = pinsNoPadconfRegs[ifaceName] || {};
        pinsNoPadconfRegs[ifaceName][perName] = pinsNoPadconfRegs[ifaceName][perName] || [];
        pinsNoPadconfRegs[ifaceName][perName].push(pinData);
      }
    }
  });

  return pinsNoPadconfRegs;
}

function ifacePinHasPadconf(ifaceName, ifacePinName, listOfPinsWithNoPadconf) {
  if (listOfPinsWithNoPadconf[ifaceName] !== undefined) {
    for (let instance in listOfPinsWithNoPadconf[ifaceName]) {
      for (let signal of listOfPinsWithNoPadconf[ifaceName][instance]) {
        if (signal.signalName.toUpperCase().indexOf(ifacePinName.toUpperCase()) !== -1) {
          return false;
        }
      }
    }
  }

  return true;
}

function ifacePinHasPinMapping(ifacePin) {
  if (ifacePin.pinMappings !== undefined) {
    for (let pinMapping of ifacePin.pinMappings) {
      if (pinMapping.pinMappings.length > 0) {
        return true;
      }
    }
  }

  return false;
}

function ifacePinHasPinMappingSecondary(ifacePinName, ifaceName) {
  let tmpIfacePin = system.deviceData.interfaces[ifaceName].interfacePins[ifacePinName];

  if (tmpIfacePin.pinMappings !== undefined) {
    for (let pinMapping of tmpIfacePin.pinMappings) {
      if (pinMapping.pinMappings.length > 0) {
        return true;
      }
    }
  }

  return false;
}

function getUseCaseSignalsAlternateNames(currentUseCaseSignals) {
  let useCaseSignalsWithAlternateNames = {};
  for (let currentUseCaseSignalName in currentUseCaseSignals) {
    useCaseSignalsWithAlternateNames[currentUseCaseSignals[currentUseCaseSignalName].interfacePin.name] =
      currentUseCaseSignals[currentUseCaseSignalName];
  }

  return useCaseSignalsWithAlternateNames;
}

exports = {
  //////////////////////////////////////////////////////////////////////////////////////////
  // DDR specific pinmux requirements
  //
  // Must support
  //  - use cases LPDDR4 and DDR4. DDR4 not supported on all devices
  //  - must have option for multiple voltages
  //
  config: (ifaceName) => {
    return getHeaderMenus(getPadConfSettingMenu(ifaceName), ifaceName);
  },

  //////////////////////////////////////////////////////////////////////////////////////////
  // generic pinmux requirements
  pinmuxRequirements: (ifaceName, inst, pinOptsMap = { ".*": {} }) => {
    let listOfPinsWithNoPadconf = getPinsWithNoPadConfRegisters();

    // We now have requirements from Common and we can read inst.useCases
    let currentUseCase = getUseCases(ifaceName)[inst.useCases];
    let currentUseCaseSignals = currentUseCase.useCasePins;
    let currentUseCaseSignalsAlternateNames = getUseCaseSignalsAlternateNames(currentUseCaseSignals);

    let numberOfPinsAsked = inst.ANY_PINS !== undefined ? inst.ANY_PINS : "";
    //Limitation for just one pinsSet currently per useCase, which should be fine overall
    let currentUseCasePinSetSignals =
      currentUseCase.useCasePinSets[0] !== undefined ? currentUseCase.useCasePinSets[0].useCasePins : {};

    let currentUseCasePinSetSignalsAlternateNames = getUseCaseSignalsAlternateNames(currentUseCasePinSetSignals);

    const resources = _.chain(system.deviceData.interfaces[ifaceName].interfacePins)
      .map((ifacePin) => {
        const pinOpts = _.find(pinOptsMap, (_opts, pinName) => new RegExp(pinName).test(ifacePin.name));
        if (pinOpts) {
          return [ifacePin, pinOpts];
        }
      })
      .compact()
      .map(([ifacePin, pinOpts]) => {
        let peripheralPinAttributes = getPeripheralPinAttributes(ifacePin.name, ifaceName);

        //Do not return pin if it's in PinSet and We have "Pinset Selection" menu, we'll add those pins later based on the number asked from the PinsetMenu
        if (
          inst.ANY_PINS !== undefined &&
          Object.keys(currentUseCasePinSetSignals).length > 0 &&
          numberOfPinsAsked > 0 &&
          ifacePin.name in currentUseCasePinSetSignals
        ) {
          //skip adding this pin here, will add it later
          return {};
        }

        //Do not return signal altogether if there is no ball mapping in this device or package
        if (!ifacePinHasPinMapping(ifacePin)) {
          return {};
        }

        let legacyNamesArray = currentUseCaseSignalsAlternateNames[ifacePin.name]
          ? currentUseCaseSignalsAlternateNames[ifacePin.name].name !== ifacePin.name
            ? ["" + currentUseCaseSignalsAlternateNames[ifacePin.name].name]
            : []
          : [];

        return {
          name: ifacePin.name,
          displayName: currentUseCaseSignalsAlternateNames[ifacePin.name]
            ? currentUseCaseSignalsAlternateNames[ifacePin.name].name
            : ifacePin.name,
          legacyNames: legacyNamesArray,
          used: true,
          filter: (devicePin) => {
            if (inst.BUFF_TYPE !== undefined) {
              if (inst.BUFF_TYPE === "Any") {
                return true;
              } else {
                if (
                  bufferTypeFilterExceptions[ifaceName] !== undefined &&
                  bufferTypeFilterExceptions[ifaceName][inst.BUFF_TYPE] !== undefined &&
                  bufferTypeFilterExceptions[ifaceName][inst.BUFF_TYPE][ifacePin.name] !== undefined &&
                  bufferTypeFilterExceptions[ifaceName][inst.BUFF_TYPE][ifacePin.name] === true
                ) {
                  return true;
                } else {
                  return inst.BUFF_TYPE === devicePin.attributes.bufferType;
                }
              }
            } else {
              return true;
            }
          },

          //config: [pullConfig, debounceConfig, rxConfig, txDisableConfig, defaultDeepSleepConfig, drvStrConfig, wakeupEnableConfig],
          config: ifacePinHasPadconf(ifaceName, ifacePin.name, listOfPinsWithNoPadconf)
            ? [
                get_WKUP_EN(ifacePin.name, ifaceName, inst),
                WK_LVL,
                get_DS_EN(ifacePin.name, ifaceName, inst),
                get_DSOUT(ifacePin.name, ifaceName, inst),
                get_DS_PULLUD(ifacePin.name, ifaceName, inst),
                FORCE_DS_EN,
                get_ISO(ifacePin.name, ifaceName, inst),
                getPullType(
                  peripheralPinAttributes.ioDirection === "IOD" ? true : false,
                  ifacePin.name,
                  ifaceName,
                  inst
                ),
                get_rx(ifacePin.name, ifaceName, inst),
                st_en,
                get_DEBOUNCE(ifacePin.name, ifaceName, inst),
                //get_DRV_STR(ifacePin.name, ifaceName, inst),
                get_IO_DIRECTION(peripheralPinAttributes.ioDirection),
              ]
            : [],
        };
      })
      .value();

    if (inst.ANY_PINS !== undefined && Object.keys(currentUseCasePinSetSignals).length > 0 && numberOfPinsAsked > 0) {
      let groupPinName = _.first(_.keys(currentUseCasePinSetSignals)).replace(/\d+$/, "");

      resources.push(
        ..._.map(_.range(numberOfPinsAsked), (num) => {
          let ifacePinName = groupPinName + num;
          let peripheralPinAttributes = getPeripheralPinAttributes(ifacePinName, ifaceName);

          // Let's leave this out for now, since the inst.ANY_PINS would contain the full set of pins and the user should be aware there if there is no mapping and they request the full set of pins etc.
          // //Do not return signal altogether if there is no ball mapping in this device or package
          // if (!ifacePinHasPinMappingSecondary(ifacePinName, ifaceName)) {
          //   return {};
          // }

          return {
            name: ifacePinName,
            displayName: ifacePinName,
            interfaceNames: Object.keys(currentUseCasePinSetSignals),
            filter: (devicePin) => {
              if (inst.BUFF_TYPE !== undefined) {
                if (inst.BUFF_TYPE === "Any") {
                  return true;
                } else {
                  if (
                    bufferTypeFilterExceptions[ifaceName] !== undefined &&
                    bufferTypeFilterExceptions[ifaceName][inst.BUFF_TYPE] !== undefined &&
                    bufferTypeFilterExceptions[ifaceName][inst.BUFF_TYPE][ifacePinName] !== undefined &&
                    bufferTypeFilterExceptions[ifaceName][inst.BUFF_TYPE][ifacePinName] === true
                  ) {
                    return true;
                  } else {
                    return inst.BUFF_TYPE === devicePin.attributes.bufferType;
                  }
                }
              } else {
                return true;
              }
            },
            config: ifacePinHasPadconf(ifaceName, ifacePinName, listOfPinsWithNoPadconf)
              ? [
                  get_WKUP_EN(ifacePinName, ifaceName, inst),
                  WK_LVL,
                  get_DS_EN(ifacePinName, ifaceName, inst),
                  get_DSOUT(ifacePinName, ifaceName, inst),
                  get_DS_PULLUD(ifacePinName, ifaceName, inst),
                  FORCE_DS_EN,
                  get_ISO(ifacePinName, ifaceName, inst),
                  getPullType(
                    peripheralPinAttributes.ioDirection === "IOD" ? true : false,
                    ifacePinName,
                    ifaceName,
                    inst
                  ),
                  get_rx(ifacePinName, ifaceName, inst),
                  st_en,
                  get_DEBOUNCE(ifacePinName, ifaceName, inst),
                  //get_DRV_STR(ifacePinName, ifaceName, inst),
                  get_IO_DIRECTION(peripheralPinAttributes.ioDirection),
                ]
              : [],
          };
        })
      );
    }

    const reqs = [
      {
        name: "peripheral",
        displayName: "Use Peripheral",
        interfaceName: ifaceName,
        resources: resources,
      },
    ];

    let tmpRequrements = [...reqs];

    _.forEach(tmpRequrements, (requirement) => {
      _.forEach(requirement.resources, (pin) => {
        //If padconf settings are basic, only show PULLTYPESEL, PULLUD, rx, st_en, (DEBOUNCE_SEL, DRV_STR)

        let doNotFilter = [
          "PULLTYPESEL",
          "pu_pd",
          "rx",
          "st_en",
          "DEBOUNCE_SEL",
          "DEBOUNCE_SEL_DIS",
          "DRV_STR_SEL",
          "DRV_STR_SEL_DIS",
          "SLEW_RATE_SEL",
          "SLEW_RATE_SEL_DIS",
          "IODIR",
          "WKUP_EN",
          "WK_LVL",
          "DS_PULLUD",
          "DSOUT",
          "DS_EN",
          "FORCE_DS_EN",
          "ISO",
        ];

        let ctrIndex = 0;
        let tmpPinConfig = [];
        _.forEach(pin.config, (pinConfig) => {
          if (doNotFilter.indexOf(pinConfig.name) !== -1) {
            tmpPinConfig.push(pinConfig);
          }
          ctrIndex + 1;
        });

        pin.config = [...tmpPinConfig];
      });
    });

    function getSignalConfigFromUseCase(cfgName, useCaseConfigurables) {
      for (let key in useCaseConfigurables) {
        let configurable = useCaseConfigurables[key];
        if (configurable.name === cfgName) {
          return configurable;
        }
      }
      return null;
    }

    //REMOVE signals based on use cases
    _.remove(tmpRequrements[0].resources, (signal) => {
      //REMOVE signals based on "pins":
      if (signal.name in currentUseCaseSignals) {
        _.forEach(signal.config, (signalConfig) => {
          let configurableFromUseCase = getSignalConfigFromUseCase(
            signalConfig.name,
            currentUseCaseSignals[signal.name].interfacePin.configurables
          );

          //these are comming from shared configurables.json in the root folder
          if (configurableFromUseCase !== null) {
            signalConfig.displayName = configurableFromUseCase.displayName;
            signalConfig.readOnly = configurableFromUseCase.readOnly;
            signalConfig.hidden = configurableFromUseCase.hidden;
            signalConfig.default = configurableFromUseCase.default;
          }
        });

        return false;
      } else if (signal.name in currentUseCaseSignalsAlternateNames) {
        _.forEach(signal.config, (signalConfig) => {
          let configurableFromUseCase = getSignalConfigFromUseCase(
            signalConfig.name,
            currentUseCaseSignalsAlternateNames[signal.name].interfacePin.configurables
          );

          //these are comming from shared configurables.json in the root folder
          if (configurableFromUseCase !== null) {
            signalConfig.displayName = configurableFromUseCase.displayName;
            signalConfig.readOnly = configurableFromUseCase.readOnly;
            signalConfig.hidden = configurableFromUseCase.hidden;
            signalConfig.default = configurableFromUseCase.default;
          }
        });

        return false;
      }

      //REMOVE signals based on "pin_sets":
      else if (signal.name in currentUseCasePinSetSignals) {
        _.forEach(signal.config, (signalConfig) => {
          let configurableFromUseCase = getSignalConfigFromUseCase(
            signalConfig.name,
            currentUseCasePinSetSignals[signal.name].interfacePin.configurables
          );

          //these is comming from shared configurables.json in the root folder
          if (configurableFromUseCase !== null) {
            signalConfig.displayName = configurableFromUseCase.displayName;
            signalConfig.readOnly = configurableFromUseCase.readOnly;
            signalConfig.hidden = configurableFromUseCase.hidden;
            signalConfig.default = configurableFromUseCase.default;
          }
        });

        return false;
      } else if (signal.name in currentUseCasePinSetSignalsAlternateNames) {
        _.forEach(signal.config, (signalConfig) => {
          let configurableFromUseCase = getSignalConfigFromUseCase(
            signalConfig.name,
            currentUseCasePinSetSignalsAlternateNames[signal.name].interfacePin.configurables
          );

          //these is comming from shared configurables.json in the root folder
          if (configurableFromUseCase !== null) {
            signalConfig.displayName = configurableFromUseCase.displayName;
            signalConfig.readOnly = configurableFromUseCase.readOnly;
            signalConfig.hidden = configurableFromUseCase.hidden;
            signalConfig.default = configurableFromUseCase.default;
          }
        });

        return false;
      }

      return true;
    });

    let tmpRequrements2 = [...tmpRequrements];

    //EDIT Signals based on specific explicit use cases json
    let updatedResources = tmpRequrements2[0].resources.map((signal) => {
      let useCaseSignal = currentUseCaseSignals[signal.name];

      //sometimes in the useCases there is alternate "name" that is different than the actual original name
      //when compiled the useCases come with alternate name IDs if those are present, so we need to match that as well, like so:
      if (
        useCaseSignal === undefined &&
        currentUseCaseSignalsAlternateNames[signal.name] &&
        currentUseCaseSignalsAlternateNames[signal.name].name !== signal.name
      ) {
        useCaseSignal = currentUseCaseSignals[currentUseCaseSignalsAlternateNames[signal.name].name];
      }

      //Disabling the signal checkbox if the use case json specifies it as optional
      //Make sure this is done before returning the signal below (if no change)
      if (useCaseSignal !== undefined && useCaseSignal.optional) {
        signal.used = false;
      }

      if (!useCaseSignal || !useCaseSignal.configurables) {
        return signal; // no changes
      }

      const updatedConfig = signal.config.map((signalConfig) => {
        const override = useCaseSignal.configurables.find(
          (innerConfigurable) => signalConfig.name === innerConfigurable.name
        );

        if (!override) return signalConfig;

        return {
          ...signalConfig,
          readOnly: override.readOnly,
          hidden: override.hidden,
          default:
            override.type === "CheckBoxOverride"
              ? override.checked
              : override.type === "DropDownOverride"
              ? override.optionName
              : signalConfig.default,
        };
      });

      return {
        ...signal,
        config: updatedConfig,
      };
    });

    //HIDE pin settings based on the top menu selecting which settings to be visible
    updatedResources = updatedResources.map((signal) => {
      let updatedConfig = signal.config.map((signalConfig) => {
        if (
          inst.PADCONF === "Basic" &&
          signalConfig.name !== "pu_pd" &&
          signalConfig.name !== "rx" &&
          signalConfig.name !== "DRV_STR_SEL" &&
          signalConfig.name !== "DRV_STR_SEL_DIS" &&
          signalConfig.name !== "SLEW_RATE_SEL" &&
          signalConfig.name !== "SLEW_RATE_SEL_DIS"
        ) {
          return {
            ...signalConfig,
            hidden: true,
          };
        } else if (inst.PADCONF === "WAKEUP" && signalConfig.name !== "WKUP_EN" && signalConfig.name !== "WK_LVL") {
          return {
            ...signalConfig,
            hidden: true,
          };
        } else if (
          inst.PADCONF === "DSLEEP" &&
          signalConfig.name !== "DS_PULLUD" &&
          signalConfig.name !== "DSOUT" &&
          signalConfig.name !== "DS_EN"
        ) {
          return {
            ...signalConfig,
            hidden: true,
          };
        } else if (inst.PADCONF === "ISO" && signalConfig.name !== "ISO") {
          return {
            ...signalConfig,
            hidden: true,
          };
        } else if (
          inst.PADCONF === "DEBOUNCE" &&
          signalConfig.name !== "DEBOUNCE_SEL" &&
          signalConfig.name !== "DEBOUNCE_SEL_DIS"
        ) {
          return {
            ...signalConfig,
            hidden: true,
          };
        } else if (
          inst.PADCONF === "DRIVE_STRENGTH" &&
          signalConfig.name !== "DRV_STR_SEL" &&
          signalConfig.name !== "DRV_STR_SEL_DIS"
        ) {
          return {
            ...signalConfig,
            hidden: true,
          };
        } else {
          return {
            ...signalConfig,
            hidden: false,
          };
        }
      });

      return {
        ...signal,
        config: updatedConfig,
      };
    });

    if (ifaceName.toUpperCase() === "GPIO") {
      //if (inst.SAME_REGISTER TBD) {
      if (true) {
        updatedResources = [
          ..._.map(_.range(inst.ANY_PINS), (num) => {
            let peripheralPinAttributes = getPeripheralPinAttributes("GPIO_" + num, ifaceName);

            return {
              name: "GPIO_" + num,
              displayName: "GPIO_" + num,
              pinOnly: true,
              interfaceName: "GPIO",
              filter: function (devicePin, peripheralPin) {
                if (ifaceName === "GPIO") {
                  if (inst.IODIRECTION.toUpperCase() === peripheralPin.attributes.ioDirection.toUpperCase()) {
                    return true;
                  } else {
                    return false;
                  }
                } else {
                  return true;
                }
              },
            };
          }),
        ];
      }

      return updatedResources;
    }

    if (ifaceName.toUpperCase() === "MCU_GPIO") {
      //if (inst.SAME_REGISTER TBD) {
      if (true) {
        updatedResources = [
          ..._.map(_.range(inst.ANY_PINS), (num) => {
            let peripheralPinAttributes = getPeripheralPinAttributes("MCU_GPIO_" + num, ifaceName);

            return {
              name: "MCU_GPIO_" + num,
              displayName: "MCU_GPIO_" + num,
              pinOnly: true,
              interfaceName: "MCU_GPIO",
              filter: function (devicePin, peripheralPin) {
                if (ifaceName === "MCU_GPIO") {
                  if (inst.IODIRECTION.toUpperCase() === peripheralPin.attributes.ioDirection.toUpperCase()) {
                    return true;
                  } else {
                    return false;
                  }
                } else {
                  return true;
                }
              },
            };
          }),
        ];
      }

      return updatedResources;
    }

    if (ifaceName.toUpperCase() === "WKUP_GPIO") {
      //if (inst.SAME_REGISTER TBD) {
      if (true) {
        updatedResources = [
          ..._.map(_.range(inst.ANY_PINS), (num) => {
            let peripheralPinAttributes = getPeripheralPinAttributes("WKUP_GPIO_" + num, ifaceName);

            return {
              name: "WKUP_GPIO_" + num,
              displayName: "WKUP_GPIO_" + num,
              pinOnly: true,
              interfaceName: "WKUP_GPIO",
              filter: function (devicePin, peripheralPin) {
                if (ifaceName === "WKUP_GPIO") {
                  if (inst.IODIRECTION.toUpperCase() === peripheralPin.attributes.ioDirection.toUpperCase()) {
                    return true;
                  } else {
                    return false;
                  }
                } else {
                  return true;
                }
              },
            };
          }),
        ];
      }

      return updatedResources;
    }

    let updatedRequirements = tmpRequrements2.map((requrement) => {
      return {
        ...requrement,
        resources: updatedResources,
      };
    });

    return updatedRequirements;
  },
};

function generateDisabledOptions(name) {
  return (inst) => {
    // Don't mark anything disabled
    if (0 === inst.cfgNumber) {
      return [];
    }

    const reason = inst.cfgText === "getReference" ? system.getReference(inst, "cfgText") : inst.cfgText;

    // Find the configurable we're going to generate a disabled list from
    const configurable = exports.find((c) => c.name === name);

    // Take the last inst.cfgNumber options from that configurable - those are the ones we'll
    // mark disabled
    const disabledOptions = configurable.options.slice(-inst.cfgNumber);

    // Now use inst.cfgText as the "reason" why it's disabled, and return that information
    if (!reason) {
      return disabledOptions.map((option) => ({ name: option.name }));
    }
    return disabledOptions.map((option) => ({ name: option.name, reason }));
  };
}
