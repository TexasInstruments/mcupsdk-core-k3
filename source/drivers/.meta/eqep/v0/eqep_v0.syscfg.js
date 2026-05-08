
let common = system.getScript("/common");

function getStaticConfigArr() {
    return system.getScript(`/drivers/eqep/soc/eqep_${common.getSocName()}`).getStaticConfigArr();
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
    return "EQEP";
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

let eqep_module_name = "/drivers/eqep/eqep";

let eqep_module = {
    displayName: "EQEP",
    longDescription: `The Enhanced Quadrature Encoder Pulse (EQEP) module interfaces with incremental encoders to measure position, direction, and speed of rotating systems.
It processes two phase-shifted signals—Channel A (EQEPA) and Channel B (EQEPB)—along with optional Index (EQEPI) and Strobe (EQEPS) inputs.

The module uses a position counter (EQEP_QPOSCNT) that updates based on signal transitions.
Some of the available registers are latch registers (EQEP_QPOSILAT, EQEP_QPOSSLAT, EQEP_QPOSLAT) to capture position data on index, strobe, or unit events.
Error detection features include phase error flags (EQEP_ERR_PHASE_ERR), accessible via CTRLMMR_EQEP_STAT`,
    templates: {
        "/drivers/system/system_config.h.xdt": {
            driver_config: "/drivers/eqep/templates/eqep.h.xdt",
            moduleName: eqep_module_name,
        },
        "/drivers/pinmux/pinmux_config.c.xdt": {
            moduleName: eqep_module_name,
        },
        "/drivers/system/power_clock_config.c.xdt": {
            moduleName: eqep_module_name,
        },
        "/drivers/system/system_config.c.xdt": {
            moduleName: eqep_module_name,
        },
    },
    defaultInstanceName: "CONFIG_EQEP",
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

exports = eqep_module;
