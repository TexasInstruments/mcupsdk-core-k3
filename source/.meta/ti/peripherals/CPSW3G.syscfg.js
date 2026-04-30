// This implements only limited signals from the CPSW.
// The interfaces such as RMII, RGMII, etc are implemented in their own modules
//
// No use cases needed here

// History:
//  x.xx  PaulM  WIP

const Common = system.getScript("/ti/peripherals/Common");
const ifaceName = "CPSW3G";

// const bitfieldLegend = {
//   MUXMODE: [3, 2, 1, 0],
//   WK_LVL_EN: 7,
//   WK_LVL_POL: 8,
//   DEBOUNCE_SEL: [13, 12, 11],
//   ST_EN: 14,
//   FORCE_DS_EN: 15,
//   PULLUDEN: 16,
//   PULLTYPESEL: 17,
//   RXACTIVE: 18,
//   DRV_STR: [20, 19],
//   TX_DIS: 21,
//   ISO_OVR: 22,
//   ISO_BYP: 23,
//   DS_EN: 24,
//   DSOUT_DIS: 25,
//   DSOUT_VAL: 26,
//   DS_PULLUD_EN: 27,
//   DS_PULLTYPE_SEL: 28,
//   WKUP_EN: 29,
//   WKUP_EVT: 30,
//   LOCK: 31,
// };

// function getResetValue(pinName) {
//   return system.deviceData.devicePins[pinName].resetValue;
// }

// function hexToUnpaddedBinary(hex) {
//   if (hex.startsWith("0x")) {
//     hex = hex.slice(2);
//   }

//   return parseInt(hex, 16).toString(2);
// }

exports = {
  displayName: ifaceName,
  // Text
  maxInstances: system.deviceData.interfaces.CPSW3G.peripherals.length,
  defaultInstanceName: "My" + ifaceName,
  config: Common.config(ifaceName),
  pinmuxRequirements: (inst) => Common.pinmuxRequirements(ifaceName, inst),
  validate: (inst, validation) => {
    function isValidCIdentifier() {
      return /^[A-Za-z_][A-Za-z0-9_]*$/.test(inst.$name);
    }
    if (!isValidCIdentifier()) {
      validation.logInfo("The name entered is not a valid C identifier.", inst, "$name");
    }
  },
};
