
let common = system.getScript("/common");
let soc = system.getScript(`/drivers/soc/drivers_${common.getSocName()}`);

function getModule() {

    let driverVer = soc.getDriverVer("usb");

    return system.getScript(`/drivers/usb/syn/${driverVer}/usb_syn_${driverVer}`);
}

exports = getModule();
