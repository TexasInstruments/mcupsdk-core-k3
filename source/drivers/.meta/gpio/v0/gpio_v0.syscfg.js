
let common = system.getScript("/common");
let soc = system.getScript(`/drivers/gpio/soc/gpio_${common.getSocName()}`);

function getInterfaceName(inst) {
    return soc.getInterfaceName(inst);
}

function getInstanceString(moduleInstance) {
    let interfaceName = getInterfaceName(moduleInstance);
    let peripheralPinName = moduleInstance[interfaceName + "_pinmux"][interfaceName].$solution.peripheralPinName;
    let parts = peripheralPinName.split("_");
    /* Drop trailing pin number, rejoin bank name.
     * "GPIO1_5" → "GPIO1",  "MCU_GPIO0_5" → "MCU_GPIO0" */
    return parts.slice(0, parts.length - 1).join("_");
}

function getPinIndex(moduleInstance) {
    let interfaceName = getInterfaceName(moduleInstance);
    let peripheralPinName = moduleInstance[interfaceName + "_pinmux"][interfaceName].$solution.peripheralPinName;
    if (!peripheralPinName)
        return "INVALID";
    let parts = peripheralPinName.split("_");
    return parts[parts.length - 1];
}

function getInstanceConfig(moduleInstance) {

    let additionalConfig =  {
        baseAddr: `CSL_${getInstanceString(moduleInstance)}_BASE`,
        pinIndex: getPinIndex(moduleInstance),
    }

    return {
        ...moduleInstance,
        ...additionalConfig,
    };
};

function moduleInstances(inst) {
    let interfaceName = getInterfaceName(inst);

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
            args: { $name: inst.$name + "_pinmux" },
        },
        {
            name: interfaceName,
            moduleName: "/drivers/pinmux/wrappers/GPIO_legacy",
            collapsed: true,
            args: {
                interfaceName: interfaceName,
                gpioVersion: "v0",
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
                if(inst.pinDir == "OUTPUT"){
                    ui.defaultValue.hidden = false;
                }
                else {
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

    if(common.isMcuDomainSupported())
    {
        let mcu_config = common.getUseMcuDomainPeripheralsConfig();
        if(common.getSocName().match(/am62x/) || common.getSocName().match(/am62ax/)|| common.getSocName().match(/am62px/) || common.getSocName().match(/j722s/))
        {
            /* Enable main GPIO access for AM62x, AM62Ax, AM62Px an J722S */
            mcu_config.readOnly = false;
        }
        config.push(mcu_config);
    }

    return config;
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
    modules: function(inst) {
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
