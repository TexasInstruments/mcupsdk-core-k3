let common = system.getScript("/common");
let hwi = system.getScript("/kernel/dpl/hwi.js");

function getConfigArr() {
    return system.getScript(`/drivers/usb/soc/usb_${common.getSocName()}`).getConfigArr();
}

function getInstanceConfig(moduleInstance) {
    let configArr = getConfigArr();
    // USB has fixed instance (USB0), no pinmux solution needed
    let config = configArr[0]; // Get first (and only) config

    return {
        ...config,
        ...moduleInstance,
    };
}

function getClockEnableIds(inst) {
    if(common.isDMWithBootSupported() && inst.addedByBootloader) {
        return;
    }
    let instConfig = getInstanceConfig(inst);
    return instConfig.clockIds;
}

function getClockFrequencies(inst) {
    if(common.isDMWithBootSupported() && inst.addedByBootloader) {
        return;
    }
    let instConfig = getInstanceConfig(inst);
    return instConfig.clockFrequencies;
}

let usb_module_name = "/drivers/usb/usb";

let usb_module = {
    displayName: "USB",
    templates: {
        "/drivers/system/system_config.c.xdt": {
            driver_config: "/drivers/usb/templates/usb_config.c.xdt",
            driver_init: "/drivers/usb/templates/usb_init.c.xdt",
            driver_deinit: "/drivers/usb/templates/usb_deinit.c.xdt",
        },
        "/drivers/system/system_config.h.xdt": {
            driver_config: "/drivers/usb/templates/usb.h.xdt",
        },
        "/drivers/system/drivers_open_close.c.xdt": {
            driver_open_close_config: "/drivers/usb/templates/usb_open_close_config.c.xdt",
            driver_open: "/drivers/usb/templates/usb_open.c.xdt",
            driver_close: "/drivers/usb/templates/usb_close.c.xdt",
        },
        "/drivers/system/drivers_open_close.h.xdt": {
            driver_open_close_config: "/drivers/usb/templates/usb_open_close.h.xdt",
        },
        "/drivers/system/power_clock_config.c.xdt": {
            moduleName: usb_module_name,
        },
    },
    maxInstances: getConfigArr().length,
    defaultInstanceName: "CONFIG_USB",
    config: [
        {
            name: "transferMode",
            displayName: "Transfer Mode",
            default: "USB_MODE_DEVICE",
            options: [
                {
                    name: "USB_MODE_DEVICE",
                    displayName: "Device Mode"
                },
            ],
            description: "USB transfer mode",
        },
        {
            name: "usbStack",
            displayName: "USB Stack",
            default: "TINYUSB",
            options: [
                {
                    name: "TINYUSB",
                    displayName: "TinyUSB"
                },
                {
                    name: "NONE",
                    displayName: "None"
                },
            ],
            description: "Select USB middleware stack for device class support",
        },
        {
            name: "speed",
            displayName: "USB Speed",
            default: "USB_SPEED_HIGH",
            options: [
                {
                    name: "USB_SPEED_HIGH",
                    displayName: "High Speed (480 Mbps)"
                },
            ],
            description: "USB speed configuration",
        },
        {
            name: "deviceDescriptors",
            displayName: "USB Device Descriptors",
            collapsed: false,
            config: [
                {
                    name: "vendorId",
                    displayName: "Vendor ID (VID)",
                    default: "0x0451",
                    description: "USB Vendor ID (Texas Instruments: 0x0451)",
                },
                {
                    name: "productId",
                    displayName: "Product ID (PID)",
                    default: "0x6165",
                    description: "USB Product ID",
                },
                {
                    name: "deviceVersion",
                    displayName: "Device Version (BCD)",
                    default: "0x0100",
                    description: "Device release number in binary-coded decimal (BCD) format (e.g., 0x0100 = v1.0)",
                },
                {
                    name: "numConfigurations",
                    displayName: "Number of Configurations",
                    default: 1,
                    description: "Number of possible configurations (typically 1)",
                },
            ]
        },
        {
            name: "stringDescriptors",
            displayName: "USB String Descriptors",
            collapsed: false,
            config: [
                {
                    name: "manufacturer",
                    displayName: "Manufacturer",
                    default: "Texas Instruments, Inc.",
                    description: "Manufacturer string descriptor",
                },
                {
                    name: "serialNumber",
                    displayName: "Serial Number",
                    default: "01.00.00.01",
                    description: "Serial number string descriptor",
                },
                {
                    name: "product",
                    displayName: "Product Name",
                    default: "AM275x",
                    description: "Product string descriptor",
                },
            ]
        },
        {
            name: "enableInterrupt",
            displayName: "Enable Interrupt",
            default: true,
            readOnly: true,
            description: "Enable USB interrupts",
        },
        {
            name: "intrPriority",
            displayName: "Interrupt Priority",
            default: 4,
            description: `Interrupt Priority: 0 (highest) to ${hwi.getHwiMaxPriority()} (lowest)`,
        },
    ],
    validate: validate,
    moduleInstances: addModuleInstances,
    moduleStatic: {
        modules: function(inst) {
            return [{
                name: "system_common",
                moduleName: "/system_common",
            }]
        },
    },
    getClockEnableIds,
    getClockFrequencies,
    getInstanceConfig,
};

function addModuleInstances(inst) {
    let modInstances = new Array();

    // Automatically add TinyUSB middleware module when TinyUSB stack is selected
    if (inst.usbStack === "TINYUSB") {
        modInstances.push({
            name: "tinyusb",
            displayName: "TinyUSB Stack Configuration",
            description: "TinyUSB middleware stack - Configure Device Classes",
            moduleName: '/middleware/tinyusb/tinyusb',
            collapsed: false,
        });
    }

    return modInstances;
}

function validate(inst, report) {
    common.validate.checkSameInstanceName(inst, report);
    common.validate.checkNumberRange(inst, report, "intrPriority", 0, hwi.getHwiMaxPriority(), "dec");

}

if(common.isDMWithBootSupported()) {
        usb_module.config.push(common.getDMWithBootConfig());
    }

exports = usb_module;
