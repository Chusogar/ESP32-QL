FILE(GLOB_RECURSE app_sources ${CMAKE_CURRENT_LIST_DIR}/*.cpp ${CMAKE_CURRENT_LIST_DIR}/*.c)
idf_component_register(SRCS ${app_sources}
                       INCLUDE_DIRS ../include .
                       REQUIRES efuse fabgl pwm_audio qlcore nvs_flash fatfs sdmmc esp_timer driver esp_driver_gpio app_update spi_flash)
target_compile_options(${COMPONENT_LIB} PRIVATE -w -O2)
