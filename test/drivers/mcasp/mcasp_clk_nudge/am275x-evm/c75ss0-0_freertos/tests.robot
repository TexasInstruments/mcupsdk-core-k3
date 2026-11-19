*** Comments ***
MCASP c75ss0-0_freertos TEST FILE

*** Settings ***
Documentation    Suite for MCASP c75ss0-0_freertos TESTING

# ------------- Resource Files ---------------------
Resource    test_infra.resource

# ------------- Setup and Teardown ---------------------
Test Setup    INFRA_TEST_SETUP
Test Teardown    INFRA_TEST_TEARDOWN

*** Variables ***

${SOC}    am275x
${DEVICE_TYPE}    ${{ 'hs' if 'hsse' in '${PLATFORM}' else 'hs_fs' }}
${SBL}    sbl_prebuilt/am275x-evm/sbl_uart.release.${DEVICE_TYPE}.tiimage
${APP_BINARY}    ../../test/drivers/mcasp/mcasp_clk_nudge/am275x-evm/c75ss0-0_freertos/ti-c7000/mcasp_clk_nudge.release.mcelf.${DEVICE_TYPE}


*** Test Cases ***
McASP Clock Nudge Test
	[Tags]    core:c75ss0-0_freertos    component:MCASP    app_name:mcasp_clk_nudge    SITSW-13742
	[Timeout]    630
	DUT ON
	CHANGE BOOT MODE    ${UART_BOOT_MODE}
	DUT OFF
	DUT ON
	Sleep    2s
	DUTACM0.CONNECT TO UART PORT    ${ACM0}
	DUTACM0.EXPECT STRING AT UART PORT    CCC
	UartBootloader.WITH ARGS    ${ACM0}    ${UartBootloaderPath}    --soc=${SOC} --bootloader=${SBL} --file=${APP_BINARY}
	DUTUSB0.CONNECT TO UART PORT    ${USB0}
	DUTUSB0.EXPECT STRING AT UART PORT    All tests have passed     30
