let common = system.getScript("/common");
let soc    = system.getScript(`/drivers/mmcsd/soc/mmcsd_${common.getSocName()}`);

function getConfigArr() {
	return soc.getConfigArr();
}

function getInstanceConfig(moduleInstance) {
    let interfaceName = getInterfaceName(moduleInstance);
    let configArr = getConfigArr();
    let config = configArr.find(o => o.name === interfaceName);
    config.clockFrequencies[0].clkRate = moduleInstance.inputClkFreq;
    return {
        ...config,
        ...moduleInstance,
    };
}

function getOperatingMode(inst) {

    if(inst.cardType == "EMMC")
    {
        switch(inst.modeSelectEMMC)
        {
            default:
            case "HS200":
                return "MMCSD_SUPPORT_MMC_DS | MMCSD_SUPPORT_MMC_HS200";
                break;
            case "DDR50":
                return "MMCSD_SUPPORT_MMC_DS | MMCSD_SUPPORT_MMC_HS_DDR";
                break;
            case "SDR50":
                return "MMCSD_SUPPORT_MMC_DS | MMCSD_SUPPORT_MMC_HS_SDR";
                break;
            case "HS400":
                return "MMCSD_SUPPORT_MMC_DS | MMCSD_SUPPORT_MMC_HS400";
                break;
        }
    }else if(inst.cardType == "SD")
    {
        switch(inst.modeSelectSD)
        {
            default:
                return "MMCSD_SUPPORT_SD_DS | MMCSD_SUPPORT_SD_HS";
                break;
        }
    }else if(inst.cardType == "NO_DEVICE")
    {
        switch(inst.modeSelectEMMC)
        {
            default:
                return "MMCSD_SUPPORT_MMC_DS | MMCSD_SUPPORT_MMC_HS_SDR";
                break;
        }
    }

}

function moduleInstances(inst) {
    let interfaceName = getInterfaceName(inst);
    let configArr = getConfigArr();
    let config = configArr.find(c => c.name === interfaceName);

    if (config && config.phyType === "MMCSD_PHY_TYPE_HW_PHY") {
        /* HW_PHY: hardware controls pads, no pinmux needed.
         * Legacy shim absorbs old $suggestSolution to prevent load errors.
         * No interfaceName passed — shim's guards exit immediately. */
        return [{
            name: interfaceName,
            moduleName: "/drivers/pinmux/peripheral",
            collapsed: true,
            args: { $name: inst.$name + "_legacy" }
        }];
    }

    /* SW_PHY: create peripheral module + legacy shim */
    const useCaseMap = { "MMC0": "8-bit", "MMC1": "4-bit SD" };
    const useCaseDesc = useCaseMap[interfaceName];
    const useCaseArgs = useCaseDesc
        ? { useCases: common.getUseCaseByDescription(interfaceName, useCaseDesc) }
        : {};

    /* MMC1 uses a wrapper to match legacy pinmuxRequirements behaviour:
     *   - SDCD forced required (optional in device data, always required before)
     *   - SDWP removed       (never included in legacy pinmuxRequirements)
     * MMC0 (eMMC): SDCD and SDWP are in the "8-bit" use case device data but were
     *   never included in legacy pinmuxRequirements (eMMC has no card detect/WP).
     * MMC (AM275x eMMC): no use cases in device data; all pins default included.
     *   Remove MMC_SDCD and MMC_SDWP — eMMC has no card detect/WP. */
    const peripheralModuleMap = { "MMC0": "/drivers/pinmux/wrappers/MMC0", "MMC1": "/drivers/pinmux/wrappers/MMC1", "MMC": "/drivers/pinmux/wrappers/MMC" };
    const peripheralModuleName = peripheralModuleMap[interfaceName]
        || `/ti/peripherals/${interfaceName}`;
    /* eMMC CMD/DAT0: device data use case locks pull-up (read-only); legacy
     * pinmuxRequirements used no pull. Force no pull to keep legacy behaviour. */
    const forcedPinsArgs = (interfaceName === "MMC1")
        ? { forcedUsedPins: JSON.stringify(["SDCD"]), removedPins: JSON.stringify(["SDWP"]) }
        : (interfaceName === "MMC0")
        ? { removedPins: JSON.stringify(["SDCD", "SDWP"]),
            pinDefaults: JSON.stringify({ CMD: { pu_pd: "nopull" }, DAT0: { pu_pd: "nopull" } }) }
        : (interfaceName === "MMC")
        ? { removedPins: JSON.stringify(["MMC_SDCD", "MMC_SDWP"]),
            pinDefaults: JSON.stringify({ MMC_CMD: { pu_pd: "nopull" }, MMC_DAT0: { pu_pd: "nopull" } }) }
        : {};

    return [
        {
            name: interfaceName + "_pinmux",
            displayName: interfaceName + " Pinmux",
            moduleName: peripheralModuleName,
            collapsed: false,
            args: { ...useCaseArgs, ...forcedPinsArgs, $name: inst.$name + "_pinmux" }
        },
        {
            name: interfaceName,
            moduleName: "/drivers/pinmux/peripheral",
            collapsed: true,
            args: {
                interfaceName,
                ...useCaseArgs,
                ...(forcedPinsArgs.pinDefaults ? { pinDefaults: forcedPinsArgs.pinDefaults } : {}),
                $name: inst.$name + "_legacy"
            }
        },
    ];
}

function getInterfaceName(inst) {
	return inst.moduleSelect;
}

function getClockEnableIds(inst) {

    if(common.isDMWithBootSupported()){
        if(inst.addedByBootloader){
            return ;
        }
    }

    let instConfig = getInstanceConfig(inst);
    return instConfig.clockIds;
}

function getClockFrequencies(inst) {

    if(common.isDMWithBootSupported()){
        if(inst.addedByBootloader){
            return ;
        }
    }

    let instConfig = getInstanceConfig(inst);
    return instConfig.clockFrequencies;
}

function getSBLClockEnableIds(inst) {
    if(common.isDMWithBootSupported()){
        if(inst.addedByBootloader){
            let instConfig = getInstanceConfig(inst);
            return instConfig.clockIds;
        }
    }

    return ;
}

function getSBLClockFrequencies(inst) {
    if(common.isDMWithBootSupported()){
        if(inst.addedByBootloader){
            let instConfig = getInstanceConfig(inst);
            return instConfig.clockFrequencies;
        }
    }

    return ;
}

let mmcsd_module_name = "/drivers/mmcsd/mmcsd";

let mmcsd_module = {
	displayName: "MMCSD",

	templates: {
		"/drivers/system/system_config.c.xdt": {
			driver_config: "/drivers/mmcsd/templates/mmcsd_config.c.xdt",
			driver_init: "/drivers/mmcsd/templates/mmcsd_init.c.xdt",
			driver_deinit: "/drivers/mmcsd/templates/mmcsd_deinit.c.xdt",
		},
		"/drivers/system/system_config.h.xdt": {
			driver_config: "/drivers/mmcsd/templates/mmcsd.h.xdt",
		},
		"/drivers/system/drivers_open_close.c.xdt": {
            driver_open_close_config: "/drivers/mmcsd/templates/mmcsd_open_close_config.c.xdt",
            driver_open: "/drivers/mmcsd/templates/mmcsd_open.c.xdt",
            driver_close: "/drivers/mmcsd/templates/mmcsd_close.c.xdt",
        },
        "/drivers/system/drivers_open_close.h.xdt": {
            driver_open_close_config: "/drivers/mmcsd/templates/mmcsd_open_close.h.xdt",
        },
        "/drivers/pinmux/pinmux_config.c.xdt": {
            moduleName: mmcsd_module_name,
        },
        "/drivers/system/power_clock_config.c.xdt": {
            moduleName: mmcsd_module_name,
        },
	},
	maxInstances: getConfigArr().length,
	defaultInstanceName: "CONFIG_MMCSD",
	validate: validate,
	config: getConfigurables(),
	getInstanceConfig,
	moduleInstances,
	getInterfaceName,
	getClockEnableIds,
	getClockFrequencies,
    getOperatingMode,
    getSBLClockEnableIds,
    getSBLClockFrequencies,
};

function getConfigurables()
{
    let config = [];

    config.push(
        {
            name: "moduleSelect",
            displayName: "MMCSD Module",
            longDescription: "Select the MMC port to which the card is connected to in the schematics. As per the device datasheet, the MMC0 port is compliant to the eMMC cards while the MMC1/2 ports are compliant to the SD/SDIO devices. Only MMC0/1 ports and eMMC/SD cards are supported. On TI EVMs, the eMMC card is connected to the MMC0 port and the SD card is connected to the MMC1 port.",
            default: "MMC0",
            options: [
                { name: "MMC0" },
                { name: "MMC1" },
            ],
            onChange: function (inst, ui) {
                if(inst.moduleSelect == "MMC0") {
                    inst.cardType = "EMMC";
                    ui.modeSelectEMMC.hidden = false;
                    ui.modeSelectSD.hidden = true;
                    ui.ControllerdriveStrength.hidden = false;
                    ui.EMMCdriveStrength.hidden = false;
                } else {
                    inst.cardType = "SD";
                    ui.modeSelectSD.hidden = false;
                    ui.modeSelectEMMC.hidden = true;
                    ui.ControllerdriveStrength.hidden = true;
                    ui.EMMCdriveStrength.hidden = true;
                }
            },
        },
        {
            name: "cardType",
            displayName: "Card Type",
            description: "Select the card type. Select NO_DEVICE for the driver to assume no card is connected to the selected MMCSD module.",
            default: "EMMC",
            options: [
                { name: "EMMC" },
                { name: "SD" },
                { name: "NO_DEVICE" },
            ],
        },
        {
            name: "modeSelectEMMC",
            displayName: "EMMC Operating Mode",
            description: "Select the operating mode for EMMC",
            default: soc.getDefaultOperatingModeEMMC().name,
            options: soc.getOperatingModesEMMC(),
            hidden : false,
            onChange: function(inst, ui) {
                if(soc.getVddCoreVoltageOptions) {
                    ui.vddCore.hidden = (inst.modeSelectEMMC !== "HS400");
                }
            },
        },
        {
            name: "vddCore",
            displayName: "VDD Core Voltage",
            description: "Select VDD core voltage of the board. Affects OTAPDLYSEL for HS400 mode.",
            default: soc.getVddCoreVoltageOptions ?
                soc.getDefaultVddCoreVoltage().name : "MMCSD_VDD_CORE_0_85V",
            options: soc.getVddCoreVoltageOptions ?
                soc.getVddCoreVoltageOptions() :
                [{ name: "MMCSD_VDD_CORE_0_85V", displayName: "0.85V" }],
            hidden: !soc.getVddCoreVoltageOptions,
        },
        {
            name: "modeSelectSD",
            displayName: "SD Operating Mode",
            description: "Select the operating mode for SD",
            default: soc.getDefaultOperatingModeSD().name,
            options: soc.getOperatingModesSD(),
            hidden: true,
        },
        {
            name: "inputClkFreq",
            displayName: "Input Clock Frequency (Hz)",
            description: "Set the input clock frequency based on the selected speed mode.",
            default: soc.getDefaultConfig().inputClkFreq,
        },
        {
            name: "EMMCdriveStrength",
            displayName: "EMMC Drive Strength",
            description: "Set the drive strength of the EMMC device.",
            default: soc.getDefaultDriveStrengthEMMC().name,
            options: soc.getDriveStrengthEMMC(),
            hidden: false,
        },
        {
            name: "ControllerdriveStrength",
            displayName: "EMMC Controller Drive Strength",
            description: "Set the drive strength of the host controller.",
            default: soc.getDefaultDriveStrengthController().name,
            options: soc.getDriveStrengthController(),
            hidden: false,
        },
        {
            name: "intrEnable",
            displayName: "Interrupt Mode Enable",
            description: "NOT tested, DO NOT USE",
            default: false,
            hidden: true,
        },
        {
            name: "dmaEnable",
            displayName: "DMA Enable",
            description: "Check the box if the DMA is to be enabled. The DMA here is the MMCSD module's integrated DMA.",
            default: true,
            hidden: true,
        },
    )

    if(common.isDMWithBootSupported())
    {
        config.push(common.getDMWithBootConfig());
    }

    if(system.deviceData.device === "AM275x"){
        config = config.filter((ele) => ele.name !== "moduleSelect")
        config.push(
            {
                name: "moduleSelect",
                displayName: "Select MMCSD Module",
                default: "MMC",
                options: [
                    { name: "MMC" },
                ],
                onChange: function (inst, ui) {
                    if(inst.moduleSelect == "MMC") {
                        inst.cardType = "EMMC";
                        ui.modeSelectEMMC.hidden = false;
                        ui.modeSelectSD.hidden = true;
                    } else {
                        inst.cardType = "SD";
                        ui.modeSelectSD.hidden = false;
                        ui.modeSelectEMMC.hidden = true;
                    }
                },
            },
        )
    }

    return config;
}

function validate(inst, report) {

}

exports = mmcsd_module;