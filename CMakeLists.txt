# origin-pack: STMicroelectronics::is25lp032d_part_drivers@2.0.0
# file-format: 1.0.0
project(STMicroelectronics_is25lp032d_part_drivers_2_0_0)
cmake_minimum_required(VERSION 3.30)
add_library(STMicroelectronics_is25lp032d_part_drivers_2_0_0 INTERFACE)

# List of all CMSIS properties that influence conditions for this package


# Device specific defined symbols








# Enable all components in this package
if(CMSIS_ENTIRE_STMicroelectronics_is25lp032d_part_drivers_2_0_0)
  list(APPEND CMSIS_COMPONENTS_LIST "Cvendor:STMicroelectronics#Cclass:Board Part#Cgroup:Memory#Csub:IS25LP032D Core#Cversion:2.0.0")
endif()

# All conditions used by this package

# condition: STMicroelectronics.is25lp032d_part_drivers.2.0.0:IS25LP032D CFG Condition
# description: STMicroelectronics configuration for IS25LP032D part driver
set(STMicroelectronics.is25lp032d_part_drivers.2.0.0_IS25LP032D_CFG_Condition "1")
message(DEBUG "CMSIS condition STMicroelectronics.is25lp032d_part_drivers.2.0.0_IS25LP032D_CFG_Condition enabled")


# condition: STMicroelectronics.is25lp032d_part_drivers.2.0.0:IS25LP032D Core Condition
# description: STMicroelectronics IS25LP032D Core Driver
set(STMicroelectronics.is25lp032d_part_drivers.2.0.0_IS25LP032D_Core_Condition "$<NOT:$<STREQUAL:$<FILTER:${CMSIS_COMPONENTS_LIST},INCLUDE,.*Cclass:Device#.*Cgroup:STM32 HAL#.*Csub:XSPI(#.*|$)>,>>")
message(DEBUG "CMSIS condition STMicroelectronics.is25lp032d_part_drivers.2.0.0_IS25LP032D_Core_Condition enabled")

# Files and components in this package
if("Cvendor:STMicroelectronics#Cclass:Board Part#Cgroup:Memory#Csub:IS25LP032D Core#Cversion:2.0.0" IN_LIST CMSIS_COMPONENTS_LIST)  # Driver for IS25LP032D XSPI memory
  message(DEBUG "Using component Board_Part_Memory_IS25LP032D_Core_2_0_0")
  target_compile_definitions(STMicroelectronics_is25lp032d_part_drivers_2_0_0 INTERFACE "$<${STMicroelectronics.is25lp032d_part_drivers.2.0.0_IS25LP032D_Core_Condition}:-DCMSIS_USE_Board_Part_Memory_IS25LP032D_Core_2_0_0=1>")
  target_include_directories(STMicroelectronics_is25lp032d_part_drivers_2_0_0 INTERFACE "$<${STMicroelectronics.is25lp032d_part_drivers.2.0.0_IS25LP032D_Core_Condition}:${CMAKE_CURRENT_LIST_DIR}/.>")
  target_sources(STMicroelectronics_is25lp032d_part_drivers_2_0_0 INTERFACE "$<${STMicroelectronics.is25lp032d_part_drivers.2.0.0_IS25LP032D_Core_Condition}:${CMAKE_CURRENT_LIST_DIR}/is25lp032d.c>")
endif()

