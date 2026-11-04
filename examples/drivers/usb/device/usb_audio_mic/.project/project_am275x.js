let path = require('path');

let device = "am275x";

const files = {
    common: [
        "usb_audio_mic.c",
        "usb_mcasp_playback.c",
        "board.c",
        "main.c",
        "tusb.c",
        "usbd.c",
        "usbd_control.c",
        "audio_device.c",
        "tusb_fifo.c",
        "usb_tinyusb_dcd.c",
        "usb_descriptors.c",
    ],
};

/* Relative to where the makefile will be generated
 * Typically at <example_folder>/<BOARD>/<core_os_combo>/<compiler>
 */
const filedirs = {
    common: [
        "..",       /* core_os_combo base */
        "../../..", /* Example base */
        "../../../am275x-evm",  /* AM275x board-specific directory */
        "../../",       /* AM275x source directory */
        "$(MCU_PLUS_SDK_PATH)/source/drivers/usb/tinyusb/tinyusb/src",
        "$(MCU_PLUS_SDK_PATH)/source/drivers/usb/tinyusb/tinyusb/src/device",
        "$(MCU_PLUS_SDK_PATH)/source/drivers/usb/tinyusb/tinyusb/src/class/audio",
        "$(MCU_PLUS_SDK_PATH)/source/drivers/usb/tinyusb/tinyusb/src/common",
        "$(MCU_PLUS_SDK_PATH)/source/drivers/usb/tinyusb/portable/am275x",
        "generated",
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
        "${MCU_PLUS_SDK_PATH}/source/drivers/device_manager/rm_pm_hal/lib",
        "${MCU_PLUS_SDK_PATH}/source/drivers/device_manager/sciclient_direct/lib",
        "${MCU_PLUS_SDK_PATH}/source/drivers/device_manager/sciserver/lib",
        "${MCU_PLUS_SDK_PATH}/source/drivers/device_manager/self_reset/lib",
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
        "${MCU_PLUS_SDK_PATH}/source/drivers/usb/tinyusb/portable/am275x",
        "${MCU_PLUS_SDK_PATH}/source/drivers/usb/syn/v0/include",
        "${MCU_PLUS_SDK_PATH}/source/drivers/usb/tinyusb/tinyusb/src/common",
        "${MCU_PLUS_SDK_PATH}/source/drivers/usb/tinyusb/tinyusb/src/device",
        "${MCU_PLUS_SDK_PATH}/source/drivers/usb/tinyusb/tinyusb/src/class/audio",
        "../../..",
        "generated",
    ],
};

const lnkfiles = {
    common: [
        "linker.cmd",
    ]
};

const syscfgfile = "../example.syscfg"

const readmeDoxygenPageTag = "EXAMPLES_DRIVERS_USB_AUDIO_MIC";

const templates_freertos_r5f =
[
    {
        input: ".project/templates/am275x/common/linker_main-r5f.cmd.xdt",
        output: "linker.cmd",
    },
];

const buildOptionCombos = [
    { device: "am275x", cpu: "r5fss0-0", cgt: "ti-arm-clang", board: "am275x-evm", os: "freertos"},
];

function getComponentProperty() {
    let property = {};

    property.dirPath = path.resolve(__dirname, "..");
    property.type = "executable";
    property.name = "usb_audio_mic";
    property.isInternal = false;
    property.tirexResourceSubClass = [ "example.gettingstarted" ];
    property.description = "USB Audio microphone example using the AM275x acting as a USB Audio microphone device"
    property.buildOptionCombos = buildOptionCombos;
    property.isLogSHM = true;

    return property;
}

function getComponentBuildProperty(buildOption) {
    let build_property = {};

    build_property.files = files;
    build_property.filedirs = filedirs;
    build_property.lnkfiles = lnkfiles;
    build_property.syscfgfile = syscfgfile;
    build_property.readmeDoxygenPageTag = readmeDoxygenPageTag;

    if(buildOption.cpu.match(/r5f*/)) {
        if(buildOption.os.match(/freertos/))
        {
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
