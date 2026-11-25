let path = require('path');

let device = "am62x";

const files_r5f = {
    common: [
        "test_freertos.c",
        "test_critical_section.c",
        "test_critical_section_deep_nested.c",
        "main.c",
    ],
};

const files_m4f = {
    common: [
        "test_freertos.c",
        "main.c",
        "float_ops.c",
    ],
};

const files_a53 = {
    common: [
        "test_freertos.c",
        "main.c",
        "float_ops.c",
    ],
};

const asmfiles_r5f = {
    common: [
        "float_ops_r5f_asm.S",
    ],
};

const defines_dm_r5 = {
    common: [
        "ENABLE_SCICLIENT_DIRECT",
    ],
}

/* Relative to where the makefile will be generated
 * Typically at <example_folder>/<BOARD>/<core_os_combo>/<compiler>
 */
const filedirs = {
    common: [
        "..",       /* core_os_combo base */
        "../../..", /* Example base */
    ],
};

const libdirs = {
    common: [
        "${MCU_PLUS_SDK_PATH}/source/kernel/freertos/lib",
        "${MCU_PLUS_SDK_PATH}/source/drivers/lib",
        "${MCU_PLUS_SDK_PATH}/test/unity/lib",
    ],
};

const libdirs_dm_r5f = {
    common: [
        "${MCU_PLUS_SDK_PATH}/source/kernel/freertos/lib",
        "${MCU_PLUS_SDK_PATH}/source/drivers/lib",
        "${MCU_PLUS_SDK_PATH}/test/unity/lib",
        "${MCU_PLUS_SDK_PATH}/source/drivers/device_manager/sciserver/lib",
        "${MCU_PLUS_SDK_PATH}/source/drivers/device_manager/rm_pm_hal/lib",
        "${MCU_PLUS_SDK_PATH}/source/drivers/device_manager/sciclient_direct/lib",
        "${MCU_PLUS_SDK_PATH}/source/drivers/device_manager/self_reset/lib",
        "${MCU_PLUS_SDK_PATH}/source/drivers/device_manager/dm_stub/lib",
    ],
};
const includes_m4f = {
    common: [
        "${MCU_PLUS_SDK_PATH}/source/kernel/freertos/FreeRTOS-Kernel/include",
        "${MCU_PLUS_SDK_PATH}/source/kernel/freertos/portable/TI_ARM_CLANG/ARM_CM4F",
        "${MCU_PLUS_SDK_PATH}/source/kernel/freertos/config/am62x/m4f",
        "${MCU_PLUS_SDK_PATH}/test/unity/",
    ],
};

const includes_r5f = {
    common: [
        "${MCU_PLUS_SDK_PATH}/source/kernel/freertos/FreeRTOS-Kernel/include",
        "${MCU_PLUS_SDK_PATH}/source/kernel/freertos/portable/TI_ARM_CLANG/ARM_CR5F",
        "${MCU_PLUS_SDK_PATH}/source/kernel/freertos/config/am62x/r5f",
        "${MCU_PLUS_SDK_PATH}/test/unity/",
    ],
};

const includes_a53 = {
    common: [
        "${MCU_PLUS_SDK_PATH}/source/kernel/freertos/FreeRTOS-Kernel/include",
        "${MCU_PLUS_SDK_PATH}/source/kernel/freertos/portable/GCC/ARM_CA53",
        "${MCU_PLUS_SDK_PATH}/source/kernel/freertos/config/am62x/a53",
        "${MCU_PLUS_SDK_PATH}/test/unity/",
    ],
};

const libs_m4f = {
    common: [
        "freertos.am62x.m4f.ti-arm-clang.${ConfigName}.lib",
        "drivers.am62x.m4f.ti-arm-clang.${ConfigName}.lib",
        "unity.am62x.m4f.ti-arm-clang.${ConfigName}.lib",
    ],
};

const libs_dm_r5f = {
    common: [
        "rm_pm_hal.am62x.r5f.ti-arm-clang.${ConfigName}.lib",
        "sciclient_direct.am62x.r5f.ti-arm-clang.${ConfigName}.lib",
        "self_reset.am62x.r5f.ti-arm-clang.${ConfigName}.lib",
        "sciserver.am62x.r5f.ti-arm-clang.${ConfigName}.lib",
        "dm_stub.am62x.r5f.ti-arm-clang.${ConfigName}.lib",
        "freertos.am62x.r5f.ti-arm-clang.${ConfigName}.lib",
        "drivers.am62x.r5f.ti-arm-clang.${ConfigName}.lib",
        "unity.am62x.r5f.ti-arm-clang.${ConfigName}.lib",
    ],
};

const libs_a53 = {
    common: [
        "freertos.am62x.a53.gcc-aarch64.${ConfigName}.lib",
        "drivers.am62x.a53.gcc-aarch64.${ConfigName}.lib",
        "unity.am62x.a53.gcc-aarch64.${ConfigName}.lib",
    ],
};

const lnkfiles = {
    common: [
        "linker.cmd",
    ]
};

const defines_a53_amp = {
    common: [
        "AMP_FREERTOS_A53",
    ],
};

const syscfgfile = "../example.syscfg";

const templates_m4f =
[
    {
        input: ".project/templates/am62x/common/linker_m4f.cmd.xdt",
        output: "linker.cmd",
    },
    {
        input: ".project/templates/am62x/freertos/main_freertos.c.xdt",
        output: "../main.c",
        options: {
            entryFunction: "test_freertos_main",
        },
    }
];

const templates_dm_r5f =
[
    {
        input: ".project/templates/am62x/common/linker_dm_r5f.cmd.xdt",
        output: "linker.cmd",
        options: {
            heapSize: 0x10000,
            stackSize: 0x8000,
            irqStackSize: 0x1000,
            svcStackSize: 0x0100,
            fiqStackSize: 0x0100,
            abortStackSize: 0x0100,
            undefinedStackSize: 0x0100,
            dmStubstacksize: 0x0400,
        },
    },
    {
        input: ".project/templates/am62x/freertos/main_freertos_dm.c.xdt",
        output: "../main.c",
        options: {
            entryFunction: "test_freertos_main",
        },
    }
];

const templates_freertos_a53ss00 =
[
    {
        input: ".project/templates/am62x/common/linker_a53ss0-0.cmd.xdt",
        output: "linker.cmd",
    },
    {
        input: ".project/templates/am62x/freertos/main_freertos.c.xdt",
        output: "../main.c",
        options: {
            entryFunction: "test_freertos_main",
        },
    }
];

const templates_freertos_a53ss01 =
[
    {
        input: ".project/templates/am62x/common/linker_a53ss0-1.cmd.xdt",
        output: "linker.cmd",
    },
    {
        input: ".project/templates/am62x/freertos/main_freertos.c.xdt",
        output: "../main.c",
        options: {
            entryFunction: "test_freertos_main",
        },
    },
];
const templates_freertos_a53ss10 =
[
    {
        input: ".project/templates/am62x/common/linker_a53ss1-0.cmd.xdt",
        output: "linker.cmd",
    },
    {
        input: ".project/templates/am62x/freertos/main_freertos.c.xdt",
        output: "../main.c",
        options: {
            entryFunction: "test_freertos_main",
        },
    },
];
const templates_freertos_a53ss11 =
[
    {
        input: ".project/templates/am62x/common/linker_a53ss1-1.cmd.xdt",
        output: "linker.cmd",
    },
    {
        input: ".project/templates/am62x/freertos/main_freertos.c.xdt",
        output: "../main.c",
        options: {
            entryFunction: "test_freertos_main",
        },
    },
];

const buildOptionCombos = [
    { device: device, cpu: "m4fss0-0", cgt: "ti-arm-clang", board: "am62x-sk", os: "freertos"},
    { device: device, cpu: "m4fss0-0", cgt: "ti-arm-clang", board: "am62x-sip-sk", os: "freertos"},
    { device: device, cpu: "m4fss0-0", cgt: "ti-arm-clang", board: "am62x-sk-lp", os: "freertos"},
    { device: device, cpu: "r5fss0-0", cgt: "ti-arm-clang", board: "am62x-sk", os: "freertos"},
    { device: device, cpu: "r5fss0-0", cgt: "ti-arm-clang", board: "am62x-sip-sk", os: "freertos"},
    { device: device, cpu: "r5fss0-0", cgt: "ti-arm-clang", board: "am62x-sk-lp", os: "freertos"},
    { device: device, cpu: "a53ss0-0", cgt: "gcc-aarch64",  board: "am62x-sk", os: "freertos"},
    { device: device, cpu: "a53ss0-0", cgt: "gcc-aarch64",  board: "am62x-sip-sk", os: "freertos"},
    { device: device, cpu: "a53ss0-0", cgt: "gcc-aarch64",  board: "am62x-sk-lp", os: "freertos"},
    { device: device, cpu: "a53ss0-1", cgt: "gcc-aarch64",  board: "am62x-sk", os: "freertos"},
    { device: device, cpu: "a53ss1-0", cgt: "gcc-aarch64",  board: "am62x-sk", os: "freertos"},
    { device: device, cpu: "a53ss1-1", cgt: "gcc-aarch64",  board: "am62x-sk", os: "freertos"},
    { device: device, cpu: "a53ss0-1", cgt: "gcc-aarch64",  board: "am62x-sk-lp", os: "freertos"},
    { device: device, cpu: "a53ss1-0", cgt: "gcc-aarch64",  board: "am62x-sk-lp", os: "freertos"},
    { device: device, cpu: "a53ss1-1", cgt: "gcc-aarch64",  board: "am62x-sk-lp", os: "freertos"},
    { device: device, cpu: "a53ss0-1", cgt: "gcc-aarch64",  board: "am62x-sip-sk", os: "freertos"},
    { device: device, cpu: "a53ss1-0", cgt: "gcc-aarch64",  board: "am62x-sip-sk", os: "freertos"},
    { device: device, cpu: "a53ss1-1", cgt: "gcc-aarch64",  board: "am62x-sip-sk", os: "freertos"},
];

function getComponentProperty() {
    let property = {};

    property.dirPath = path.resolve(__dirname, "..");
    property.type = "executable";
    property.name = "test_freertos";
    property.isInternal = true;
    property.skipProjectSpec = true;
    property.buildOptionCombos = buildOptionCombos;


    return property;
}


const robot_template = {
    input: ".project/templates/am62x/astra/tests.robot.xdt",
    output: "../tests.robot",
    options: {
        componentName: "FreeRTOS",
        testCaseName: "FreeRTOS test application",
        appName: "test_freertos",
        testCaseIds: "SITSW-1251 SITSW-1252 SITSW-1253 SITSW-1254 SITSW-1255 SITSW-1256 SITSW-1257 SITSW-1259 SITSW-1260 SITSW-1261" +
                     " SITSW-1275 SITSW-1276 SITSW-1279 SITSW-3074",
        expectTimeout: 60,
        timeout: 1200,
    },
};


const robot_template_noatf = {
    input: ".project/templates/am62x/astra/tests.robot.xdt",
    output: "../tests_noatf.robot",
    options: {
        componentName: "FreeRTOS",
        testCaseName: "FreeRTOS test without ATF",
        appName: "test_freertos(noatf)",
        appBinaryName: "test_freertos_noatf",
        testCaseIds: "SITSW-5918 SITSW-5919 SITSW-5920 SITSW-5921 SITSW-5922 SITSW-5923 SITSW-5924 SITSW-5925 SITSW-5926 SITSW-5927" +
                     " SITSW-5928 SITSW-5929 SITSW-5930",
    },
};

const robot_template_amp = {
    input: ".project/templates/am62x/astra/tests.robot.xdt",
    output: "../tests_amp.robot",
    options: {
        componentName: "AMP",
        testCaseName: "FreeRTOS test FreeRTOS-AMP",
        appName: "test_freertos(amp)",
        testCaseIds: "SITSW-5785",
        withCfg: true,
        cfgPath: "test/kernel/freertos/{board}/freertos_test_amp_sbl_uart_${DEVICE_TYPE}.cfg",
        expectTimeout: 240,
    },
};

function getComponentBuildProperty(buildOption) {
    let build_property = {};

    build_property.filedirs = filedirs;
    build_property.libdirs = libdirs;
    build_property.lnkfiles = lnkfiles;
    build_property.syscfgfile = syscfgfile;

    if(buildOption.cpu.match(/m4f*/)) {
        build_property.files = files_m4f;
        build_property.includes = includes_m4f;
        build_property.libs = libs_m4f;
        build_property.templates = templates_m4f;
    }
    if(buildOption.cpu.match(/r5f*/)) {

        build_property.files = files_r5f;
        build_property.asmfiles = asmfiles_r5f;
        build_property.includes = includes_r5f;
        build_property.libs = libs_dm_r5f;
        build_property.libdirs = libdirs_dm_r5f;
        build_property.templates = templates_dm_r5f;
        build_property.defines = defines_dm_r5;
    }
    if(buildOption.cpu.match(/a53*/)) {
        build_property.files = files_a53;
        build_property.includes = includes_a53;
        build_property.libs = libs_a53;
        build_property.defines = defines_a53_amp;
        build_property.isAmpSHM = true;
        build_property.isLogSHM = true;
        build_property.isNoatfSupported = true;
        if(buildOption.cpu.match(/a53ss0-0/))
        {
            build_property.templates = templates_freertos_a53ss00;
        }
        else if(buildOption.cpu.match(/a53ss0-1/))
        {
            build_property.templates = templates_freertos_a53ss01;
        }
        else if(buildOption.cpu.match(/a53ss1-0/))
        {
            build_property.templates = templates_freertos_a53ss10;
        }
        else if(buildOption.cpu.match(/a53ss1-1/))
        {
            build_property.templates = templates_freertos_a53ss11;
        }
    }

    if (buildOption.cpu.match(/r5f*/) || buildOption.cpu.match(/m4f*/) || buildOption.cpu.match(/a53ss0-0/)) {
        build_property.templates = [...(build_property.templates || []), robot_template];
    }
    if (buildOption.cpu.match(/a53ss0-0/) && buildOption.os === "freertos") {
        build_property.templates = [...build_property.templates, robot_template_noatf];
    }
    if (buildOption.cpu.match(/a53ss0-0/) && buildOption.os === "freertos") {
        build_property.templates = [...build_property.templates, robot_template_amp];
    }

    return build_property;
}

module.exports = {
    getComponentProperty,
    getComponentBuildProperty,
};
