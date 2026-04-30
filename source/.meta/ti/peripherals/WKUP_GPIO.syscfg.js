function getPadConfSettingMenu(ifaceName) {
  let driveStrength = {
    name: "DRV_STR",
    displayName: "Drive Strength",
    description: "Enable pins with Drive Strength settings.",
    default: "Nominal",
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

  let pullUp = {
    name: "PULL_UP_SEL",
    displayName: "Pull-Up Available",
    description:
      "Enable pins with Pull Up capabilities. Not all GPIO pins will have pull-ups, for example I2C Open Drain.",
    default: false,
  };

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

  let bufferType = {
    name: "BUFF_TYPE",
    displayName: "Buffer Тype",
    description: "Specify which buffer type to solve for (buffer type dictates  drive strength support)",
    default: "Any",
    options: (inst) => {
      return geGPIOBufferTypes("GPIO");
    },
  };

  let padConfSettingsMenu = [
    //Commented out as we cannot filter based on this menu in the child module (GPIOpin)
    // {
    //   name: "PADCONF",
    //   displayName: "PADCONF Settings",
    //   description: "Enable/Disable additinal PADCONF register bitfield settings.",
    //   default: "Basic",
    //   options: [
    //     {
    //       name: "Basic",
    //       displayName: "Basic Settings",
    //     },
    //     {
    //       name: "All",
    //       displayName: "All Settings",
    //     },
    //     {
    //       name: "WAKEUP",
    //       displayName: "WAKEUP Settings",
    //     },
    //     {
    //       name: "DSLEEP",
    //       displayName: "DSLEEP Settings",
    //       description: "Tooltip for Option3",
    //     },
    //     {
    //       name: "ISO",
    //       displayName: "ISO_BYP Settings",
    //     },
    //     {
    //       name: "DEBOUNCE",
    //       displayName: "DEBOUNCE Settings",
    //     },
    //     {
    //       name: "DRIVE_STRENGTH",
    //       displayName: "DRIVE STRENGTH Settings",
    //     },
    //   ],
    // },
  ];

  if (ifaceName.toUpperCase() === "WKUP_GPIO") {
    padConfSettingsMenu.push(sameRegister);
    //padConfSettingsMenu.push(driveStrength);
    padConfSettingsMenu.push(bufferType);
    padConfSettingsMenu.push(pullUp);
  }

  return padConfSettingsMenu;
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

  // tmpConfig.push({
  //   name: "useCases",
  //   displayName: "Use Case ",
  //   description: "Select an use case to configure pins based on predefined settings.",
  //   default: _.keys(useCases)[0],
  //   options: getUseCaseMenuArray(useCases),
  // });

  // Overriding the name of the peripheral to not check whether the name is a valid C identifier
  tmpConfig.push({ name: "$name", isCIdentifier: false });

  return tmpConfig;
}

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

function getPeripheralPinAttributes(ifacePinName, ifaceName) {
  for (let peripheral in system.deviceData.peripherals) {
    if (system.deviceData.peripherals[peripheral].interfaces[ifaceName] !== undefined) {
      for (let peripheralPinName in system.deviceData.peripherals[peripheral].peripheralPins) {
        // console.log(system.deviceData.peripherals[peripheral].name + "_" + ifacePinName);
        // console.log(peripheralPinName);
        // console.log(ifacePinName);
        // console.log(system.deviceData.peripherals[peripheral]);
        // console.log("____________________");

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

function get_DEBOUNCE(ifacePinName, ifaceName, inst) {
  let peripheralPinAttributes = getPeripheralPinAttributes(ifacePinName, ifaceName);

  //to be fixed for gpio when we get the menus working
  if (ifaceName === "WKUP_GPIO") {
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
  //to be fixed for gpio when we get the menus working
  if (ifaceName === "WKUP_GPIO") {
    return get_DRV_STR_SEL_Menu(false);
  }

  //if signal has no assigned pin, return disabled menu
  if (inst.peripheral === undefined || inst.peripheral[ifacePinName] === undefined) {
    return get_DRV_STR_SEL_Menu(false);
  }

  let tmpSolution = JSON.parse(JSON.stringify(inst.peripheral[ifacePinName]));

  if (tmpSolution.$used === false) {
    return get_DRV_STR_SEL_Menu(false);
  }

  if (tmpSolution.$solution.devicePinName === null) {
    return get_DRV_STR_SEL_Menu(false);
  }

  //console.log(JSON.stringify(inst.peripheral[ifacePinName], undefined, 4));
  let devicePinAttributes = getDevicePinAttributes(tmpSolution.$solution.packagePinName);

  if (devicePinAttributes.bufferType.toUpperCase() !== "LVCMOS") {
    return get_DRV_STR_SEL_Menu(false);
  }
  return get_DRV_STR_SEL_Menu(true);
}

function getModuleInstances(inst) {
  let modInstances = new Array();
  let firstCollapse = false;

  let longDescription = ``;
  let modInst = {
    name: "associatedPins",
    displayName: "Group Pins",
    useArray: true,
    defaultInstanceCount: 1,
    minInstanceCount: 1,
    longDescription: longDescription,
    //group: "groupPins",
    collapsed: firstCollapse,
    moduleName: "/ti/peripherals/WKUP_GPIOpin.syscfg.js",
    hidden: false,
    args: {
      //SAME_REGISTER: inst.SAME_REGISTER,
      //parentName: inst.$name,
      //$name: inst.$name + "_PIN_" + pin;
    },
    requiredArgs: {
      //
      //assignedPortSegment: inst.portSegment,
    },
    // namingScheme: {
    //   configurable: "$name",
    //   defaultInstanceName: "Group Pin ",
    // },
  };

  if (inst.SAME_REGISTER !== "Any") {
    modInst.requiredArgs.SAME_REGISTER = inst.SAME_REGISTER;
  } else {
    modInst.args.SAME_REGISTER = inst.SAME_REGISTER;
  }

  // if (inst.DRV_STR !== "Nominal") {
  //   modInst.requiredArgs.DRV_STR = inst.DRV_STR;
  // } else {
  //   modInst.args.DRV_STR = inst.DRV_STR;
  // }

  if (inst.PULL_UP_SEL === true) {
    modInst.requiredArgs.PULL_UP_SEL = inst.PULL_UP_SEL;
  } else {
    modInst.args.PULL_UP_SEL = inst.PULL_UP_SEL;
  }

  if (inst.BUFF_TYPE !== "Any") {
    modInst.requiredArgs.BUFF_TYPE = inst.BUFF_TYPE;
  } else {
    modInst.args.BUFF_TYPE = inst.BUFF_TYPE;
  }

  modInstances.push(modInst);
  firstCollapse = true;

  return modInstances;
}

exports = {
  displayName: "WKUP_GPIO",
  config: getHeaderMenus(getPadConfSettingMenu("WKUP_GPIO"), "WKUP_GPIO"),
  moduleInstances: (inst) => getModuleInstances(inst),
  validate: (inst, validation) => {
    function isValidCIdentifier() {
      return /^[A-Za-z_][A-Za-z0-9_]*$/.test(inst.$name);
    }
    if (!isValidCIdentifier()) {
      validation.logInfo("The name entered is not a valid C identifier.", inst, "$name");
    }
  },
};
