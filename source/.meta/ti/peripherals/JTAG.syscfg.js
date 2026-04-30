// This implements the JTAG interface
//
// This implements use cases

// History:
//	x.xx  PaulM  WIP

const Common = system.getScript("/ti/peripherals/Common");
const ifaceName = "JTAG";
const minJtagPins = ["TDI", "TDO", "TMS"];

exports = {
  displayName: ifaceName,
  maxInstances: system.deviceData.interfaces.JTAG.peripherals.length,
  defaultInstanceName: "My" + ifaceName,
  config: [
    {
      name: "useCase",
      displayName: "Use Case",
      options: [
        { name: "allPins", displayName: "All JTAG Pins" },
        { name: "minJtagPins", displayName: "Minimal JTAG Pins" },
      ],
      default: "allPins",
    },
  ],
  config: Common.config(ifaceName),
  pinmuxRequirements: (inst) => {
    const jtagReqs = Common.pinmuxRequirements(ifaceName, inst)[0];

    if (inst.useCase === "minJtagPins") {
      jtagReqs.resources = _.filter(jtagReqs.resources, (r) => _.includes(minJtagPins, r.name));

      _.each(minJtagPins, (pinName) => {
        const pinResource = _.find(jtagReqs.resources, (r) => r.name === pinName);

        _.pullAll(pinResource.config, [Common.defaultPullConfig, Common.RxActiveConfig]);
        pinResource.config.push({ ...Common.defaultPullConfig, default: "nopull", readOnly: true });

        const rxValue = pinName === "TDO" ? false : true;
        pinResource.config.push({ ...Common.RxActiveConfig, readOnly: true, default: rxValue });
      });
    }

    return [jtagReqs];
  },
  validate: (inst, validation) => {
    function isValidCIdentifier() {
      return /^[A-Za-z_][A-Za-z0-9_]*$/.test(inst.$name);
    }
    if (!isValidCIdentifier()) {
      validation.logInfo("The name entered is not a valid C identifier.", inst, "$name");
    }
  },
};
