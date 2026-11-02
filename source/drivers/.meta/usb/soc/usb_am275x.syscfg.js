
let common = system.getScript("/common");

function getConfigArr() {
    return system.getScript(`/drivers/usb/syn/soc/usb_syn_am275x`).getConfigArr();
}

exports = {
    getConfigArr,
};
