Developer Guides
================

.. toctree::
   :maxdepth: 2
   :hidden:

   main_domain_peripheral_access
   custom_flash
   boot_benchmark
   add_smart_placement_sections
   optiflash_configuration
   develop_dmr5_applications
   secure_boot
   bootflow_xip
   amp_freertos
   sysfw_pll_update
   graceful_remotecore_shutdown
   instrumented_application_special_section
   low_power_mode_aware_remotecore
   mcu_reset_isolation
   memorymap
   resource_allocation
   ../components/optiflash/optiflash
   optishare/optishare
   smp_freertos_guide
   appimage_sw_version
   atf_integration
   ipc
   mcelf_landing_page
   bootflow
   fast_xspi
   ccs_cloud_intro
   ccs_projects
   makefile_build
   ccs_rov
   syscfg_intro
   tirex_intro
   interrupt_priority_critical_section

Refer below pages for additional useful information for developers to efficiently and easily use the various
SDK features and tools.

.. only:: SOC_AM62X or SOC_AM62AX or SOC_AM62DX

   - :doc:`Accessing main and wakeup domain peripherals from MCU domain <main_domain_peripheral_access>`
   - :doc:`Developing applications on Device Manager/Wake-up R5 core <develop_dmr5_applications>`
   - :doc:`Enabling Secure Boot <secure_boot>`
   - :doc:`Interrupt Priority Mask based Critical Sections for R5F <interrupt_priority_critical_section>`
   - :doc:`MCU Reset Isolation <mcu_reset_isolation>`
   - :doc:`Memory Map Layout <memorymap>`
   - :doc:`Modifying resource allocation <resource_allocation>`
   - :doc:`Software version check for appImage <appimage_sw_version>`
   - :doc:`Understanding inter-processor communication (IPC) <ipc>`
   - :doc:`Understanding the bootflow and bootloaders <bootflow>`
   - :doc:`Using SDK with CCS Cloud <ccs_cloud_intro>`
   - :doc:`Using SDK with CCS Projects <ccs_projects>`
   - :doc:`Using SDK with Makefiles <makefile_build>`
   - :doc:`Using SDK with SysConfig <syscfg_intro>`
   - :doc:`Using SDK with TI Resource Explorer <tirex_intro>`

.. only:: SOC_AM275X

   - :doc:`Configuring OptiFlash various IP <optiflash_configuration>`
   - :doc:`Enabling XIP or eXecute In Place <bootflow_xip>`
   - :doc:`Interrupt Priority Mask based Critical Sections for R5F <interrupt_priority_critical_section>`
   - :doc:`Modifying resource allocation <resource_allocation>`
   - :doc:`Software version check for appImage <appimage_sw_version>`
   - :doc:`Understanding inter-processor communication (IPC) <ipc>`
   - :doc:`Understanding Multicore ELF image format <mcelf_landing_page>`
   - :doc:`Understanding the bootflow and bootloaders <bootflow>`
   - :doc:`Using Fast-xSPI Bootmode <fast_xspi>`
   - :doc:`Using SDK with CCS Projects <ccs_projects>`
   - :doc:`Using SDK with Makefiles <makefile_build>`
   - :doc:`Using SDK with SysConfig <syscfg_intro>`
   - :doc:`Using SDK with TI Resource Explorer <tirex_intro>`

.. only:: SOC_AM62DX

   - :doc:`Running SMP FreeRTOS application on A53 <smp_freertos_guide>`
   - :doc:`Using SDK with Runtime Object View (ROV) <ccs_rov>`

.. only:: SOC_AM62AX

   - :doc:`Using SDK with Runtime Object View (ROV) <ccs_rov>`

.. only:: SOC_AM275X

   - :doc:`Using SDK with Runtime Object View (ROV) <ccs_rov>`

.. only:: SOC_AM62X

   - :doc:`Adding Support For a Custom Flash Device <custom_flash>`
   - :doc:`FreeRTOS-AMP application on A53 <amp_freertos>`
   - :doc:`Memory Map Layout <memorymap>`
   - :doc:`Running SMP FreeRTOS application on A53 <smp_freertos_guide>`
   - :doc:`Understanding ATF integrated flow for A53 <atf_integration>`

.. only:: SOC_AM62DX

   - :doc:`Adding Support For a Custom Flash Device <custom_flash>`
   - :doc:`Boot Benchmarking <boot_benchmark>`

.. only:: SOC_AM275X

   - :doc:`Adding Support For a Custom Flash Device <custom_flash>`

.. only:: SOC_AM64X or SOC_AM243X or SOC_AM62X or SOC_AM62AX

   - :doc:`Getting SDK 10.00 PLL Updates on SDK 09.x <sysfw_pll_update>`
   - :doc:`Graceful shutdown of remote cores from Linux <graceful_remotecore_shutdown>`
   - :doc:`Low power mode implementation of remote cores <low_power_mode_aware_remotecore>`

.. only:: SOC_AM62PX

   - :doc:`Accessing main and wakeup domain peripherals from MCU domain <main_domain_peripheral_access>`
   - :doc:`Adding Support For a Custom Flash Device <custom_flash>`
   - :doc:`Developing applications on Device Manager/Wake-up R5 core <develop_dmr5_applications>`
   - :doc:`Enabling Secure Boot <secure_boot>`
   - :doc:`Getting SDK 10.00 PLL Updates on SDK 09.x <sysfw_pll_update>`
   - :doc:`Graceful shutdown of remote cores from Linux <graceful_remotecore_shutdown>`
   - :doc:`Interrupt Priority Mask based Critical Sections for R5F <interrupt_priority_critical_section>`
   - :doc:`Low power mode implementation of remote cores <low_power_mode_aware_remotecore>`
   - :doc:`MCU Reset Isolation <mcu_reset_isolation>`
   - :doc:`Memory Map Layout <memorymap>`
   - :doc:`Modifying resource allocation <resource_allocation>`
   - :doc:`Software version check for appImage <appimage_sw_version>`
   - :doc:`Understanding inter-processor communication (IPC) <ipc>`
   - :doc:`Understanding the bootflow and bootloaders <bootflow>`
   - :doc:`Using SDK with CCS Cloud <ccs_cloud_intro>`
   - :doc:`Using SDK with CCS Projects <ccs_projects>`
   - :doc:`Using SDK with Makefiles <makefile_build>`
   - :doc:`Using SDK with Runtime Object View (ROV) <ccs_rov>`
   - :doc:`Using SDK with SysConfig <syscfg_intro>`
   - :doc:`Using SDK with TI Resource Explorer <tirex_intro>`

.. only:: SOC_AM62LX

   - :doc:`FreeRTOS-AMP application on A53 <amp_freertos>`
   - :doc:`Understanding ATF integrated flow for A53 <atf_integration>`
   - :doc:`Understanding the bootflow and bootloaders <bootflow>`
   - :doc:`Using SDK with CCS Cloud <ccs_cloud_intro>`
   - :doc:`Using SDK with CCS Projects <ccs_projects>`
   - :doc:`Using SDK with Makefiles <makefile_build>`
   - :doc:`Using SDK with SysConfig <syscfg_intro>`
   - :doc:`Using SDK with TI Resource Explorer <tirex_intro>`
