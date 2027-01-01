# The Sinclair QL's hardware (from cMESYS, github.com/Chusogar/cMESYS):
# the 68008 (Musashi), the 8049 IPC, the ZX8302 (ULA), the ZX8301 (video),
# the microdrives and the WIN / FLP devices on disk images.
idf_component_register(SRCS ql_core.c ql_cart_host.c ql_windev.c ql_mdv.c zx8301.c zx8302.c m68k_tables.c
                            m68k/m68kcpu.c m68k/m68kops.c m68k/m68kopac.c m68k/m68kopdm.c m68k/m68kopnz.c
                            mcs48/mcs48.c
                       INCLUDE_DIRS . m68k mcs48
                       REQUIRES esp_common heap
                       LDFRAGMENTS ql.lf)
target_compile_definitions(${COMPONENT_LIB} PRIVATE M68K_FLASH_TABLES)
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 -w)
