const WKUP_EN = {
  name: "WKUP_EN",
  displayName: "Wakeup Enable",
  description: "Wakeup enable",
  default: false,
};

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

const DS_EN = {
  name: "DS_EN",
  displayName: "Deep Sleep",
  description: "Deep Sleep override control",
  default: false,
};

const DSOUT = {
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

const DS_PULLUD = {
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

const FORCE_DS_EN = {
  name: "FORCE_DS_EN",
  displayName: "Force Deep Sleep",
  description: "Enable pad Deep Sleep controls by overriding DMSC gating",
  default: false,
};

const ISO = {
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

function getPullType(isOpenDrain, ifacePinName, ifaceName) {
  let defaultValue = undefined;

  if (system.deviceData.interfaces[ifaceName].interfacePins[ifacePinName] !== undefined) {
    defaultValue = getConfigurableDefaultValue(
      "pu_pd",
      system.deviceData.interfaces[ifaceName].interfacePins[ifacePinName].configurables
    );
  }

  return {
    name: "pu_pd",
    displayName: "Pull Up/Down",
    description: "Pad Pullup / Pulldown type selection",
    default: defaultValue !== undefined ? defaultValue : "nopull",
    readOnly: isOpenDrain,
    options: (inst) => {
      if (inst.GPIO.$solution !== undefined) {
        if (getPeripheralPinAttributes(inst.GPIO.$solution.peripheralPinName, "GPIO").ioDirection === "IOD") {
          return [
            {
              name: "nopull",
              displayName: "No Pull",
              description: "Pullup / Pulldown disabled",
            },
          ];
        } else {
          return [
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
          ];
        }
      } else {
        return [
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
        ];
      }
    },
  };
}

function get_rx(ifacePinName, ifaceName) {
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
    default: defaultValue !== undefined ? defaultValue : true,
  };
}

const st_en = {
  name: "st_en",
  displayName: "Schmitt Trigger",
  description: "Receiver Schmitt Trigger enable",
  default: true,
  readOnly: true,
};

function get_DEBOUNCE_SEL_Menu() {
  return {
    name: "DEBOUNCE_SEL",
    displayName: "Debounce",
    description: "Selects the debouce period for the pad.",
    default: "Disabled",
    options: (inst) => {
      if (inst.GPIO.$solution !== null && inst.GPIO.$solution !== undefined) {
        let tmpSolution = getPeripheralPinAttributes(inst.GPIO.$solution.peripheralPinName, "GPIO");
        if (tmpSolution !== null && tmpSolution.debounce !== null) {
          return [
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
          ];
        } else {
          return [
            {
              name: "Disabled",
              displayName: "Disabled",
              description: "Debounce not available for this signal.",
            },
          ];
        }
      } else {
        return [
          {
            name: "Disabled",
            displayName: "Disabled",
            description: "Debounce not available for this signal.",
          },
        ];
      }
    },
  };
}

function get_DRV_STR_SEL_Menu() {
  return {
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
}

function get_SLEW_RATE_Menu() {
  return {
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
}

function get_PULL_UP_SEL_Menu() {
  return {
    name: "PULL_UP_SEL",
    displayName: "Pull-Up Available",
    description:
      "Enable pins with Pull Up capabilities. Not all GPIO pins will have pull-ups, for example I2C Open Drain.",
    default: false,
  };
}

function get_SAME_REGISTER_Menu() {
  function getGPIOInstanceBanks() {
    let gpioInstances = {};

    for (let gpio of system.deviceData.interfaces["GPIO"].peripherals) {
      let tmpArray = gpio.name.split("_");
      gpioInstances[tmpArray[0]] === undefined
        ? (gpioInstances[tmpArray[0]] = [tmpArray[1]])
        : gpioInstances[tmpArray[0]].push(tmpArray[1]);
    }

    return gpioInstances;
  }

  let sameRegister = {
    name: "SAME_REGISTER",
    displayName: "Register",
    description: "Keeps solution within the same GPIO register; Allows faster switching of grouped signals.",
    default: "Any",
    readOnly: false,
    options: (inst) => {
      let tmpArray = [
        {
          name: "Any",
          displayName: "Any",
        },
      ];

      let gpioBanks = getGPIOInstanceBanks();

      for (let gpioInstanceKey in gpioBanks) {
        for (let i = 0; i <= gpioBanks[gpioInstanceKey].length / 16; i++) {
          tmpArray.push({
            name: gpioInstanceKey + "_REGISTER_BANK_" + i + (i + 1),
            displayName: gpioInstanceKey + "_REGISTER_BANK_" + i + (i + 1),
          });
          i++;
        }
      }

      return tmpArray;
    },
  };

  return sameRegister;
}

function get_BUFF_TYPE_Menu() {
  function geGPIOBufferTypes(ifaceName) {
    let bufferTypeDict = {};
    for (let signal in system.deviceData.interfaces[ifaceName].interfacePins) {
      for (let interfacePin of system.deviceData.interfaces[ifaceName].interfacePins[signal].pinMappings) {
        for (let pinMappingIndex in interfacePin.pinMappings) {
          let devicePin = interfacePin.pinMappings[pinMappingIndex];
          if (devicePin.attributes.bufferType !== null) {
            bufferTypeDict[devicePin.attributes.bufferType] = "";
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
  let bufferType = {
    name: "BUFF_TYPE",
    displayName: "Buffer Тype",
    description: "Specify which buffer type to solve for (buffer type dictates  drive strength support)",
    default: "Any",
    options: (inst) => {
      return geGPIOBufferTypes("GPIO");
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

  return bufferType;
}

function getUseCases(ifaceName) {
  let tmpUseCases = {};
  let useCases = system.deviceData.interfaces[ifaceName].useCases;

  _.forOwn(useCases, (value, key) => {
    tmpUseCases[value.description] = value;
  });

  return tmpUseCases;
}

function getUseCaseMenuArray(useCases) {
  let tmpArray = [];

  _.forOwn(useCases, (value, key) => {
    tmpArray.push({
      name: key,
      displayName: key,
      description: key,
    });
  });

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
    options: getUseCaseMenuArray(useCases),
  });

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
    default: ioDirection !== undefined ? ioDirection : "NaN",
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

function getGPIOVirt() {
  return {
    name: "VGPIO_SEL",
    displayName: "Virtual MAIN_GPIO instance select",
    description: "Virtual MAIN_GPIO instance select",
    default: 0,
    options: [
      {
        name: 0,
        displayName: "GPIO in GPIO_0",
        description: "Implement GPIO in GPIO_0 instance",
      },
      {
        name: 1,
        displayName: "GPIO in GPIO_2",
        description: "Implement GPIO in GPIO_2 instance",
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

exports = {
  displayName: "GPIO Pin",
  config: [
    {
      name: "$name",
      displayName: "Name",
      hidden: false,
      isCIdentifier: false,
    },
    get_DEBOUNCE_SEL_Menu(),
    get_SAME_REGISTER_Menu(),
    get_BUFF_TYPE_Menu(),
    get_DRV_STR_SEL_Menu(),
    get_SLEW_RATE_Menu(),

    DSOUT,
    DS_EN,
    DS_PULLUD,
    FORCE_DS_EN,
    ISO,
    get_PULL_UP_SEL_Menu(),
    getPullType(false, "GPIO", "GPIO"),
    get_rx("GPIO", "GPIO"),
    st_en,
    WKUP_EN,
    WK_LVL,
    ...(system.deviceData.device === "AM62Lx" ? [getGPIOVirt()] : []),
  ],
  pinmuxRequirements: (inst) => {
    let gpio_pin = {
      name: "GPIO",
      displayName: "GPIO",
      interfaceName: "GPIO",
      pinOnly: true,
      filter: (devicePin, insterfacePin) => {
        let sameRegisterFlag = false;
        let buffTypeFlag = false;
        let pullUpSelFlag = false;

        if (inst.SAME_REGISTER === "Any") {
          sameRegisterFlag = true;
        } else {
          let sameRegisterArray = inst.SAME_REGISTER.split("_");
          let gpioRegisterBankSelected = [sameRegisterArray[0], sameRegisterArray[sameRegisterArray.length - 1]];

          let gpioInterfaceArray = insterfacePin.name.split("_");
          let index = parseInt(gpioRegisterBankSelected[1].substring(0, 1));

          let startIndex = (index / 2) * 32;

          //if GPIO interface pin instance matches the register instance
          //and GPIO interface pin number matches the register bank
          if (
            gpioInterfaceArray[0] === gpioRegisterBankSelected[0] &&
            gpioInterfaceArray[1] >= startIndex &&
            gpioInterfaceArray[1] < startIndex + 32
          ) {
            sameRegisterFlag = true;
          } else {
            sameRegisterFlag = false;
          }

          //console.log(JSON.stringify(system.deviceData.devicePins[devicePin.name]));
          //let port = new RegExp("^P" + inst.assignedPort.slice(-1));
        }

        if (inst.BUFF_TYPE === "Any") {
          buffTypeFlag = true;
        } else {
          buffTypeFlag = devicePin.attributes.bufferType === inst.BUFF_TYPE;
        }

        if (inst.PULL_UP_SEL === false) {
          pullUpSelFlag = true;
        } else {
          pullUpSelFlag = devicePin.attributes.bufferType === "LVCMOS";
        }

        return sameRegisterFlag && buffTypeFlag && pullUpSelFlag;
      },
    };
    return [gpio_pin];
  },
  validate: (inst, validation) => {
    function isValidCIdentifier() {
      return /^[A-Za-z_][A-Za-z0-9_]*$/.test(inst.$name);
    }
    if (!isValidCIdentifier()) {
      validation.logInfo("The name entered is not a valid C identifier.", inst, "$name");
    }
  },
};