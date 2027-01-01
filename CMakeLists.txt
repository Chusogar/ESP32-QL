# ESP32-QL: a Sinclair QL emulator for the ESP32 (TTGO VGA32), built on the
# architecture and components of ESPectrum (https://github.com/EremusOne/ESPectrum)
cmake_minimum_required(VERSION 3.16.0)
set(EXTRA_COMPONENT_DIRS src)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(ESP32-QL)
