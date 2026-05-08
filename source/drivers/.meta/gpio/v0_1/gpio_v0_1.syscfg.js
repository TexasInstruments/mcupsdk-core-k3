let common = system.getScript("/common");
let soc = system.getScript(`/drivers/gpio/soc/gpio_${common.getSocName()}`);

function getInterfaceName(inst) {
    return soc.getInterfaceName(inst);
}

function getInstanceString(moduleInstance) {
    let interfaceName = getInterfaceName(moduleInstance);
    /* ADC GPI instances have no pinmux child — no $solution available. */
    if (!moduleInstance[interfaceName + "_pinmux"]) return "undefined";
    let peripheralPinName = moduleInstance[interfaceName + "_pinmux"][interfaceName].$solution.peripheralPinName;
    let parts = peripheralPinName.split("_");
    /* Drop trailing pin number, rejoin bank name.
     * "GPIO0_15" → "GPIO0",  "MCU_GPIO0_5" → "MCU_GPIO0" */
    return parts.slice(0, parts.length - 1).join("_");
}

function getPinIndex(moduleInstance) {
    let interfaceName = getInterfaceName(moduleInstance);
    /* ADC GPI instances have no pinmux child — no $solution available. */
    if (!moduleInstance[interfaceName + "_pinmux"]) return "INVALID";
    let peripheralPinName = moduleInstance[interfaceName + "_pinmux"][interfaceName].$solution.peripheralPinName;
    if (!peripheralPinName)
        return "INVALID";
    let parts = peripheralPinName.split("_");
    return parts[parts.length - 1];
}

function getInstanceConfig(moduleInstance) {
    let bankName = getInstanceString(moduleInstance);

    if (common.getSocName().match(/am275x/))
        bankName = bankName.split(/_\d+/)[0];

    let additionalConfig =  {
        baseAddr: `CSL_${bankName}_BASE`,
        pinIndex: getPinIndex(moduleInstance),
    }

    return {
        ...moduleInstance,
        ...additionalConfig,
    };
};

let gConfig = [
    {
        name: "pu_pd",
        displayName: "Pull Up/Down",
        default: "nopull",
        "hidden": true,
        "options": [
            {
                "name": "pu",
                "displayName": "Pull Up",
            },
            {
                "name": "pd",
                "displayName": "Pull Down",
            },
            {
                "name": "nopull",
                "displayName": "No Pull",
            },
        ],
    },
    {
        "name": "rx",
        "displayName": "RX",
        "default": false,
        "hidden": true,
    }
]

function moduleInstances(inst) {

    let interfaceName = getInterfaceName(inst);
    let legacyName = inst.useAdcGpiPins ? "GPI" : interfaceName;

    let pinModulePath = {
        "GPIO":     "/drivers/pinmux/wrappers/GPIOpin",
        "MCU_GPIO": "/drivers/pinmux/wrappers/MCU_GPIOpin",
    }[interfaceName];

    if (!pinModulePath) return [];

    return [
        {
            name: interfaceName + "_pinmux",
            displayName: interfaceName + " Pinmux",
            moduleName: pinModulePath,
            collapsed: false,
            args: {
                $name: inst.$name + "_pinmux",
                ...(interfaceName === "GPIO" ? { adcGpiMode: !!inst.useAdcGpiPins } : {}),
                ...(inst.useAdcGpiPins && interfaceName === "GPIO" ? { rx: true } : {}),
            },
        },
        {
            name: legacyName,
            moduleName: "/drivers/pinmux/wrappers/GPIO_legacy",
            collapsed: true,
            args: {
                interfaceName: interfaceName,
                isGPI: inst.useAdcGpiPins ?? false,
                gpioVersion: "v0_1",
                $name: inst.$name + "_legacy",
            },
        },
    ];
}

function validate(inst, report) {
        /* None. Verified by SYSCFG based on selected pin */
}


function getConfigurables()
{
    let config = [];

    config.push(
        {
            name: "pinDir",
            displayName: "PIN Direction",
            default: "INPUT",
            options: [
                {
                    name: "INPUT",
                    displayName: "Input"
                },
                {
                    name: "OUTPUT",
                    displayName: "Output"
                },
            ],
            description: "Direction of GPIO Pin. Can be either input or output",
            onChange: function(inst, ui) {
                if(inst.pinDir == "OUTPUT")
                {
                    ui.defaultValue.hidden = false;
                }
                else
                {
                    ui.defaultValue.hidden = true;
                }
            }
        },
        {
            name: "defaultValue",
            displayName: "Default Value",
            default: "0",
            options: [
                { name: "0" },
                { name: "1" },
            ],
            description: "Default value of GPIO OUT register",
            hidden: true,
        },
        {
            name: "trigType",
            displayName: "Trigger Type",
            default: "NONE",
            options: [
                {
                    name: "NONE",
                    displayName: "None",
                },
                {
                    name: "RISE_EDGE",
                    displayName: "Rising Edge",
                },
                {
                    name: "FALL_EDGE",
                    displayName: "Falling Edge",
                },
                {
                    name: "BOTH_EDGE",
                    displayName: "Rising and Falling",
                },
            ],
            description: "GPIO Trigger type for interrupt generation",
        },
    )

    if(common.getSocName().match(/am275x/))
    {
        config.push(
            {
                name: "useMcuGpioPins",
                displayName: "Use MCU_GPIO Pins",
                default: false,
                onChange: function(inst, ui) {
                    if (inst.useMcuGpioPins) {
                        inst.useAdcGpiPins = false;
                        inst.rx = false;
                        ui.pinDir.readOnly = false;
                    }
                },
            },
        )

        config.push(
            {
                name: "useAdcGpiPins",
                displayName: "Use ADC_GPI Pins",
                default: false,
                onChange: function(inst, ui) {
                    if(inst.useAdcGpiPins == true)
                    {
                        inst.useMcuGpioPins = false;
                        inst.rx = true;
                        inst.pinDir = "INPUT";
                        ui.pinDir.readOnly = true;
                        ui.defaultValue.hidden = true;
                    }
                    else
                    {
                        inst.rx = false;
                        inst.pinDir = "OUTPUT";
                        ui.pinDir.readOnly = false;
                        inst.defaultValue = "0";
                        ui.defaultValue.hidden = false;
                    }
                }
            },
        )
    }

    if(common.isMcuDomainSupported())
    {
        let mcu_config = common.getUseMcuDomainPeripheralsConfig();
        if(common.getSocName().match(/am62x/) || common.getSocName().match(/am62ax/)|| common.getSocName().match(/am62px/))
        {
            /* Enable main GPIO access for AM62x and AM62Ax */
            mcu_config.readOnly = false;
        }
        config.push(mcu_config);
    }

    return [...config, ...gConfig];
}

let gpio_module_name = "/drivers/gpio/gpio";

let gpio_module = {
    displayName: "GPIO",
    templates: {
        "/drivers/system/system_config.h.xdt": {
            driver_config: "/drivers/gpio/templates/gpio.h.xdt",
            moduleName: gpio_module_name,
        },
        "/drivers/system/system_config.c.xdt": {
            driver_config: "/drivers/gpio/templates/gpio_config.c.xdt",
            driver_init: "/drivers/gpio/templates/gpio_init.c.xdt",
            moduleName: gpio_module_name,
        },
        "/drivers/pinmux/pinmux_config.c.xdt": {
            moduleName: gpio_module_name,
        },
    },
    defaultInstanceName: "CONFIG_GPIO",
    config: getConfigurables(),
    validate: validate,
    modules: function (inst) {
        return [{
            name: "system_common",
            moduleName: "/system_common",
        }]
    },
    getInstanceConfig,
    moduleInstances,
    getInterfaceName,
};

exports = gpio_module;
