
let common = system.getScript("/common");
let hwi = system.getScript("/kernel/dpl/hwi.js");
let soc = system.getScript(`/drivers/mcspi/soc/mcspi_${common.getSocName()}`);

function getConfigArr() {
    return system.getScript(`/drivers/mcspi/soc/mcspi_${common.getSocName()}`).getConfigArr();
}

function getInstanceConfig(moduleInstance) {
    let solution = moduleInstance[getInterfaceName(moduleInstance)+"_pinmux"].peripheral.$solution;
    let configArr = getConfigArr();
    let config = configArr.find(o => o.name === solution.peripheralName);

    return {
        ...config,
        ...moduleInstance,
    };
};

function getMaxChannels(inst) {
    if((inst.mode == "SINGLE_MASTER") || (inst.mode == "SLAVE")) {
        return 1;
    }
    else {
        return soc.getMaxChannels(inst);
    }
}

function getInterfaceName(inst) {

    if(inst.useMcuDomainPeripherals)
        return "MCU_SPI"

    return "SPI";
}

function getClockEnableIds(inst) {

    let instConfig = getInstanceConfig(inst);

    return instConfig.clockIds;
}

let mcspi_module_name = "/drivers/mcspi/mcspi";

let mcspi_module = {
    displayName: "MCSPI",

    templates: {
        "/drivers/system/system_config.c.xdt": {
            driver_config: "/drivers/mcspi/templates/mcspi_v0_config.c.xdt",
            driver_init: "/drivers/mcspi/templates/mcspi_init.c.xdt",
            driver_deinit: "/drivers/mcspi/templates/mcspi_deinit.c.xdt",
        },
        "/drivers/system/system_config.h.xdt": {
            driver_config: "/drivers/mcspi/templates/mcspi.h.xdt",
        },
        "/drivers/system/drivers_open_close.c.xdt": {
            driver_open_close_config: "/drivers/mcspi/templates/mcspi_v0_open_close_config.c.xdt",
            driver_open: "/drivers/mcspi/templates/mcspi_open.c.xdt",
            driver_close: "/drivers/mcspi/templates/mcspi_close.c.xdt",
        },
        "/drivers/system/drivers_open_close.h.xdt": {
            driver_open_close_config: "/drivers/mcspi/templates/mcspi_v0_open_close.h.xdt",
        },
        "/drivers/pinmux/pinmux_config.c.xdt": {
            moduleName: mcspi_module_name,
        },
        "/drivers/system/power_clock_config.c.xdt": {
            moduleName: mcspi_module_name,
        },
    },
    defaultInstanceName: "CONFIG_MCSPI",
    config: getConfigurables(),
    validate: validate,
    moduleInstances: moduleInstances,
    moduleStatic: {
        modules: function(inst) {
            return [{
                name: "system_common",
                moduleName: "/system_common",
            }]
        },
    },
    sharedModuleInstances: addModuleInstances,
    getInstanceConfig,
    getMaxChannels,
    getInterfaceName,
    getClockEnableIds,
};

function addModuleInstances(instance) {
    let modInstances = new Array();

    if(instance.intrEnable == "DMA") {
        modInstances.push({
            name: "udmaDriver",
            displayName: "UDMA Configuration",
            moduleName: "/drivers/udma/udma",
        });
    }

    return modInstances;
}

function getConfigurables()
{
    let config = [];

    config.push(
        {
            name: "mode",
            displayName: "Mode of Operation",
            default: "SINGLE_MASTER",
            options: [
                {
                    name: "SINGLE_MASTER",
                    displayName: "Single Master"
                },
                {
                    name: "MULTI_MASTER",
                    displayName: "Multi Master"
                },
                {
                    name: "SLAVE",
                    displayName: "Single Slave"
                },
            ],
            description: "Master/Slave or Single/Multi channel mode of operation",
            longDescription: `Single Master: The MCSPI instance is set to Controller mode and can be interfaced to a single peripheral.
                              Multi Master: The MCSPI instance is set to Controller mode and can be interfaced to multiple peripherals.
                              Single Slave: The MCSPI instance is set to Peripheral mode and can be interfaced to a Controller. `,
            onChange: function (inst, ui) {
                /* Init delay applicable only for single master mode */
                if((inst.advanced == true) &&
                   (inst.mode == "SINGLE_MASTER")) {
                    ui.initDelay.hidden = false;
                }
                else {
                    ui.initDelay.hidden = true;
                }
                /* 3/4 pin mode applicable only in single channel mode */
                if(inst.mode == "SINGLE_MASTER") {
                    ui.pinMode.hidden = false;
                }
                else {
                    ui.pinMode.hidden = true;
                    inst.pinMode = 4; /* 3-pin is only valid in SINGLE_MASTER; reset to avoid stale state */
                }
                /* CS line visibility: hide all in 3-pin, show extra slots in MULTI_MASTER */
                let isMulti = (inst.mode == "MULTI_MASTER");
                let hideCS = (inst.mode == "SINGLE_MASTER" && inst.pinMode === 3);
                ui.ch0CsLine.hidden = hideCS;
                ui.ch1CsLine.hidden = hideCS || !isMulti;
                ui.ch2CsLine.hidden = hideCS || !isMulti;
                ui.ch3CsLine.hidden = hideCS || !isMulti;
                if (!isMulti) {
                    inst.ch1CsLine = "none";
                    inst.ch2CsLine = "none";
                    inst.ch3CsLine = "none";
                }
            },
        },
        {
            name: "pinMode",
            displayName: "Pin Mode",
            default: 4,
            options: [
                {
                    name: 3,
                    displayName: "3 Pin Mode"
                },
                {
                    name: 4,
                    displayName: "4 Pin Mode"
                },
            ],
            description: "3 pin mode: Chip-select (CS) is not used and all related options to CS have no meaning. 4 pin mode: CS is used. This is selectable only in single channel mode",
            onChange: function (inst, ui) {
                ui.ch0CsLine.hidden = (inst.pinMode === 3);
            },
        },
        ...(() => {
            const csLineOptions = [
                { name: "none", displayName: "None" },
                { name: "0", displayName: "CS0" },
                { name: "1", displayName: "CS1" },
                { name: "2", displayName: "CS2" },
                { name: "3", displayName: "CS3" },
            ];
            function getDisabledCsOptions(inst, chIdx) {
                let taken = [0,1,2,3]
                    .filter(i => i !== chIdx && inst["ch" + i + "CsLine"] !== "none")
                    .map(i => inst["ch" + i + "CsLine"]);
                return csLineOptions
                    .filter(opt => taken.includes(opt.name))
                    .map(opt => ({ name: opt.name, reason: "Already used by another channel" }));
            }
            return [0, 1, 2, 3].map(i => ({
                name: "ch" + i + "CsLine",
                displayName: "Channel " + i + " CS Line",
                default: (i === 0) ? "0" : "none",
                hidden: (i > 0),
                options: csLineOptions,
                getDisabledOptions: (inst) => getDisabledCsOptions(inst, i),
                description: "Chip-select line for channel " + i + ". 'None' = channel not used.",
            }));
        })(),
        {
            name: "trMode",
            displayName: "TR Mode",
            default: "TX_RX",
            options: [
                {
                    name: "TX_RX",
                    displayName: "TX and RX"
                },
                {
                    name: "RX_ONLY",
                    displayName: "RX Only"
                },
                {
                    name: "TX_ONLY",
                    displayName: "TX Only"
                },
            ],
            description: "Configure channel for transmit/receive mode",
            longDescription: `When setting TX and RX, make sure both D0 and D1 lines are used.
                              When setting TX only, and if Input Select is D1, then set D0 as TX ENABLED.
                              If Input select is D0, then set D1 as TX ENABLED.
                              When setting RX only, and if Input Select is D1, then set D1 as TX DISABLED.
                              If Input select is D0, then set D0 as TX DISABLED.` ,
            onChange: function (inst, ui) {
                if(inst.trMode == "TX_RX") {
                    inst.txFifoTrigLevel = 16;
                    inst.rxFifoTrigLevel = 16;
                    ui.txFifoTrigLevel.hidden = false;
                    ui.rxFifoTrigLevel.hidden = false;
                }
                else if(inst.trMode == "TX_ONLY") {
                    inst.txFifoTrigLevel = 32;
                    inst.rxFifoTrigLevel = 1;
                    ui.txFifoTrigLevel.hidden = false;
                    ui.rxFifoTrigLevel.hidden = true;
                }
                else if(inst.trMode == "RX_ONLY") {
                    inst.txFifoTrigLevel = 1;
                    inst.rxFifoTrigLevel = 32;
                    ui.txFifoTrigLevel.hidden = true;
                    ui.rxFifoTrigLevel.hidden = false;
                }
            },
        },
        {
            name: "inputSelect",
            displayName: "Input Select",
            default: "1",
            options: [
                {
                    name: "0",
                    displayName: "D0"
                },
                {
                    name: "1",
                    displayName: "D1"
                },
            ],
            description: "Choose the CIPO/MISO line: Input select on D0/D1 line",
            longDescription: `If Input Select is selected as D0, and D0 is set as TX ENABLED, then this is an invalid combination.
                              Similarly, if Input Select is selected as D1, and D1 is set as TX ENABLED, then this is an invalid combination. `,
        },
        {
            name: "dpe0",
            displayName: "D0 TX Enable",
            default: "ENABLE",
            options: [
                {
                    name: "ENABLE",
                    displayName: "TX ENABLED"
                },
                {
                    name: "DISABLE",
                    displayName: "TX DISABLED"
                },
            ],
            description: "Transmission enable/disable for D0",
        },
        {
            name: "dpe1",
            displayName: "D1 TX Enable",
            default: "DISABLE",
            options: [
                {
                    name: "ENABLE",
                    displayName: "TX ENABLED"
                },
                {
                    name: "DISABLE",
                    displayName: "TX DISABLED"
                },
            ],
            description: "Transmission enable/disable for D1",
        },
        {
            name: "txFifoTrigLevel",
            displayName: "Fifo Trigger Level for TX",
            default: 16,
            hidden: false,
            description: "Fifo Trigger Level for TX",
            longDescription: `The value must be between 1 and 32. The trigger level must be in power of 2.
                              Recommended to set the trigger level to half the available FIFO. 
                              For every Tx Empty event, trigger level number of bytes are transmitted. 
                              If the trigger level is small the time spent in every ISR is small but number of interrupts are more. 
                              If the trigger level is large the time spent in every ISR is more but number of interrupts are less.` ,
        },
        {
            name: "rxFifoTrigLevel",
            displayName: "Fifo Trigger Level for RX",
            default: 16,
            hidden: false,
            description: "Fifo Trigger Level for RX",
            longDescription: `The value must be between 1 and 32. The trigger level must be in power of 2.
                              Recommended to set the trigger level to half the available FIFO.
                              For every Rx Full event, trigger level number of bytes are read from Rx Fifo.
                              If the trigger level is small the time spent in every ISR is small but number of interrupts are more.
                              If the trigger level is large the time spent in every ISR is more but number of interrupts are less.` ,
        },
        {
            name: "intrEnable", /* Did not change name to avoid interface break */
            displayName: "Operating Mode",
            default: "INTERRUPT",
            hidden: false,
            options: [
                {
                    name: "POLLED",
                    displayName: "Polled Mode"
                },
                {
                    name: "INTERRUPT",
                    displayName: "Interrupt Mode"
                },
                {
                    name: "DMA",
                    displayName: "DMA Mode"
                },
            ],
            onChange: function (inst, ui) {
                if(inst.intrEnable == "POLLED") {
                    ui.intrPriority.hidden = true;
                    ui.transferMode.hidden = true;
                    ui.transferTimeout.hidden = true;
                }
                if((inst.intrEnable == "INTERRUPT") || (inst.intrEnable == "DMA")) {
                    ui.intrPriority.hidden = false;
                    ui.transferMode.hidden = false;
                    ui.transferTimeout.hidden = false;
                }
            },
            description: "Driver Operating Mode. In case of DMA mode, Default TX Data feature is not supported"
        },
        {
            name: "intrPriority",
            displayName: "Interrupt Priority",
            default: 4,
            hidden: false,
            description: `Interrupt Priority: 0 (highest) to ${hwi.getHwiMaxPriority()} (lowest)`,
        },
        {
            name: "transferMode",
            displayName: "Transfer Mode",
            default: "BLOCKING",
            hidden: false,
            options: [
                {
                    name: "BLOCKING",
                    displayName: "Blocking"
                },
                {
                    name: "CALLBACK",
                    displayName: "Callback"
                },
            ],
            onChange: function (inst, ui) {
                if(inst.transferMode == "CALLBACK") {
                    ui.transferCallbackFxn.hidden = false;
                    if(inst.transferCallbackFxn == "NULL") {
                        /* Clear NULL entry as user need to provide a fxn */
                        inst.transferCallbackFxn = "";
                    }
                }
                else {
                    ui.transferCallbackFxn.hidden = true;
                    inst.transferCallbackFxn = "NULL";
                }
            },
            description: "This determines whether the driver operates synchronously or asynchronously",
        },
        {
            name: "transferCallbackFxn",
            displayName: "Transfer Callback",
            default: "NULL",
            hidden: true,
            description: "Transfer callback function when callback mode is selected",
        },
        {
            name: "transferTimeout",
            displayName: "Transfer Timeout",
            default: 0xFFFFFFFF,
            hidden: false,
            description: "Transfer timeout in system ticks. Provide 0xFFFFFFFF to wait forever",
            displayFormat: "hex",
        },
        /* Advanced parameters */
        {
            name: "advanced",
            displayName: "Show Advanced Config",
            default: false,
            onChange: function (inst, ui) {
                /* Init delay applicable only for single master mode */
                if((inst.advanced == true) &&
                   (inst.mode == "SINGLE_MASTER")) {
                    ui.initDelay.hidden = false;
                }
                else {
                    ui.initDelay.hidden = true;
                }
            },
        },
        /* Advance Instance attributes */
        {
            name: "initDelay",
            displayName: "Init Delay",
            default: "0",
            hidden: true,
            options: [
                {
                    name: "0",
                },
                {
                    name: "4",
                },
                {
                    name: "8",
                },
                {
                    name: "16",
                },
                {
                    name: "32",
                },
            ],
            description: "Initial delay for first transfer in bus clock cycles. Applicable only for single master mode",
        },
    )

    if(common.isMcuDomainSupported())
    {
        config.push(common.getUseMcuDomainPeripheralsConfig());
    }

    return config;
}
/*
 *  ======== validate ========
 */
function validate(inst, report) {
    common.validate.checkNumberRange(inst, report, "transferTimeout", 0x0, 0xFFFFFFFF, "hex");
    common.validate.checkValidCName(inst, report, "transferCallbackFxn");
    if((inst.transferMode == "CALLBACK") &&
        ((inst.transferCallbackFxn == "NULL") ||
            (inst.transferCallbackFxn == ""))) {
        report.logError("Callback function MUST be provided for callback transfer mode", inst, "transferCallbackFxn");
    }
    if ((inst.useMcuDomainPeripherals) &&
        (inst.intrEnable == "DMA")) {
        report.logError("DMA is not supported in MCU Domain", inst, "useMcuDomainPeripherals");
    }
    common.validate.checkNumberRange(inst, report, "intrPriority", 0, hwi.getHwiMaxPriority(), "dec");
    if (inst.trMode == "TX_RX") {
        common.validate.checkNumberRange(inst, report, "txFifoTrigLevel", 1, 32, "dec");
        common.validate.checkNumberRange(inst, report, "rxFifoTrigLevel", 1, 32, "dec");
    }
    if (inst.trMode == "TX_ONLY") {
        common.validate.checkNumberRange(inst, report, "txFifoTrigLevel", 1, 64, "dec");
    }
    if (inst.trMode == "RX_ONLY") {
        common.validate.checkNumberRange(inst, report, "rxFifoTrigLevel", 1, 64, "dec");
    }

    /* At least one CS line must be active in 4-pin mode */
    if (inst.pinMode !== 3) {
        let hasActiveCS = [0,1,2,3].some(i => inst["ch" + i + "CsLine"] !== "none");
        if (!hasActiveCS)
            report.logError("At least one CS line must be active in 4-pin mode", inst, "ch0CsLine");
    }

    /* Check for duplicate CS line assignments */
    let csUsed = new Map();
    for (let i = 0; i < 4; i++) {
        let val = inst["ch" + i + "CsLine"];
        if (val === "none") continue;
        if (csUsed.has(val))
            report.logError(`CS${val} is already used by Channel ${csUsed.get(val)}`, inst, "ch" + i + "CsLine");
        else
            csUsed.set(val, i);
    }

    /* Channel count must match active CS line count */
    let numActiveCS = [0,1,2,3]
        .filter(i => inst["ch" + i + "CsLine"] !== "none").length;
    let numChannels = inst.mcspiChannel ? inst.mcspiChannel.length : 0;
    if (numChannels > numActiveCS) {
        report.logError(`${numChannels} channel(s) configured but only ${numActiveCS} CS line(s) active. Remove extra channels or activate more CS lines.`, inst, "ch0CsLine");
    } else if (numChannels < numActiveCS) {
        report.logError(`${numActiveCS} CS line(s) active but only ${numChannels} channel(s) configured. Add channels or deactivate extra CS lines.`, inst, "ch0CsLine");
    }

    if (typeof system.getScript(`/drivers/mcspi/soc/mcspi_${common.getSocName()}`).validate != "undefined")
    {
        system.getScript(`/drivers/mcspi/soc/mcspi_${common.getSocName()}`).validate(inst, report);
    }
}

/*
 *  ======== moduleInstances ========
 */
function moduleInstances(inst) {
    let modInstances = new Array();
    let interfaceName = getInterfaceName(inst);

    /* --- Collect active CS lines from dropdowns --- */
    let csIndices = [0,1,2,3]
        .map(i => inst["ch" + i + "CsLine"])
        .filter(csLine => csLine !== "none")
        .map(csLine => parseInt(csLine));
    let numActiveChannels = csIndices.length;

    /* --- Channel config sub-modules (useArray sized to active count) --- */
    if (numActiveChannels > 0) {
        modInstances.push({
            name: "mcspiChannel",
            displayName: "MCSPI Channel Configuration",
            moduleName: '/drivers/mcspi/v0/mcspi_v0_channel',
            useArray: true,
            collapsed: false,
            maxInstanceCount: getMaxChannels(inst),
            minInstanceCount: 1,
            defaultInstanceCount: 1,
            args: {
                interfaceName: interfaceName,
                pinMode: inst.pinMode,
            },
        });
    }

    /* --- Pinmux: wrapper + legacy shim --- */
    let wrapperCsIndices = (inst.pinMode !== 3) ? csIndices : [];

    const wrapperMap = { "SPI": "/drivers/pinmux/wrappers/SPI",
                         "MCU_SPI": "/drivers/pinmux/wrappers/MCU_SPI" };

    modInstances.push({
        name: interfaceName + "_pinmux",
        displayName: interfaceName + " Pinmux",
        moduleName: wrapperMap[interfaceName],
        collapsed: false,
        args: {
            csIndices: JSON.stringify(wrapperCsIndices),
            $name: inst.$name + "_pinmux",
        },
    });
    modInstances.push({
        name: interfaceName,
        moduleName: "/drivers/pinmux/peripheral",
        collapsed: true,
        args: { interfaceName, $name: inst.$name + "_legacy" },
    });

    return (modInstances);
}

function getClockFrequencies(inst) {

    let instConfig = getInstanceConfig(inst);

    return instConfig.clockFrequencies;
}

function getModule()
{
    let module = mcspi_module;
    if(soc.isFrequencyDefined())
    {
        module.getClockFrequencies = getClockFrequencies;
    }
    return module;
}

exports = getModule();
