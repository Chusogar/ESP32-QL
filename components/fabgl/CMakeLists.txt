idf_component_register(SRC_DIRS src
                                src/comdrivers
                                src/devdrivers
                       INCLUDE_DIRS src
                                src/comdrivers
                                src/devdrivers
                       REQUIRES fatfs
                                esp_adc
                                spiffs
                                esp_driver_sdspi
                                sdmmc
                                ulp
                                nvs_flash
                                soc
                                driver
                                esp_timer
                                esp_rom
                                heap)
target_compile_options(${COMPONENT_LIB} PRIVATE -w -O2)