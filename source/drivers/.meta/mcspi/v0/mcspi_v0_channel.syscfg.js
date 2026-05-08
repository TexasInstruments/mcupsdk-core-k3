
let common = system.getScript("/common");

function getInstanceConfig(moduleInstance) {
    let csNum = 0;
    let parent = moduleInstance.$ownedBy;
    if (parent && parent.mcspiChannel) {
        let myIndex = parent.mcspiChannel.indexOf(moduleInstance);
        if (myIndex >= 0) {
            let activeCsLines = [0,1,2,3]
                .map(i => parent["ch" + i + "CsLine"])
                .filter(csLine => csLine && csLine !== "none");
            if (myIndex < activeCsLines.length)
                csNum = parseInt(activeCsLines[myIndex]);
        }
    }
    return {
        ...moduleInstance,
        cs: csNum,
    };
};

let mcspi_ch_module = {
    displayName: "MCSPI Channel Configuration",
    defaultInstanceName: "CONFIG_MCSPI_CH",
    config: [
        /* Channel attributes */
        {
            name: "frameFormat",
            displayName: "Frame Format",
            default: "POL0_PHA0",
            options: [
                {
                    name: "POL0_PHA0",
                    displayName: "Mode 0 (POL0 PHA0)"
                },
                {
                    name: "POL0_PHA1",
                    displayName: "Mode 1 (POL0 PHA1)"
                },
                {
                    name: "POL1_PHA0",
                    displayName: "Mode 2 (POL1 PHA0)"
                },
                {
                    name: "POL1_PHA1",
                    displayName: "Mode 3 (POL1 PHA1)"
                },
            ],
            description: "Data frame formats",
            longDescription:
`POL0 = SPICLK is held low during the INACTIVE state\n
POL1 = SPICLK is held high during the INACTIVE state\n
PHA0 = Data are latched on odd-numbered edges of SPICLK\n
PHA1 = Data are latched on even-numbered edges of SPICLK`,
        },
        {
            name: "bitRate",
            displayName: "Clock Frequency (Hz)",
            default: 1000000,
            description: "MCSPI bit rate in Hz",
        },
        {
            name: "csPolarity",
            displayName: "Chip-select Polarity",
            default: "LOW",
            options: [
                {
                    name: "LOW",
                    displayName: "Low"
                },
                {
                    name: "HIGH",
                    displayName: "High"
                },
            ],
            description: "Polarity of the chip select signal",
        },
        /* Advanced parameters */
        {
            name: "advanced",
            displayName: "Show Advanced Channel Config",
            default: false,
            onChange: function(inst, ui) {
                if (inst.advanced == true) {
                    ui.slvCsSelect.hidden = false;
                    ui.startBitEnable.hidden = false;
                    ui.startBitPolarity.hidden = false;
                    ui.csIdleTime.hidden = false;
                    ui.defaultTxData.hidden = false;
                }
                else {
                    ui.slvCsSelect.hidden = true;
                    ui.startBitEnable.hidden = true;
                    ui.startBitPolarity.hidden = true;
                    ui.csIdleTime.hidden = true;
                    ui.defaultTxData.hidden = true;
                }
                /* startBitPolarity applicable only when start bit is enabled */
                if ((inst.advanced == true) &&
                    (inst.startBitEnable == true)) {
                    ui.startBitPolarity.hidden = false;
                }
                else {
                    ui.startBitPolarity.hidden = true;
                }
            },
        },
        {
            name: "slvCsSelect",
            displayName: "Slave Chip-select",
            default: 0,
            hidden: true,
            description: "Slave select signal detection. Applicable for Channel 0 and in slave mode only",
            //TODO: Hide for master mode
        },
        {
            name: "startBitEnable",
            displayName: "Start Bit Enable",
            default: false,
            hidden: true,
            description: "Start bit D/CX added before SPI transfer. Polarity is defined by start bit level",
            onChange: function(inst, ui) {
                /* startBitPolarity applicable only when start bit is enabled */
                if ((inst.advanced == true) &&
                    (inst.startBitEnable == true)) {
                    ui.startBitPolarity.hidden = false;
                }
                else {
                    ui.startBitPolarity.hidden = true;
                }
            },
        },
        {
            name: "startBitPolarity",
            displayName: "Start Bit Polarity",
            default: "LOW",
            hidden: true,
            options: [
                {
                    name: "LOW",
                    displayName: "Low"
                },
                {
                    name: "HIGH",
                    displayName: "High"
                },
            ],
            description: "Start-bit polarity used when startBitEnable is TRUE",
        },
        {
            name: "csIdleTime",
            displayName: "Chip-select TCS",
            default: 0,
            hidden: true,
            description: "Chip select time control in clock cycles",
            longDescription:
`0 = 0.5 clock cycles delay\n
1 = 1.5 clock cycles delay\n
2 = 2.5 clock cycles delay\n
3 = 3.5 clock cycles delay`,
        },
        {
            name: "defaultTxData",
            displayName: "Default TX Data",
            default: 0x00000000,
            hidden: true,
            description: "TX data to transmit when TX buffer pointer is NULL. The actual data that is transmitted depends on the Data Frame Size field",
            displayFormat: "hex",
        },
        {
            name: "interfaceName",
            default: "SPI",
            hidden: true,
        },
        {
            name: "pinMode",
            default: 4,
            hidden: true,
        },
    ],
    validate : validate,
    moduleInstances: (inst) => {
        /* Deprecated sub-modules to absorb old CSn/MCU_CSn.$suggestSolution
         * from legacy .syscfg files. The custom module forwards the old pad
         * suggestion to the wrapper's CS pin and sets the parent's CS line. */
        let pinName = inst.interfaceName.includes("MCU_") ? "MCU_CSn" : "CSn";
        return [{
            name: pinName,
            moduleName: "/drivers/mcspi/mcspi_cs_legacy",
            collapsed: true,
            args: {},
        }];
    },
    getInstanceConfig,
};

/*
 *  ======== validate ========
 */
function validate(inst, report) {

    /* Divider can go up to 4096. 12207 = 50MHz(functional clk)/4096 */
    common.validate.checkNumberRange(inst, report, "bitRate", 12207, 50000000, "dec");
    common.validate.checkNumberRange(inst, report, "slvCsSelect", 0, 3, "dec");
    common.validate.checkNumberRange(inst, report, "csIdleTime", 0, 3, "dec");
    common.validate.checkNumberRange(inst, report, "defaultTxData", 0, 0xFFFFFFFF, "hex");
}

exports = mcspi_ch_module;
