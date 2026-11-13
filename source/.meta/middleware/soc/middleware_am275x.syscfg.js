
let common = system.getScript("/common");

const topModules_main = [
    "/middleware/tinyusb/tinyusb",
];

const topModules_wkup = [
    "/middleware/tinyusb/tinyusb",
];

const topModules_c75 = [
];

exports = {
    getTopModules: function() {
        let topModules = topModules_wkup;

        if(common.getSelfSysCfgCoreName().includes("wkup-r5fss0-0")) {
            topModules = topModules_wkup;
        }
        else if(common.getSelfSysCfgCoreName().includes("r5fss")) {
            topModules = topModules_main;
        }
        else if(common.getSelfSysCfgCoreName().includes("c75ss")) {
            topModules = topModules_c75;
        }

        return topModules;
    },
};
