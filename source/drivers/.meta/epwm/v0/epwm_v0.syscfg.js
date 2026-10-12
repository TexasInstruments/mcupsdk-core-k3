
let common = system.getScript("/common");

function getStaticConfigArr() {
    return system.getScript(`/drivers/epwm/soc/epwm_${common.getSocName()}`).getStaticConfigArr();
}

function getInstanceConfig(moduleInstance) {
    let solution = moduleInstance[getInterfaceName(moduleInstance)+"_pinmux"].peripheral.$solution;
    let staticConfigArr = getStaticConfigArr();
    /* Pin-only useCases (e.g. shared SOC/TZn pins) leave staticConfig undefined. */
    let staticConfig = solution ? staticConfigArr.find( o => o.name === solution.peripheralName) : undefined;

    return {
        ...staticConfig,
        ...moduleInstance
    }
}

function getInterfaceName(instance) {
    return "EPWM";
}

function moduleInstances(inst) {
    let interfaceName = getInterfaceName(inst);

    const defaultUseCase = common.getUseCaseByDescription(interfaceName, "Two PWM Outputs With Sync");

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
            useCases: defaultUseCase,
            $name: inst.$name + "_legacy",
        }
    };

    return [newPeripheralModule, legacyCompatibilityModule];
}

function getClockEnableIds(instance) {
    let instConfig = getInstanceConfig(instance);
    return instConfig.clockIds;
}

function validate(instance, report) {
    /* None. Verified by SYSCFG based on selected pin. */
}

let epwm_module_name = "/drivers/epwm/epwm";

let epwm_module = {
    displayName: "EPWM",
    longDescription: `The Enhanced PWM (EPWM) modules are highly programmable and flexible,
capable of generating complex pulse width waveforms with minimal CPU overhead.
Each EPWM module provides a complete PWM channel composed of two outputs: EPWMxA and EPWMxB.
Multiple EPWM modules can be synchronized via a daisy-chain (EPWMxSYNCI → EPWMxSYNCO) to operate together as a single system.

The EPWM module can also generate various system-level events:
1. Interrupts: It generates general-purpose interrupts and specific trip-zone interrupts.
2. Start of Conversion (SOC): It provides PWM_SOCA and PWM_SOCB outputs to trigger a start of conversion event in other peripherals.
3. Time Sync Events: Sync-out signals can be routed to the TIMESYNC_INTRTR to synchronize other parts of the system.

Additionally, the EPWM module includes a trip-zone submodule for system protection.
When a trip event occurs, the EPWM outputs (EPWMxA and EPWMxB) are forced to a predefined state as configured in the EPWM_TZCTL register.`,
    templates: {
        "/drivers/system/system_config.h.xdt": {
            driver_config: "/drivers/epwm/templates/epwm.h.xdt",
            moduleName: epwm_module_name,
        },
        "/drivers/pinmux/pinmux_config.c.xdt": {
            moduleName: epwm_module_name,
        },
        "/drivers/system/system_config.c.xdt": {
            driver_init: "/drivers/epwm/templates/epwm_init.c.xdt",
            driver_deinit: "/drivers/epwm/templates/epwm_deinit.c.xdt",
            moduleName: epwm_module_name,
        },
    },
    defaultInstanceName: "CONFIG_EPWM",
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
};

exports = epwm_module;
