# ESP32-QL, the PC port (Windows, Linux): the emulator's own sources (src/,
# the QL's core) on SDL2, with the ESP32's headers replaced (shim/).
#
#   Linux:    cmake -S platform/pc -B build-pc && cmake --build build-pc
#   Windows:  cmake -S platform/pc -B build-win -DCMAKE_TOOLCHAIN_FILE=platform/pc/mingw-w64.cmake
#                   -DSDL2_PREFIX=<SDL2-devel-mingw>/x86_64-w64-mingw32 && cmake --build build-win
#             (or natively with MSYS2's MinGW-w64 and its SDL2)
#   Options:  -DQL_ROMS_DIR=<dir>  the QL's ROMs built in (tools/gen_builtin_roms.py)
cmake_minimum_required(VERSION 3.16)
project(ESP32-QL C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(ROOT ${CMAKE_CURRENT_LIST_DIR}/../..)

# SDL2: SDL2_PREFIX (the SDL2-devel-...-mingw package's x86_64-w64-mingw32
# folder: a static esp32-ql.exe), or CMake's package
if(NOT SDL2_PREFIX)
    find_package(SDL2 REQUIRED)
endif()

file(GLOB APP_SRCS ${ROOT}/src/*.cpp ${ROOT}/src/miniz/*.c)
set(CORE ${ROOT}/components/qlcore)
set(CORE_SRCS ${CORE}/ql_core.c ${CORE}/ql_cart_host.c ${CORE}/ql_windev.c ${CORE}/ql_mdv.c ${CORE}/zx8301.c
              ${CORE}/zx8302.c ${CORE}/m68k_tables.c ${CORE}/m68k/m68kcpu.c ${CORE}/m68k/m68kops.c
              ${CORE}/m68k/m68kopac.c ${CORE}/m68k/m68kopdm.c ${CORE}/m68k/m68kopnz.c ${CORE}/mcs48/mcs48.c)
set(PC_SRCS pc_main.cpp pc_rtos.cpp pc_audio.cpp pc_keyboard.cpp pc_dirent_win.cpp)

if(QL_ROMS_DIR)
    set(roms_c ${CMAKE_BINARY_DIR}/ql_builtin_roms.c)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    execute_process(COMMAND ${Python3_EXECUTABLE} ${ROOT}/tools/gen_builtin_roms.py ${QL_ROMS_DIR} ${roms_c}
                    RESULT_VARIABLE roms_rc)
    if(NOT roms_rc EQUAL 0)
        message(FATAL_ERROR "QL_ROMS_DIR: no QL ROMs in ${QL_ROMS_DIR}")
    endif()
    list(APPEND PC_SRCS ${roms_c})
endif()

if(WIN32)
    add_executable(esp32-ql WIN32 ${PC_SRCS} ${APP_SRCS} ${CORE_SRCS})
else()
    add_executable(esp32-ql ${PC_SRCS} ${APP_SRCS} ${CORE_SRCS})
endif()

target_include_directories(esp32-ql PRIVATE ${CMAKE_CURRENT_LIST_DIR}/shim ${ROOT}/include ${ROOT}/src
                           ${CORE} ${CORE}/m68k ${CORE}/mcs48)
target_compile_definitions(esp32-ql PRIVATE M68K_FLASH_TABLES $<$<BOOL:${QL_ROMS_DIR}>:QL_BUILTIN_ROMS=1>)
# (-funsigned-char: char as on the ESP32 and ARM; the OSD's fonts index by it)
target_compile_options(esp32-ql PRIVATE -include ${CMAKE_CURRENT_LIST_DIR}/pc_compat.h -O2 -w -funsigned-char)

if(WIN32 AND SDL2_PREFIX)
    target_include_directories(esp32-ql PRIVATE ${SDL2_PREFIX}/include/SDL2)
    target_link_libraries(esp32-ql PRIVATE mingw32 ${SDL2_PREFIX}/lib/libSDL2main.a ${SDL2_PREFIX}/lib/libSDL2.a
                          m dinput8 dxguid dxerr8 user32 gdi32 winmm imm32 ole32 oleaut32 shell32 setupapi version uuid)
    target_link_options(esp32-ql PRIVATE -static -static-libgcc -static-libstdc++ -mwindows)
elseif(WIN32)
    if(TARGET SDL2::SDL2-static)
        target_link_libraries(esp32-ql PRIVATE SDL2::SDL2main SDL2::SDL2-static)
    else()
        target_link_libraries(esp32-ql PRIVATE SDL2::SDL2main SDL2::SDL2)
    endif()
    target_link_options(esp32-ql PRIVATE -static -static-libgcc -static-libstdc++)
else()
    find_package(Threads REQUIRED)
    if(TARGET SDL2::SDL2)
        target_link_libraries(esp32-ql PRIVATE SDL2::SDL2 Threads::Threads)
    else()
        target_include_directories(esp32-ql PRIVATE ${SDL2_INCLUDE_DIRS})
        target_link_libraries(esp32-ql PRIVATE ${SDL2_LIBRARIES} Threads::Threads)
    endif()
endif()
