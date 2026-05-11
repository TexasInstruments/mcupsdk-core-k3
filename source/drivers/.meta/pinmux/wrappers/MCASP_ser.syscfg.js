/*
 * MCASP serializer wrapper — exposes only the AXR pin assignment.
 *
 * Pad config (BUFF_TYPE, DRV_STR, PADCONF, etc.) is controlled by the parent
 * McASP module's MCASP_pinmux wrapper; hiding it here prevents users from
 * setting conflicting values across the shared peripheral.
 */
const parent = system.getScript("/drivers/pinmux/wrappers/MCASP");

module.exports = {
    ...parent,

    /* Up to 16 serializers per physical McASP peripheral. */
    maxInstances: (parent.maxInstances || 1) * 16,

    config: parent.config.map(c => c.name === "$name" ? c : { ...c, hidden: true }),
};
