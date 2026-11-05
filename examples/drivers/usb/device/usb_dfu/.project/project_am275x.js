let path = require('path');

let device = "am275x";

const files = {
    common: [
        "usb_dfu.c",
        "usb_descriptors.c",
        "main.c",
        "tusb.c",
        "usbd.c",
        "usbd_control.c",
        "dfu_device.c",
        "tusb_fifo.c",
        "usb_tinyusb_dcd.c",
    ],
};

/* Relative to where the makefile will be generated
 * Typically at <example_folder>/<BOARD>/<core_os_combo>/<compiler>
 */
const filedirs = {
    common: [
        "..",       /* core_os_combo base */
        "../../..", /* Example base */
        "$(MCU_PLUS_SDK_PATH)/source/drivers/usb/tinyusb/tinyusb/src",
        "$(MCU_PLUS_SDK_PATH)/source/drivers/usb/tinyusb/tinyusb/src/device",
        "$(MCU_PLUS_SDK_PATH)/source/drivers/usb/tinyusb/tinyusb/src/class/dfu",
        "$(MCU_PLUS_SDK_PATH)/source/drivers/usb/tinyusb/tinyusb/src/common",
        "$(MCU_PLUS_SDK_PATH)/source/drivers/usb/tinyusb/portable/am275x",
    ],
};

const libs_freertos_r5f = {
    common: [
        "freertos.am275x.r5f.ti-arm-clang.${ConfigName}.lib",
        "drivers.am275x.r5f.ti-arm-clang.${ConfigName}.lib",
        "board.am275x.r5f.ti-arm-clang.${ConfigName}.lib",
    ],
};

const libdirs_freertos = {
    common: [
        "${MCU_PLUS_SDK_PATH}/source/kernel/freertos/lib",
        "${MCU_PLUS_SDK_PATH}/source/drivers/lib",
        "${MCU_PLUS_SDK_PATH}/source/board/lib",
    ],
};

const includes_freertos_r5f = {
    common: [
        "${MCU_PLUS_SDK_PATH}/source/kernel/freertos/FreeRTOS-Kernel/include",
        "${MCU_PLUS_SDK_PATH}/source/kernel/freertos/portable/TI_ARM_CLANG/ARM_CR5F",
        "${MCU_PLUS_SDK_PATH}/source/kernel/freertos/config/am275x/r5f",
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

const syscfgfile = "../example.syscfg";

const readmeDoxygenPageTag = "EXAMPLES_DRIVERS_USB_DFU";

const templates_freertos_r5f =
[
    {
        input: ".project/templates/am275x/common/linker_main-r5f.cmd.xdt",
        output: "linker.cmd",
    },
];

const buildOptionCombos = [
    { device: device, cpu: "r5fss0-0", cgt: "ti-arm-clang", board: "am275x-evm", os: "freertos"},
];

function getComponentProperty() {
    let property = {};

    property.dirPath = path.resolve(__dirname, "..");
    property.type = "executable";
    property.name = "usb_dfu";
    property.isInternal = false;
    property.tirexResourceSubClass = [ "example.gettingstarted" ];
    property.description = "USB DFU example using TinyUSB DFU class";
    property.buildOptionCombos = buildOptionCombos;

    return property;
}

function getComponentBuildProperty(buildOption) {
    let build_property = {};

    build_property.files = files;
    build_property.filedirs = filedirs;
    build_property.lnkfiles = lnkfiles;
    build_property.syscfgfile = syscfgfile;
    build_property.readmeDoxygenPageTag = readmeDoxygenPageTag;

    if (buildOption.cpu.match(/r5f*/)) {
        if (buildOption.os.match(/freertos/)) {
            build_property.includes = includes_freertos_r5f;
            build_property.libdirs = libdirs_freertos;
            build_property.libs = libs_freertos_r5f;
            build_property.templates = templates_freertos_r5f;
        }
    }

    return build_property;
}

module.exports = {
    getComponentProperty,
    getComponentBuildProperty,
};
