
let common = system.getScript("/common");
let soc = system.getScript(`/middleware/soc/middleware_${common.getSocName()}`);

let templates = [];

if (common.getSocName() == "am275x") {
    templates.push(
    );
}

exports = {
    displayName: "TI Middleware",
    templates: templates,
    topModules: soc.getTopModules(),
};
