
let common = system.getScript("/common");

function getStaticConfigArr() {
    return system.getScript(`/drivers/ecap/soc/ecap_${common.getSocName()}`).getStaticConfigArr();
}

function getInstanceConfig(moduleInstance) {
    let solution = moduleInstance[getInterfaceName(moduleInstance)+"_pinmux"].peripheral.$solution;
    let staticConfigArr = getStaticConfigArr();
    let staticConfig = staticConfigArr.find( o => o.name === solution.peripheralName);

    return {
        ...staticConfig,
        ...moduleInstance
    }
}

function getInterfaceName(instance) {
    return "ECAP";
}

function moduleInstances(inst) {
    let interfaceName = getInterfaceName(inst);
    let useCases = system.deviceData.interfaces[interfaceName].useCases;

    const defaultUseCase = Object.keys(useCases).sort()[0];

    const newPeripheralModule = {
        name: interfaceName+"_pinmux",
        displayName: interfaceName +" Pinmux",
        moduleName: `/ti/peripherals/${interfaceName}`,
        collapsed: false,
        args: {
            useCases: defaultUseCase,
            $name: inst.$name + "_pinmux",
        }
    };

    const legacyCompatibilityModule = {
        name: interfaceName,
        moduleName: "/drivers/pinmux/peripheral",
        collapsed: true,
        args: {
            interfaceName: interfaceName,
            $name: inst.$name + "_legacy",
        }
    };

    return [newPeripheralModule, legacyCompatibilityModule];
}

function getClockEnableIds(instance) {
    let instConfig = getInstanceConfig(instance);
    return instConfig.clockIds;
}

function getClockFrequencies(instance) {

    let instConfig = getInstanceConfig(instance);

    return instConfig.clockFrequencies;
}

function validate(instance, report) {
    /* None. Verified by SYSCFG based on selected pin */
}

let ecap_module_name = "/drivers/ecap/ecap";

let ecap_module = {
    displayName: "ECAP",
    templates: {
        "/drivers/system/system_config.h.xdt": {
            driver_config: "/drivers/ecap/templates/ecap.h.xdt",
            moduleName: ecap_module_name,
        },
        "/drivers/pinmux/pinmux_config.c.xdt": {
            moduleName: ecap_module_name,
        },
        "/drivers/system/power_clock_config.c.xdt": {
            moduleName: ecap_module_name,
        },
        "/drivers/system/system_config.c.xdt": {
            moduleName: ecap_module_name,
        },
    },
    defaultInstanceName: "CONFIG_ECAP",
    validate: validate,
    modules: function(instance) {
        return [{
            name: "system_common",
            moduleName: "/system_common",
        }]
    },
    getInstanceConfig,
    moduleInstances,
    getInterfaceName,
    getClockEnableIds,
    getClockFrequencies,
};

exports = ecap_module;
