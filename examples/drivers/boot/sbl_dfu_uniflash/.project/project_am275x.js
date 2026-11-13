let path = require('path');

let device = "am275x";

const files = {
    common: [
        "usb_tinyusb_dcd.c",
        "tusb.c",
        "tusb_fifo.c",
        "usbd.c",
        "usbd_control.c",
        "dfu_device.c",
        "usb_descriptors.c",
        "main.c",
    ],
};

/* Relative to where the makefile will be generated
 * Typically at <example_folder>/<BOARD>/<core_os_combo>/<compiler>
 */
const filedirs = {
    common: [
        "..",
        "../../..",
        "$(MCU_PLUS_SDK_PATH)/source/drivers/usb/tinyusb/portable/am275x",
        "$(MCU_PLUS_SDK_PATH)/source/drivers/usb/tinyusb/tinyusb/src",
        "$(MCU_PLUS_SDK_PATH)/source/drivers/usb/tinyusb/tinyusb/src/common",
        "$(MCU_PLUS_SDK_PATH)/source/drivers/usb/tinyusb/tinyusb/src/device",
        "$(MCU_PLUS_SDK_PATH)/source/drivers/usb/tinyusb/tinyusb/src/class/dfu",
    ],
};

const libdirs_nortos = {
	common: [
        "${MCU_PLUS_SDK_PATH}/source/drivers/device_manager/rm_pm_hal/lib",
        "${MCU_PLUS_SDK_PATH}/source/drivers/device_manager/sciclient_direct/lib",
		"${MCU_PLUS_SDK_PATH}/source/kernel/nortos/lib",
		"${MCU_PLUS_SDK_PATH}/source/drivers/lib",
        "${MCU_PLUS_SDK_PATH}/source/board/lib",
	],
};

const libs_nortos_dm_r5f = {
	common: [
		"nortos.am275x.r5f.ti-arm-clang.${ConfigName}.lib",
		"drivers.am275x.wkup-r5f.ti-arm-clang.${ConfigName}.lib",
        "board.am275x.r5f.ti-arm-clang.${ConfigName}.lib",
        "sciclient_direct.am275x.wkup-r5f.ti-arm-clang.${ConfigName}.lib",
        "rm_pm_hal.am275x.wkup-r5f.ti-arm-clang.${ConfigName}.lib",
	],
};

const libs_prebuild_wkupr5f = {
    common: [
        "sciclient_direct.am275x.wkup-r5f.ti-arm-clang.${ConfigName}.lib",
        "rm_pm_hal.am275x.wkup-r5f.ti-arm-clang.${ConfigName}.lib",
    ]
};

const includes_nortos_wkupr5f = {
    common: [
        "${MCU_PLUS_SDK_PATH}/examples/drivers/boot/sbl_dfu_uniflash",
        "${MCU_PLUS_SDK_PATH}/source/drivers/usb/tinyusb/tinyusb/src",
        "${MCU_PLUS_SDK_PATH}/source/drivers/usb/tinyusb/tinyusb/src/common",
        "${MCU_PLUS_SDK_PATH}/source/drivers/usb/tinyusb/tinyusb/src/device",
        "${MCU_PLUS_SDK_PATH}/source/drivers/usb/tinyusb/tinyusb/src/class/dfu",
        "${MCU_PLUS_SDK_PATH}/source/drivers/usb/tinyusb/portable/am275x",
        "${MCU_PLUS_SDK_PATH}/source/drivers/usb/syn/v0/include",
    ],
};

const lnkfiles = {
    common: [
        "linker.cmd",
    ]
};

const defines = {
    common:[
        "SOC_AM275X",
        "ENABLE_SCICLIENT_DIRECT",
    ]
}

const syscfgfile = "../example.syscfg";

const readmeDoxygenPageTag = "EXAMPLES_DRIVERS_SBL_DFU_UNIFLASH";

const buildOptionCombos = [
    { device: device, cpu: "wkup-r5fss0-0", cgt: "ti-arm-clang", board: "am275x-evm", os: "nortos"},
];

function getComponentProperty() {
    let property = {};

    property.dirPath = path.resolve(__dirname, "..");
    property.type = "executable";
    property.name = "sbl_dfu_uniflash";
    property.isInternal = false;
    property.isBootLoader = true;
    property.buildOptionCombos = buildOptionCombos;

    return property;
}

function getComponentBuildProperty(buildOption) {
    let build_property = {};

    build_property.files = files;
    build_property.filedirs = filedirs;
    build_property.lnkfiles = lnkfiles;
    build_property.syscfgfile = syscfgfile;
    build_property.defines = defines;
    build_property.includes = includes_nortos_wkupr5f;
    build_property.readmeDoxygenPageTag = readmeDoxygenPageTag;
    build_property.libsprebuild = libs_prebuild_wkupr5f;

    if(buildOption.cpu.match(/r5f*/)) {
        build_property.libdirs = libdirs_nortos;
        build_property.libs = libs_nortos_dm_r5f;
    }

    return build_property;
}

module.exports = {
    getComponentProperty,
    getComponentBuildProperty,
};
