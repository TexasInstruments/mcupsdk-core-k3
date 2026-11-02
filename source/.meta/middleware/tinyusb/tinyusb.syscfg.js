
let common = system.getScript("/common");

let tinyusb_module = {
    displayName: "TinyUSB Stack",
    longDescription: `TinyUSB is an open-source USB device stack for embedded systems.

Configure the TinyUSB stack parameters and USB device classes here. This module generates:
- tusb_config.h: TinyUSB configuration header
- ti_usb_descriptor.c: USB device descriptor, device qualifier, and string descriptors (weak linkage allows override)

Note: Configuration descriptors must be provided in the application.
Make sure to also add the USB driver module under TI DRIVERS to configure the USB hardware.`,
    maxInstances: 1,
    defaultInstanceName: "CONFIG_TINYUSB",
    config: [
        {
            name: "cfgTusbOS",
            displayName: "RTOS",
            default: "OPT_OS_FREERTOS",
            options: [
                { name: "OPT_OS_NONE", displayName: "No RTOS" },
                { name: "OPT_OS_FREERTOS", displayName: "FreeRTOS" },
            ],
            description: "Operating system for TinyUSB",
        },
        {
            name: "cfgTusbDebug",
            displayName: "Debug Level",
            default: 0,
            options: [
                { name: 0, displayName: "0 - Disabled" },
                { name: 1, displayName: "1 - Errors Only" },
                { name: 2, displayName: "2 - Errors + Warnings" },
                { name: 3, displayName: "3 - All (Verbose)" },
            ],
            description: "TinyUSB debug output level",
        },
        {
            name: "cfgTudEndpoint0Size",
            displayName: "Control Endpoint Size",
            default: 64,
            options: [
                { name: 8, displayName: "8 bytes" },
                { name: 16, displayName: "16 bytes" },
                { name: 32, displayName: "32 bytes" },
                { name: 64, displayName: "64 bytes" },
            ],
            description: "Size of control endpoint (EP0)",
        },
        {
            name: "cdcConfig",
            displayName: "CDC Configuration",
            collapsed: true,
            config: [
                {
                    name: "enableCDC",
                    displayName: "Enable CDC",
                    default: true,
                    description: "Enable CDC (Communications Device Class - Virtual Serial Port)",
                },
                {
                    name: "cfgTudCDC",
                    displayName: "Number of CDC Interfaces",
                    default: 1,
                    description: "Number of CDC interfaces",
                },
                {
                    name: "cfgTudCdcRxBufsize",
                    displayName: "RX Buffer Size (bytes)",
                    default: 512,
                    description: "CDC receive FIFO buffer size",
                },
                {
                    name: "cfgTudCdcTxBufsize",
                    displayName: "TX Buffer Size (bytes)",
                    default: 512,
                    description: "CDC transmit FIFO buffer size",
                },
                {
                    name: "cfgTudCdcEpBufsize",
                    displayName: "Endpoint Buffer Size (bytes)",
                    default: 64,
                    description: "CDC endpoint transfer buffer size",
                },
                {
                    name: "cdcCommInterfaceName",
                    displayName: "Communication Interface Name",
                    default: "CDC Control",
                    description: "String descriptor for CDC communication/control interface. For multiple CDC instances, index will be appended (e.g., 'CDC Control 0', 'CDC Control 1').",
                },
                {
                    name: "cdcDataInterfaceName",
                    displayName: "Data Interface Name",
                    default: "CDC Data",
                    description: "String descriptor for CDC data interface. For multiple CDC instances, index will be appended (e.g., 'CDC Data 0', 'CDC Data 1').",
                },
            ]
        },
        {
            name: "audioConfig",
            displayName: "Audio Configuration",
            collapsed: true,
            config: [
                {
                    name: "enableAudio",
                    displayName: "Enable Audio",
                    default: false,
                    description: "Enable USB Audio Device Class",
                },
                {
                    name: "audioDirection",
                    displayName: "Audio Direction",
                    default: "INPUT_ONLY",
                    options: [
                        { name: "INPUT_ONLY", displayName: "Input Only (Microphone)" },
                        { name: "OUTPUT_ONLY", displayName: "Output Only (Speaker)" },
                    ],
                    description: "Audio data direction",
                    onChange: function (inst, ui) {
                        // Show/hide based on audio direction
                        ui.cfgTudAudioNChannelsTx.hidden = (inst.audioDirection === "OUTPUT_ONLY");
                        ui.cfgTudAudioEnableFlowControl.hidden = (inst.audioDirection === "OUTPUT_ONLY");
                        ui.cfgTudAudioNChannelsRx.hidden = (inst.audioDirection === "INPUT_ONLY");
                        ui.cfgTudAudioEnableFeedback.hidden = (inst.audioDirection === "INPUT_ONLY");
                    }
                },
                {
                    name: "cfgTudAudioMaxSampleRate",
                    displayName: "Maximum Sample Rate (Hz)",
                    default: 48000,
                    options: [
                        { name: 8000, displayName: "8 kHz" },
                        { name: 16000, displayName: "16 kHz" },
                        { name: 32000, displayName: "32 kHz" },
                        { name: 44100, displayName: "44.1 kHz" },
                        { name: 48000, displayName: "48 kHz" },
                        { name: 96000, displayName: "96 kHz" },
                    ],
                    description: "Maximum audio sampling rate",
                },
                {
                    name: "cfgTudAudioNChannelsTx",
                    displayName: "TX Channels (Microphone)",
                    default: 1,
                    hidden: false,
                    description: "Number of audio channels for transmission (device to host). 1=Mono, 2=Stereo, 4=Quad, 6=5.1, 8=7.1",
                },
                {
                    name: "cfgTudAudioNChannelsRx",
                    displayName: "RX Channels (Speaker)",
                    default: 2,
                    hidden: true,
                    description: "Number of audio channels for reception (host to device). 1=Mono, 2=Stereo, 6=5.1, 8=7.1",
                },
                {
                    name: "cfgTudAudioBytesPerSample",
                    displayName: "Bytes Per Sample",
                    default: 2,
                    options: [
                        { name: 1, displayName: "1 byte" },
                        { name: 2, displayName: "2 bytes" },
                        { name: 3, displayName: "3 bytes" },
                        { name: 4, displayName: "4 bytes" },
                    ],
                    description: "Number of bytes per audio sample (storage size)",
                    onChange: function(inst, ui) {
                        // Filter resolution options based on bytes per sample
                        // 1 byte: max 8-bit
                        // 2 bytes: max 16-bit
                        // 3 bytes: max 24-bit
                        // 4 bytes: max 32-bit

                        // Adjust resolution if it exceeds the new byte limit
                        let maxBits = inst.cfgTudAudioBytesPerSample * 8;
                        if (inst.cfgTudAudioResolution > maxBits) {
                            inst.cfgTudAudioResolution = maxBits;
                        }
                    }
                },
                {
                    name: "cfgTudAudioResolution",
                    displayName: "Audio Resolution (bits)",
                    default: 16,
                    options: function(inst) {
                        // Dynamically filter options based on bytes per sample
                        let maxBits = inst.cfgTudAudioBytesPerSample * 8;
                        let allOptions = [
                            { name: 8, displayName: "8-bit" },
                            { name: 16, displayName: "16-bit" },
                            { name: 24, displayName: "24-bit" },
                            { name: 32, displayName: "32-bit" },
                        ];
                        return allOptions.filter(opt => opt.name <= maxBits);
                    },
                    description: "Number of valid bits in each sample (filtered based on bytes per sample)",
                },
                {
                    name: "cfgTudAudioEnableFeedback",
                    displayName: "Enable Feedback Endpoint",
                    default: true,
                    hidden: true,
                    description: "Enable feedback endpoint for audio OUT (speaker) to synchronize audio clock",
                },
                {
                    name: "cfgTudAudioEnableFlowControl",
                    displayName: "Enable Flow Control",
                    default: false,
                    hidden: false,
                    description: "Enable flow control for audio IN (microphone) endpoint",
                },
                {
                    name: "audioControlInterfaceName",
                    displayName: "Control Interface Name",
                    default: "Audio Control",
                    description: "String descriptor for audio control interface",
                },
                {
                    name: "audioStreamInterfaceName",
                    displayName: "Stream Interface Name",
                    default: "Microphone",
                    description: "String descriptor for audio streaming interface",
                },
            ]
        },
        {
            name: "dfuConfig",
            displayName: "DFU Configuration",
            collapsed: true,
            config: [
                {
                    name: "enableDFU",
                    displayName: "Enable DFU",
                    default: false,
                    description: "Enable DFU (Device Firmware Update)",
                },
                {
                    name: "dfuMode",
                    displayName: "DFU Mode",
                    default: "RUNTIME",
                    options: [
                        { name: "RUNTIME", displayName: "DFU Runtime (Detach to update)" },
                        { name: "DFU_MODE", displayName: "DFU Mode (Bootloader)" },
                    ],
                    description: "Runtime mode allows detach-then-reboot to bootloader. DFU mode is for bootloader applications that receive firmware updates directly.",
                },
                {
                    name: "cfgTudDfuXferBufsize",
                    displayName: "Transfer Buffer Size (bytes)",
                    default: 4096,
                    description: "DFU transfer buffer size - should match flash page/sector size for efficiency (256-4096). Required for DFU mode.",
                },
                {
                    name: "dfuInterfaceName",
                    displayName: "DFU Interface Name",
                    default: "DFU",
                    description: "String descriptor for DFU interface",
                },
            ]
        },
    ],
    validate: validate,
    moduleStatic: {
        modules: function(inst) {
            return [{
                name: "system_common",
                moduleName: "/system_common",
            }]
        },
    },
};

function validate(inst, report) {
    common.validate.checkSameInstanceName(inst, report);

    // Validate CDC buffer sizes
    if (inst.enableCDC) {
        common.validate.checkNumberRange(inst, report, "cfgTudCDC", 1, 8, "dec");
        common.validate.checkNumberRange(inst, report, "cfgTudCdcRxBufsize", 64, 4096, "dec");
        common.validate.checkNumberRange(inst, report, "cfgTudCdcTxBufsize", 64, 4096, "dec");
        common.validate.checkNumberRange(inst, report, "cfgTudCdcEpBufsize", 64, 512, "dec");
    }

    // Validate Audio configuration
    if (inst.enableAudio) {
        // Validate sample rate
        let validSampleRates = [8000, 16000, 32000, 44100, 48000, 96000];
        if (!validSampleRates.includes(inst.cfgTudAudioMaxSampleRate)) {
            report.logError("Invalid sample rate. Must be one of: 8000, 16000, 32000, 44100, 48000, 96000", inst, "cfgTudAudioMaxSampleRate");
        }

        // Validate channels (1-8 for both TX and RX)
        common.validate.checkNumberRange(inst, report, "cfgTudAudioNChannelsTx", 1, 8, "dec");
        common.validate.checkNumberRange(inst, report, "cfgTudAudioNChannelsRx", 1, 8, "dec");

        // Validate bytes per sample
        let validBytesPerSample = [1, 2, 3, 4];
        if (!validBytesPerSample.includes(inst.cfgTudAudioBytesPerSample)) {
            report.logError("Invalid bytes per sample. Must be 1, 2, 3, or 4", inst, "cfgTudAudioBytesPerSample");
        }

        // Validate resolution doesn't exceed bytes per sample capacity
        let maxBits = inst.cfgTudAudioBytesPerSample * 8;
        if (inst.cfgTudAudioResolution > maxBits) {
            report.logError(`Resolution (${inst.cfgTudAudioResolution}-bit) cannot exceed ${maxBits}-bit for ${inst.cfgTudAudioBytesPerSample} byte(s) per sample`,
                inst, "cfgTudAudioResolution");
        }

        // Validate resolution is valid value
        let validResolutions = [8, 16, 24, 32];
        if (!validResolutions.includes(inst.cfgTudAudioResolution)) {
            report.logError("Invalid resolution. Must be 8, 16, 24, or 32", inst, "cfgTudAudioResolution");
        }
    }

    // Check that at least one class is enabled
    let anyClassEnabled = inst.enableCDC || inst.enableAudio || inst.enableDFU;
    if (!anyClassEnabled) {
        report.logWarning("At least one USB device class should be enabled when using TinyUSB", inst);
    }
}

exports = tinyusb_module;
