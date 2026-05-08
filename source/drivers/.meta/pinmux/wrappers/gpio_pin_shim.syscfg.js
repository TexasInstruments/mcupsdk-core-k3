/* Minimal absorber for the gpioPin resource in old v0 .syscfg files.
 *
 * Old .syscfg files write:
 *   gpio1.GPIO.gpioPin.$assign         = "MMC1_SDWP";
 *   gpio1.GPIO.gpioPin.$suggestSolution = "...";
 *   gpio1.GPIO.gpioPin.pu_pd           = "pu";
 *   gpio1.GPIO.gpioPin.rx              = false;
 *
 * Those keys must resolve to valid SysConfig configurables or the load fails.
 * This shim declares them as deprecated so they are accepted on load
 * and not written back to the saved file.
 */
exports = {
    config: [
        { name: "$assign",                default: "",    deprecated: true },
        { name: "$suggestSolution",       default: "",    deprecated: true },
        { name: "$assignAllowConflicts",  default: "",    deprecated: true },
        { name: "pu_pd",                  default: "",    deprecated: true },
        { name: "rx",                     default: false, deprecated: true },
        { name: "drv_str",                default: "",    deprecated: true },
        { name: "$used",                  default: true,  deprecated: true },
    ],
};
