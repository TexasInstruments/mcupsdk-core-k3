
let common = system.getScript("/common");

function getStaticConfigArr() {
    return system.getScript(`/drivers/adc/soc/adc_${common.getSocName()}`).getStaticConfigArr();
}

function getInstanceConfig(moduleInstance) {
    let soc = system.getScript(`/drivers/adc/soc/adc_${common.getSocName()}`);
    let staticConfigArr = getStaticConfigArr();
    let solution = moduleInstance[getInterfaceName(moduleInstance)+"_pinmux"].peripheral.$solution;
    let staticConfig = staticConfigArr.find( o => o.name === solution.peripheralName);

    let clkSelParentValue = soc.getAdcClockSelectParentValue(moduleInstance);

    if (clkSelParentValue === undefined){

        return {
            ...staticConfig,
            ...moduleInstance
        }

    }
    else{

        return {
            ...staticConfig,
            ...moduleInstance,
            clkSelParentValue: clkSelParentValue
        }

    }

}

function moduleInstances(inst) {
    let soc = system.getScript(`/drivers/adc/soc/adc_${common.getSocName()}`);
    let interfaceName = getInterfaceName(inst);

    /* AIN pins have no pad mux on SoCs where isPinmuxSupported() is false (e.g. AM62Lx);
     * EXT_TRIGGER pins still need solving, so always create the _pinmux submodule. */
    let removedPins = ["REFP", "REFN"];
    if (!soc.isPinmuxSupported()) {
        removedPins.push("AIN0", "AIN1", "AIN2", "AIN3", "AIN4", "AIN5", "AIN6", "AIN7");
    }

    return [
        {
            name: interfaceName + "_pinmux",
            displayName: interfaceName + " Pinmux",
            moduleName: "/drivers/pinmux/wrappers/ADC",
            collapsed: false,
            args: {
                removedPins: JSON.stringify(removedPins),
                $name: inst.$name + "_pinmux",
            }
        },
        {
            name: interfaceName,
            moduleName: "/drivers/pinmux/peripheral",
            collapsed: true,
            args: { interfaceName, $name: inst.$name + "_legacy" }
        },
    ];
}

function getInterfaceName(instance) {
    return "ADC";
}

function getPeripheralPinNames(instance) {

    let pinNames = [];

    if(soc.isPinmuxSupported()){
        pinNames.push("AIN0", "AIN1", "AIN2", "AIN3", "AIN4", "AIN5", "AIN6", "AIN7");
    }
    if(soc.getExtTriggerNum() === 1){

        pinNames.push("EXT_TRIGGER");
    }

    if(soc.getExtTriggerNum() === 2){

        pinNames.push("EXT_TRIGGER0", "EXT_TRIGGER1");

    }

    return pinNames;
}

function getClockEnableIds(instance) {
    let instConfig = getInstanceConfig(instance);
    return instConfig.clockIds;
}

function validate(instance, report) {
    /* None. Verified by SYSCFG based on selected pin */
}

let adc_module_name = "/drivers/adc/adc";

let soc = system.getScript(`/drivers/adc/soc/adc_${common.getSocName()}`);

let adc_module = {
    displayName: "ADC",
    templates: {
        "/drivers/system/system_config.h.xdt": {
            driver_config: "/drivers/adc/templates/adc.h.xdt",
            moduleName: adc_module_name,
        },
        "/drivers/system/system_config.c.xdt": {
                driver_init: "/drivers/adc/templates/adc_init.c.xdt",
                moduleName: adc_module_name,
        },
        "/drivers/system/power_clock_config.c.xdt": {
            moduleName: adc_module_name,
        },
        "/drivers/pinmux/pinmux_config.c.xdt": {
            moduleName: adc_module_name,
        },
    },
    defaultInstanceName: "CONFIG_ADC",
    validate: validate,
    modules: function(instance) {
        return [{
            name: "system_common",
            moduleName: "/system_common",
        }]
    },

    config: [
        {
            name: "clkSource",
            displayName: "Input Clock Source",
            default: (soc.getAdcClockSourceConfigArr() ? soc.getAdcClockSourceConfigArr()[0].name : ""),
            options: (soc.getAdcClockSourceConfigArr() ? soc.getAdcClockSourceConfigArr() : [{name:""},]),
            hidden: (soc.getAdcClockSourceConfigArr() ? false : true),
        },
    ],

    getInstanceConfig,
    moduleInstances,
    getInterfaceName,
    getClockEnableIds,
    getPeripheralPinNames,
};

exports = adc_module;
