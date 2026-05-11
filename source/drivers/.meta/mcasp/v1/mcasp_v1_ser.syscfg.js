
let common = system.getScript("/common");
let soc = system.getScript(`/drivers/mcasp/soc/mcasp_${common.getSocName()}`);

function getConfigArr() {
    return soc.getConfigArr();
}

function getInstanceConfig(moduleInstance) {
    let pinmuxChild = moduleInstance[getInterfaceName(moduleInstance)+"_pinmux"];
    if (!pinmuxChild || !pinmuxChild.peripheral || !pinmuxChild.peripheral.$solution) {
        /* Peripheral not yet assigned (e.g. during initial validation). Return
         * a safe default so validate() can still run without crashing. */
        return { numSerializers: 16, ...moduleInstance };
    }
    let solution = pinmuxChild.peripheral.$solution;
    let configArr = getConfigArr();
    let config = configArr.find( o => o.name === solution.peripheralName);

     return {
        ...config,
        ...moduleInstance,
     };
};

function getParentInstanceConfig(moduleInstance) {
    let configArr = getConfigArr();
    let pinmuxChild = moduleInstance["MCASP_pinmux"];
    if (!pinmuxChild || !pinmuxChild.peripheral || !pinmuxChild.peripheral.$solution) {
        /* Peripheral not yet assigned (e.g. during initial validation). Return
         * a safe default so validate() can still run without crashing. */
        return { numSerializers: 16, ...moduleInstance };
    }
    let solution = pinmuxChild.peripheral.$solution;
    let config = configArr.find( o => o.name === solution.peripheralName);
    return {
        ...config,
        ...moduleInstance,
     };
};

function getInterfaceName(inst) {
    return "MCASP";
}

function moduleInstances(inst) {
    let modInstances = [];
    let interfaceName = getInterfaceName(inst);
    const serNum = _.clamp(inst.serNum, 0, 15);

    /* Remove all pins except the specific AXR pin for this serializer */
    let removedPins = ["AFSX", "ACLKX", "AFSR", "ACLKR"];
    for (let i = 0; i <= 15; i++) {
        if (i !== serNum) removedPins.push("AXR" + i);
    }

    modInstances.push({
        name: interfaceName + "_pinmux",
        displayName: interfaceName + " Pinmux",
        moduleName: "/drivers/pinmux/wrappers/MCASP_ser",
        collapsed: false,
        args: {
            useCases: "MCASP_0",
            removedPins: JSON.stringify(removedPins),
            forcedUsedPins: JSON.stringify(["AXR" + serNum]),
            $name: inst.$name + "_pinmux",
        },
    });

    /* Legacy shim — intercepts $assignAllowConflicts from old .syscfg files
     * (which set mcaspSer[N].MCASP.$assignAllowConflicts). Without this shim
     * the assignment hits the pinmuxRequirements interface directly and triggers
     * a "Resource conflict" warning. The shim absorbs it silently. */
    modInstances.push({
        name: interfaceName,
        moduleName: "/drivers/pinmux/peripheral",
        collapsed: true,
        args: { interfaceName: interfaceName, $name: inst.$name + "_legacy" },
    });

    return modInstances;
}

let mcasp_ser_module_name = "/drivers/mcasp/v1/mcasp_v1_ser";

let mcasp_ser_module = {
    displayName: "MCASP Serializer Configuration",
    defaultInstanceName: "CONFIG_MCASP_SER",
    templates: {
        "/drivers/pinmux/pinmux_config.c.xdt": {
            moduleName: mcasp_ser_module_name,
        },
    },
    config: [
        /*  serializer number */
        {
            name: "serNum",
            displayName: "Serializer Number",
            default: 0,
            description: "Serializer Number",
            displayFormat: "dec",
        },
        /*  Transmit/Receive Config */
        {
            name: "dataDir",
            displayName: "Data Direction",
            description: "Data Direction Transmit/Receive",
            default: "Transmit",
            options: [
                { name: "Transmit", displayName: "Transmit"},
                { name: "Receive", displayName: "Receive"},
            ],
        },
        {
            name: "interfaceName",
            default: "MCASP",
            hidden: true,
        },
        {
            name: "enableLoopback",
            default: true,
            hidden: true,
        },
    ],
    validate : validate,
    moduleInstances,
    getInstanceConfig,
    getParentInstanceConfig,
    getInterfaceName,
};

/*
 *  ======== validate ========
 */
function validate(inst, report) {
    let parent = inst.$ownedBy;
    let parentInstConfig = getParentInstanceConfig(parent);
    common.validate.checkNumberRange(inst, report, "serNum", 0, Number(parentInstConfig.numSerializers -1), "dec");
}

exports = mcasp_ser_module;
