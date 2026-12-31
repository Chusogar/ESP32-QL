FILE(GLOB_RECURSE app_sources ${CMAKE_CURRENT_LIST_DIR}/*.cpp ${CMAKE_CURRENT_LIST_DIR}/*.c)
idf_component_register(SRCS ${app_sources}
                       INCLUDE_DIRS ../include .
                       REQUIRES efuse fabgl pwm_audio qlcore nvs_flash fatfs sdmmc esp_timer driver esp_driver_gpio app_update spi_flash)
target_compile_options(${COMPONENT_LIB} PRIVATE -w -O2)
# idf.py -DQL_DIAG=1 build: the diagnostic build (the start-up's pause and stats)
if(QL_DIAG)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE QL_DIAG=1)
endif()
# idf.py -DQL_ROMS_DIR=<dir> build: the QL's ROMs from <dir> built into the
# firmware (tools/gen_builtin_roms.py; the generated file stays in the build)
if(QL_ROMS_DIR)
    set(roms_c ${CMAKE_BINARY_DIR}/ql_builtin_roms.c)
    execute_process(COMMAND python3 ${CMAKE_CURRENT_LIST_DIR}/../tools/gen_builtin_roms.py ${QL_ROMS_DIR} ${roms_c}
                    RESULT_VARIABLE roms_rc)
    if(NOT roms_rc EQUAL 0)
        message(FATAL_ERROR "QL_ROMS_DIR: no QL ROMs in ${QL_ROMS_DIR}")
    endif()
    target_sources(${COMPONENT_LIB} PRIVATE ${roms_c})
    target_compile_definitions(${COMPONENT_LIB} PRIVATE QL_BUILTIN_ROMS=1)
endif()
