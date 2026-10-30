
let common = system.getScript("/common");
let soc = system.getScript(`/middleware/soc/middleware_${common.getSocName()}`);

let templates = [];

if (common.getSocName() == "am275x") {
    templates.push(
        {
            name: "/drivers/usb/templates/tusb_config.h.xdt",
            outputPath: "tusb_config.h",
            alwaysRun: true,
        },
        {
            name: "/drivers/usb/templates/ti_usb_descriptor.c.xdt",
            outputPath: "ti_usb_descriptor.c",
            alwaysRun: true,
        }
    );
}

exports = {
    displayName: "TI Middleware",
    templates: templates,
    topModules: soc.getTopModules(),
};
