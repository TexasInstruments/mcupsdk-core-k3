function getInterfaceName(inst) {

    if(inst.useMcuGpioPins)
        return "MCU_GPIO"

    return "GPIO";
}

exports = {
    getInterfaceName,
};
