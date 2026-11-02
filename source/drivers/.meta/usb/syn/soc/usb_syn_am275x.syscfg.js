
let common = system.getScript("/common");

const usb_config_r5fss = [
    {
        name              : "USB0",
        baseAddr          : "CSL_USB0_VBP2AHB_WRAP_CONTROLLER_VBP_USB3_CORE_CAP_BASE",
        phyBaseAddr       : "CSL_USB0_PHY2_BASE",
        wrapperBaseAddr   : "CSL_USB0_MMR_MMRVBP_USB2SS_CFG_BASE",
        tisciDevId        : "TISCI_DEV_USB0",
        tisciClkBus       : "TISCI_DEV_USB0_BUS_CLK",
        tisciClkPhyRef    : "TISCI_DEV_USB0_USB2_REFCLOCK_CLK",
        intrNum           : 220,
        evntNum           : 0,
        intrPriority      : 4,
        clockIds          : [ "TISCI_DEV_USB0", "TISCI_DEV_MAIN_USB0_ISO_VD" ],
        clockFrequencies  : [
            {
                moduleId: "TISCI_DEV_USB0",
                clkId   : "TISCI_DEV_USB0_BUS_CLK",
                clkRate : 250000000,
            },
            {
                moduleId: "TISCI_DEV_USB0",
                clkId   : "TISCI_DEV_USB0_USB2_REFCLOCK_CLK",
                clkRate : 25000000,
            },
        ],
    },
];

const usb_config_c75ss = [
    {
        name              : "USB0",
        baseAddr          : "CSL_USB0_VBP2AHB_WRAP_CONTROLLER_VBP_USB3_CORE_GBL_BASE",
        phyBaseAddr       : "CSL_USB0_PHY2_BASE",
        wrapperBaseAddr   : "CSL_USB0_MMR_MMRVBP_USB2SS_CFG_BASE",
        tisciDevId        : "TISCI_DEV_USB0",
        tisciClkBus       : "TISCI_DEV_USB0_BUS_CLK",
        tisciClkPhyRef    : "TISCI_DEV_USB0_USB2_REFCLOCK_CLK",
        intrNum           : 188,  /* CSLR_C7X256V0_CLEC_GIC_SPI_USB0_IRQ_0 */
        evntNum           : 220,  /* USB_IRQ_NUM for CLEC mapping */
        intrPriority      : 4,
        clockIds          : [ "TISCI_DEV_USB0" ],
        clockFrequencies  : [
            {
                moduleId: "TISCI_DEV_USB0",
                clkId   : "TISCI_DEV_USB0_BUS_CLK",
                clkRate : 250000000,
            },
            {
                moduleId: "TISCI_DEV_USB0",
                clkId   : "TISCI_DEV_USB0_USB2_REFCLOCK_CLK",
                clkRate : 25000000,
            },
        ],
    },
];

function getConfigArr() {
    let cpu = common.getSelfSysCfgCoreName();

    /* C7X cores use different interrupt configuration */
    if(cpu.includes("c75ss")) {
        return usb_config_c75ss;
    }

    /* R5F cores (both main and wakeup) use same config */
    return usb_config_r5fss;
}

exports = {
    getConfigArr,
};
