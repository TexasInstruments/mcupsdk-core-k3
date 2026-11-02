
let common = system.getScript("/common");

/* TinyUSB MCU configuration for AM275x */
const tinyusb_config = {
    /* MCU type identifier for TinyUSB */
    mcuType: "OPT_MCU_AM275X",

    /* Maximum number of endpoints (0-15 = 16 endpoints) */
    maxEndpoints: 16,

    /* Default USB speed */
    defaultSpeed: "OPT_MODE_HIGH_SPEED",

    /* Memory section attributes - empty means use default linker section */
    memSection: "",

    /* Memory alignment requirement */
    memAlign: "__attribute__((aligned(4)))",
};

function getConfig() {
    return tinyusb_config;
}

exports = {
    getConfig,
};
